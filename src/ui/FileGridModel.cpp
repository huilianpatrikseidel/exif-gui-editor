#include "ui/FileGridModel.h"

#include "common/I18n.h"
#include "common/Utf8.h"
#include "core/AppSettings.h"
#include "core/FileScanner.h"
#include "core/FileUtils.h"
#include "core/PreflightCheck.h"
#include "exiftool/ExifToolLocator.h"
#include "geo/PlaceLookup.h"
#include "geo/TrackLog.h"

#include <algorithm>
#include <unordered_set>

namespace {

FileGridModel::BadgeKind badgeKindFor(const MediaFile& file) {
    if (!file.error.empty()) return FileGridModel::ErrorBadge;
    if (!file.preflightProblem.empty()) return FileGridModel::BlockedBadge;
    switch (file.kind) {
        case MediaFile::Kind::Video:    return FileGridModel::VideoBadge;
        case MediaFile::Kind::ReadOnly: return FileGridModel::ReadOnlyBadge;
        default:                        return FileGridModel::NoBadge;
    }
}

std::string badgeFor(const MediaFile& file) {
    switch (badgeKindFor(file)) {
        case FileGridModel::ErrorBadge:    return ege::tr("QObject", "!");
        case FileGridModel::BlockedBadge:  return ege::tr("QObject", "BLOCKED");
        case FileGridModel::VideoBadge:    return ege::tr("QObject", "VIDEO");
        case FileGridModel::ReadOnlyBadge: return ege::tr("QObject", "READ-ONLY");
        default:                           return {};
    }
}

std::string describeCurrent(const MediaFile& file) {
    if (!file.captureTime.isValid()) {
        return ege::arg1(ege::tr("QObject", "no date — %1"),
                         ege::formatDataSize(file.sizeBytes, 1));
    }
    const std::string when = file.captureTime.toShortDisplayString();
    if (file.captureTimeSource == "System:FileModifyDate") {
        return ege::arg1(ege::tr("QObject", "%1 (file date)"), when);
    }
    return when;
}

std::string secondaryTextFor(const MediaFile& file, const DatePlanner::Plan& plan,
                             bool changeActive, const std::string& newName) {
    if (!file.error.empty()) return file.error;
    if (!file.metadataLoaded) return ege::tr("QObject", "reading…");

    if (!newName.empty() && newName != file.fileName()) {
        return ege::arg1(ege::tr("QObject", "→ %1"), newName);
    }
    if (changeActive && plan.willChange) {
        return ege::arg1(ege::tr("QObject", "→ %1"), plan.newTime.toShortDisplayString());
    }
    if (changeActive && !plan.skipReason.empty()) {
        return ege::arg1(ege::tr("QObject", "unchanged — %1"), plan.skipReason);
    }
    return describeCurrent(file);
}

}  // namespace

FileGridModel::FileGridModel(ege::IUiDispatcher* dispatcher)
    : m_dispatcher(dispatcher) {
    m_workerThread = std::thread([this]() { workerLoop(); });
    enqueueWorker([this]() {
        m_reader = std::make_unique<MetadataReader>();
        std::string error;
        const ExifToolLocator::Result located =
            ExifToolLocator::locate(AppSettings::instance().exifToolPath());
        if (!located.ok()) {
            const std::string err = located.error;
            postToUi([this, err]() {
                setLoading(false);
                onSessionProblem.emit(err);
            });
            return;
        }
        if (!m_reader->start(located.executable, &error)) {
            postToUi([this, error]() {
                setLoading(false);
                onSessionProblem.emit(error);
            });
            return;
        }
        postToUi([this]() {
            m_readerReady = true;
            requestNextMetadataBatch();
        });
    });
}

FileGridModel::~FileGridModel() {
    m_scanCancelled.store(true);
    if (m_scanThread.joinable()) m_scanThread.join();

    {
        std::lock_guard lock(m_workerMutex);
        m_workerStopping = true;
    }
    m_workerCv.notify_all();
    if (m_workerThread.joinable()) m_workerThread.join();
}

void FileGridModel::postToUi(std::function<void()> fn) {
    if (m_dispatcher) {
        m_dispatcher->post(std::move(fn));
    } else if (fn) {
        fn();
    }
}

void FileGridModel::enqueueWorker(std::function<void()> task) {
    {
        std::lock_guard lock(m_workerMutex);
        if (m_workerStopping) return;
        m_workerTasks.push_back(std::move(task));
    }
    m_workerCv.notify_one();
}

void FileGridModel::workerLoop() {
    for (;;) {
        std::function<void()> task;
        {
            std::unique_lock lock(m_workerMutex);
            m_workerCv.wait(lock, [this]() { return m_workerStopping || !m_workerTasks.empty(); });
            if (m_workerStopping && m_workerTasks.empty()) break;
            task = std::move(m_workerTasks.front());
            m_workerTasks.pop_front();
        }
        if (task) task();
    }
    if (m_reader) {
        m_reader->stop();
        m_reader.reset();
    }
}

FileGridModel::TileViewData FileGridModel::tileAtVisibleRow(size_t visibleIdx) const {
    if (visibleIdx >= m_visibleRows.size()) return {};
    return tileAtRow(m_visibleRows[visibleIdx]);
}

FileGridModel::TileViewData FileGridModel::tileAtRow(size_t row) const {
    TileViewData td;
    if (row >= m_files.size()) return td;

    const MediaFile& file = m_files[row];
    const DatePlanner::Plan& plan = (row < m_plans.size()) ? m_plans[row] : DatePlanner::Plan{};
    const bool changeActive = !m_dateChange.isNoop();
    const std::string& newName = (row < m_newNames.size()) ? m_newNames[row] : std::string{};

    td.id = static_cast<uint64_t>(row + 1);
    td.path = file.path;
    td.fileName = file.fileName();
    td.extUpper = ege::toUpperAscii(ege::extensionLowerOf(file.path));
    td.kind = file.kind;
    td.sizeBytes = file.sizeBytes;
    td.captureTime = file.captureTime;
    td.secondaryText = secondaryTextFor(file, plan, changeActive, newName);
    td.badge = badgeFor(file);
    td.badgeKind = badgeKindFor(file);
    td.errorText = file.error;
    td.hasPosition = file.position.isValid();
    td.metadataLoaded = file.metadataLoaded;
    td.willChange = rowWillChange(row);
    td.secondaryChanged = (!newName.empty() && newName != td.fileName) || (changeActive && plan.willChange);
    td.newFileName = newName;
    td.pendingGeo = row < m_geoResults.size() && m_geoResults[row].ok();
    td.filteredOut = !m_filter.accepts(file);
    td.hasSidecar = file.hasSidecar;
    td.sidecarPath = file.sidecarPath;

    const GeoPoint anchor = placeAnchorFor(row);
    if (anchor.isValid()) {
        if (const auto it = m_places.find(PlaceLookup::cacheKey(anchor)); it != m_places.end()) {
            td.place = it->second.shortName();
        }
    }

    if (row < m_geoResults.size() && m_geoResults[row].ok()) {
        const GeoResolver::Result& geo = m_geoResults[row];
        td.geoText = geo.interpolated
            ? ege::arg1(ege::tr("FileGridModel", "to %1"), geo.position.toDisplayString())
            : ege::arg1(ege::tr("FileGridModel", "to %1 (nearest fix)"), geo.position.toDisplayString());
    } else if (file.position.isValid()) {
        const std::string coords = file.position.toDisplayString();
        std::string name;
        if (const auto it = m_places.find(PlaceLookup::cacheKey(file.position)); it != m_places.end()) {
            name = it->second.displayName();
        }
        td.geoText = name.empty()
            ? coords
            : ege::arg2(ege::tr("FileGridModel", "%1 — %2"), name, coords);
    } else if (row < m_geoResults.size()) {
        td.geoText = m_geoResults[row].reason;
    }

    std::string tip = file.path;
    if (file.hasSidecar && !file.sidecarPath.empty()) {
        tip += "\n" + ege::arg1(ege::tr("FileGridModel", "Sidecar: %1"),
                                ege::fileNameOf(file.sidecarPath));
    }
    if (!newName.empty() && newName != td.fileName) {
        tip += "\n\n" + ege::arg1(ege::tr("FileGridModel", "renamed to %1"), newName);
    }
    if (changeActive && plan.willChange) {
        const std::string oldStr = file.captureTime.isValid()
            ? file.captureTime.toLongDisplayString()
            : ege::tr("FileGridModel", "no date");
        tip += "\n\n" + ege::arg2(ege::tr("FileGridModel", "%1  →  %2"),
                                  oldStr, plan.newTime.toLongDisplayString());
    } else if (changeActive && !plan.skipReason.empty()) {
        tip += "\n\n" + ege::arg1(ege::tr("FileGridModel", "unchanged — %1"), plan.skipReason);
    }
    if (!td.geoText.empty()) {
        tip += "\n" + ege::arg1(ege::tr("FileTile", "Location: %1"), td.geoText);
    }
    td.tooltip = std::move(tip);

    return td;
}

void FileGridModel::cancelScan() {
    m_scanCancelled.store(true);
}

void FileGridModel::clear() {
    m_scanCancelled.store(true);
    if (m_scanThread.joinable()) m_scanThread.join();
    ++m_generation;
    m_files.clear();
    m_plans.clear();
    m_newNames.clear();
    m_geoResults.clear();
    m_anchors.clear();
    m_places.clear();
    m_rowByPath.clear();
    m_visibleRows.clear();
    m_writtenThisSession.clear();
    m_pendingRefresh.clear();
    m_nextMetadataRow = 0;
    m_metadataBusy = false;
    onModelChanged.emit();
    onSummaryChanged.emit();
}

void FileGridModel::load(const std::vector<std::string>& paths, bool recursive) {
    clear();
    setLoading(true);
    m_scanCancelled.store(false);

    const uint64_t gen = m_generation;
    FileScanner::Options options;
    options.recursive = recursive;

    m_scanThread = std::thread([this, gen, paths, options]() {
        auto files = FileScanner::scan(paths, options, &m_scanCancelled);
        postToUi([this, gen, files = std::move(files)]() mutable {
            applyScanResults(gen, std::move(files));
        });
    });
}

void FileGridModel::append(const std::vector<std::string>& paths, bool recursive) {
    if (m_files.empty()) {
        load(paths, recursive);
        return;
    }
    if (m_scanThread.joinable()) {
        m_scanCancelled.store(true);
        m_scanThread.join();
    }
    setLoading(true);
    m_scanCancelled.store(false);

    const uint64_t gen = m_generation;
    FileScanner::Options options;
    options.recursive = recursive;

    m_scanThread = std::thread([this, gen, paths, options]() {
        auto files = FileScanner::scan(paths, options, &m_scanCancelled);
        postToUi([this, gen, files = std::move(files)]() mutable {
            applyAppendResults(gen, std::move(files));
        });
    });
}

void FileGridModel::applyScanResults(uint64_t generation, std::vector<MediaFile> files) {
    if (generation != m_generation) return;

    m_files = std::move(files);
    m_rowByPath.clear();
    m_rowByPath.reserve(m_files.size());
    for (size_t row = 0; row < m_files.size(); ++row) {
        m_rowByPath[m_files[row].path] = row;
    }

    recomputePlans();

    if (m_files.empty()) {
        setLoading(false);
        return;
    }
    requestNextMetadataBatch();
}

void FileGridModel::applyAppendResults(uint64_t generation, std::vector<MediaFile> files) {
    if (generation != m_generation) return;

    bool added = false;
    for (auto& mf : files) {
        if (m_rowByPath.find(mf.path) != m_rowByPath.end()) continue;
        const size_t newRow = m_files.size();
        m_rowByPath[mf.path] = newRow;
        m_files.push_back(std::move(mf));
        added = true;
    }
    if (!added) {
        if (!m_metadataBusy && m_nextMetadataRow >= m_files.size()) setLoading(false);
        return;
    }

    recomputePlans();
    requestNextMetadataBatch();
}

const MediaFile* FileGridModel::fileById(uint64_t id) const noexcept {
    if (id == 0) return nullptr;
    const size_t row = static_cast<size_t>(id - 1);
    return (row < m_files.size()) ? &m_files[row] : nullptr;
}

std::optional<GeoPoint> FileGridModel::effectivePositionForId(uint64_t id) const {
    if (id == 0) return std::nullopt;
    const size_t row = static_cast<size_t>(id - 1);
    if (row >= m_files.size()) return std::nullopt;
    if (row < m_geoResults.size() && m_geoResults[row].ok()) {
        return m_geoResults[row].position;
    }
    if (m_files[row].position.isValid()) {
        return m_files[row].position;
    }
    return std::nullopt;
}

std::vector<FileGridModel::ReviewRow> FileGridModel::buildReviewRows() const {
    std::vector<ReviewRow> out;
    out.reserve(m_visibleRows.size());

    const bool hasMeta = !m_metadata.isNoop();
    const bool hasPriv = !m_privacy.isNoop();
    const bool hasWm = m_watermark.enabled && !m_watermark.text.empty();

    for (size_t row : m_visibleRows) {
        if (row >= m_files.size()) continue;
        const MediaFile& f = m_files[row];
        ReviewRow rr;
        rr.id = static_cast<uint64_t>(row + 1);
        rr.fileName = f.fileName();
        rr.blocked = !f.preflightProblem.empty() || !f.isWritable();
        rr.willChange = rowWillChange(row);

        const std::string newName = (row < m_newNames.size()) ? m_newNames[row] : std::string{};
        rr.targetFileName = (!newName.empty() && newName != rr.fileName) ? newName : "—";

        // Date summary
        if (row < m_plans.size() && m_plans[row].willChange) {
            const std::string before = f.captureTime.isValid() ? f.captureTime.toShortDisplayString() : "—";
            rr.dateSummary = before + " → " + m_plans[row].newTime.toShortDisplayString();
        } else {
            rr.dateSummary = f.captureTime.isValid() ? f.captureTime.toShortDisplayString() : "—";
        }

        // Geo summary
        if (row < m_geoResults.size() && m_geoResults[row].ok()) {
            const auto& pt = m_geoResults[row].position;
            const std::string place = placeNameFor(pt);
            rr.geoSummary = "→ " + (place.empty() ? pt.toDisplayString() : place);
        } else if (m_privacy.stripAll || m_privacy.stripGps) {
            rr.geoSummary = f.position.isValid() ? ege::tr("ExportWorkspace", "Remove GPS") : "—";
        } else if (f.position.isValid()) {
            const std::string place = placeNameFor(f.position);
            rr.geoSummary = place.empty() ? f.position.toDisplayString() : place;
        } else {
            rr.geoSummary = "—";
        }

        // Extra (Metadata / Privacy / Watermark)
        std::vector<std::string> extras;
        if (hasPriv) extras.push_back(m_privacy.stripAll ? ege::tr("ExportWorkspace", "Strip all")
                                                         : ege::tr("ExportWorkspace", "Privacy"));
        if (hasMeta) extras.push_back(ege::tr("ExportWorkspace", "Metadata"));
        if (hasWm && WatermarkRenderer::isSupported(f.path)) {
            extras.push_back(ege::tr("ExportWorkspace", "Watermark"));
        }
        rr.extraSummary = extras.empty() ? "—" : ege::join(extras, " · ");

        // Status
        if (!f.preflightProblem.empty()) {
            rr.statusText = ege::tr("ExportWorkspace", "Blocked");
        } else if (!f.isWritable()) {
            rr.statusText = ege::tr("ExportWorkspace", "Read-only");
        } else if (rr.willChange) {
            rr.statusText = ege::tr("ExportWorkspace", "Will write");
        } else {
            rr.statusText = ege::tr("ExportWorkspace", "Unchanged");
        }

        out.push_back(std::move(rr));
    }
    return out;
}

void FileGridModel::requestNextMetadataBatch() {
    if (!m_readerReady || m_metadataBusy) return;
    if (m_nextMetadataRow >= m_files.size()) {
        setLoading(false);
        return;
    }

    std::vector<std::string> batch;
    std::unordered_map<std::string, std::string> sidecars;
    std::vector<MediaFile> toInspect;
    const size_t start = m_nextMetadataRow;
    const size_t end = std::min(m_nextMetadataRow + static_cast<size_t>(MetadataReader::batchSize()),
                                m_files.size());
    batch.reserve(end - start);
    toInspect.reserve(end - start);
    for (size_t row = start; row < end; ++row) {
        const MediaFile& mf = m_files[row];
        batch.push_back(mf.path);
        toInspect.push_back(mf);
        if (mf.hasSidecar && !mf.sidecarPath.empty()) {
            sidecars[mf.path] = mf.sidecarPath;
        }
    }
    m_nextMetadataRow = end;
    m_metadataBusy = true;

    const uint64_t gen = m_generation;
    enqueueWorker([this, gen, batch = std::move(batch), sidecars = std::move(sidecars),
                   toInspect = std::move(toInspect)]() {
        if (m_reader) {
            auto meta = m_reader->read(batch, sidecars);
            postToUi([this, gen, meta = std::move(meta)]() {
                if (gen != m_generation) return;
                m_metadataBusy = false;
                applyMetadata(gen, meta);
                requestNextMetadataBatch();
            });
        }
        std::unordered_map<std::string, std::string> problems;
        for (const MediaFile& file : toInspect) {
            problems[file.path] = PreflightCheck::inspect(file).explanation;
        }
        postToUi([this, gen, problems = std::move(problems)]() {
            applyPreflight(gen, problems);
        });
    });
}

void FileGridModel::applyPreflight(
    uint64_t generation,
    const std::unordered_map<std::string, std::string>& problems) {
    if (generation != m_generation) return;
    bool changed = false;
    for (const auto& [path, problem] : problems) {
        const auto it = m_rowByPath.find(path);
        if (it == m_rowByPath.end()) continue;
        m_files[it->second].preflightProblem = problem;
        m_files[it->second].preflightChecked = true;
        changed = true;
    }
    if (changed) {
        recomputePlans();
    }
}

void FileGridModel::applyMetadata(
    uint64_t generation,
    const std::unordered_map<std::string, MediaMetadata>& metadata) {
    if (generation != m_generation) return;
    bool changed = false;
    for (const auto& [path, md] : metadata) {
        const auto it = m_rowByPath.find(path);
        if (it == m_rowByPath.end()) continue;
        md.applyTo(m_files[it->second]);
        changed = true;
    }
    if (changed) {
        recomputeAnchors();
        recomputePlans();
    }
}

void FileGridModel::setDateChange(const DateChange& change) {
    m_dateChange = change;
    recomputePlans();
}

void FileGridModel::setRenameMask(const std::string& mask) {
    if (m_renameMaskText == mask) return;
    m_renameMaskText = mask;
    m_renameMask = RenameMask(mask);
    recomputePlans();
}

std::string FileGridModel::renameMaskError() const {
    if (m_renameMaskText.empty()) return {};
    return m_renameMask.error();
}

bool FileGridModel::rowWillChange(size_t row) const {
    if (row >= m_files.size()) return false;
    const MediaFile& file = m_files[row];
    if (!m_filter.accepts(file)) return false;
    if (!file.isWritable() || !file.preflightProblem.empty()) return false;

    if (row < m_plans.size() && m_plans[row].willChange) return true;
    if (row < m_geoResults.size() && m_geoResults[row].ok()) return true;
    if (!m_metadata.isNoop() || !m_privacy.isNoop()) return true;
    if (m_watermark.enabled && WatermarkRenderer::isSupported(file.path)) return true;
    if (row < m_newNames.size()) {
        const std::string& newName = m_newNames[row];
        if (!newName.empty() && newName != file.fileName()) return true;
    }
    return false;
}

int FileGridModel::filteredOutCount() const {
    if (m_filter.isNoop()) return 0;
    return static_cast<int>(m_files.size() - m_visibleRows.size());
}

std::vector<std::string> FileGridModel::camerasPresent() const {
    std::unordered_set<std::string> seen;
    for (const MediaFile& file : m_files) {
        const std::string camera = FileFilter::cameraOf(file);
        if (!camera.empty()) seen.insert(camera);
    }
    std::vector<std::string> cameras(seen.begin(), seen.end());
    std::sort(cameras.begin(), cameras.end(), [](const std::string& a, const std::string& b) {
        return ege::toLowerUtf8(a) < ege::toLowerUtf8(b);
    });
    return cameras;
}

void FileGridModel::setMetadataChange(const MetadataChange& change) {
    m_metadata = change;
    recomputePlans();
}

void FileGridModel::setPrivacyChange(const PrivacyChange& change) {
    m_privacy = change;
    recomputePlans();
}

void FileGridModel::setWatermarkOptions(const WatermarkRenderer::Options& options) {
    m_watermark = options;
    recomputePlans();
}

void FileGridModel::setFilter(const FileFilter& filter) {
    m_filter = filter;
    recomputePlans();
}

int FileGridModel::pendingGeoCount() const {
    int count = 0;
    for (const GeoResolver::Result& result : m_geoResults) {
        if (result.ok()) ++count;
    }
    return count;
}

void FileGridModel::setGeoChange(const GeoChange& change) {
    m_geoChange = change;
    recomputeAnchors();
    recomputePlans();
}

void FileGridModel::recomputeAnchors() {
    m_anchors.clear();
    m_trackError.clear();

    if (m_geoChange.mode == GeoChange::Mode::TrackLog) {
        if (m_geoChange.trackFile.empty()) return;
        if (!TrackLog::canPreview(m_geoChange.trackFile)) {
            m_trackError = ege::tr(
                "FileGridModel",
                "This format cannot be previewed here, but ExifTool "
                "will still read it when writing.");
            return;
        }
        std::string error;
        m_anchors = TrackLog::load(m_geoChange.trackFile, &error);
        m_trackError = std::move(error);
        return;
    }

    if (m_geoChange.mode == GeoChange::Mode::Neighbours) {
        for (const MediaFile& file : m_files) {
            if (file.position.isValid() && file.captureTime.isValid()) {
                GeoPoint anchor = file.position;
                anchor.timestamp = file.captureTime;
                m_anchors.push_back(anchor);
            }
        }
        std::sort(m_anchors.begin(), m_anchors.end(),
                  [](const GeoPoint& a, const GeoPoint& b) {
                      return a.timestamp < b.timestamp;
                  });
        if (m_anchors.empty()) {
            m_trackError = ege::tr("FileGridModel",
                                   "No file in this batch has a position to work from.");
        }
    }
}

void FileGridModel::recomputeGeo() {
    m_geoResults.clear();
    m_geoResults.reserve(m_files.size());

    GeoResolver::Options options;
    options.maxInterpolationSecs = m_geoChange.maxInterpolationSecs;
    options.maxExtrapolationSecs = m_geoChange.maxExtrapolationSecs;

    const bool manual = (m_geoChange.mode == GeoChange::Mode::Manual);
    GeoResolver::Result pinned;
    if (manual) {
        pinned.position = m_geoChange.manualPosition;
        pinned.interpolated = true;
    }

    const bool active =
        !m_geoChange.isNoop() && (manual ? true : !m_anchors.empty());
    for (size_t row = 0; row < m_files.size(); ++row) {
        const MediaFile& file = m_files[row];
        if (!active || !file.isWritable() || !file.preflightProblem.empty() || !m_filter.accepts(file)) {
            m_geoResults.push_back(GeoResolver::Result{});
            continue;
        }
        if (manual) {
            const uint64_t fileId = static_cast<uint64_t>(row + 1);
            if (m_geoChange.pinTarget == GeoChange::PinTarget::MissingOnly && file.position.isValid()) {
                m_geoResults.push_back(GeoResolver::Result{});
                continue;
            }
            if (m_geoChange.pinTarget == GeoChange::PinTarget::SelectedOnly &&
                fileId != m_geoChange.selectedFileId) {
                m_geoResults.push_back(GeoResolver::Result{});
                continue;
            }
            m_geoResults.push_back(pinned);
            continue;
        }
        if (file.position.isValid()) {
            m_geoResults.push_back(GeoResolver::Result{});
            continue;
        }
        m_geoResults.push_back(GeoResolver::resolve(m_anchors, file.captureTime, options));
    }

    requestPlaces();
}

std::string FileGridModel::placeNameFor(const GeoPoint& point) const {
    if (!point.isValid()) return {};
    const auto it = m_places.find(PlaceLookup::cacheKey(point));
    return (it != m_places.end()) ? it->second.displayName() : std::string{};
}

std::vector<MapMarkerCluster> FileGridModel::positionMarkers(int limit) const {
    std::unordered_map<std::string, MapMarkerCluster> byKey;
    std::vector<std::string> order;

    for (size_t row = 0; row < m_files.size(); ++row) {
        const GeoPoint point = placeAnchorFor(row);
        if (!point.isValid()) continue;
        const std::string key = PlaceLookup::cacheKey(point);
        auto it = byKey.find(key);
        if (it == byKey.end()) {
            if (static_cast<int>(order.size()) >= limit) continue;
            MapMarkerCluster fresh;
            fresh.latitude = point.latitude;
            fresh.longitude = point.longitude;
            it = byKey.emplace(key, fresh).first;
            order.push_back(key);
        }
        it->second.files += 1;
        if (!m_files[row].position.isValid()) it->second.pending = true;
    }

    std::vector<MapMarkerCluster> markers;
    markers.reserve(order.size());
    for (const std::string& key : order) {
        MapMarkerCluster cluster = byKey[key];
        if (const auto pit = m_places.find(key); pit != m_places.end()) {
            cluster.place = pit->second.shortName();
        }
        markers.push_back(std::move(cluster));
    }
    return markers;
}

GeoPoint FileGridModel::placeAnchorFor(size_t row) const {
    if (row >= m_files.size()) return {};
    if (row < m_geoResults.size() && m_geoResults[row].ok()) {
        return m_geoResults[row].position;
    }
    return m_files[row].position;
}

void FileGridModel::requestPlaces() {
    if (!AppSettings::instance().showPlaceNames()) return;

    std::vector<GeoPoint> wanted;
    std::unordered_set<std::string> seen;
    const auto want = [&](const GeoPoint& point) {
        if (!point.isValid()) return;
        const std::string key = PlaceLookup::cacheKey(point);
        if (m_places.contains(key) || !seen.insert(key).second) return;
        wanted.push_back(point);
    };

    for (const MediaFile& file : m_files) want(file.position);
    for (const GeoResolver::Result& geo : m_geoResults) {
        if (geo.ok()) want(geo.position);
    }
    want(m_geoChange.manualPosition);
    if (wanted.empty()) return;

    const uint64_t gen = m_generation;
    enqueueWorker([this, gen, wanted = std::move(wanted)]() {
        if (!m_reader) return;
        auto places = m_reader->resolvePlaces(wanted);
        postToUi([this, gen, places = std::move(places)]() {
            applyPlaces(gen, places);
        });
    });
}

void FileGridModel::refreshPlaces() {
    if (!AppSettings::instance().showPlaceNames()) {
        if (m_places.empty()) return;
        m_places.clear();
    }
    requestPlaces();
    onModelChanged.emit();
    onSummaryChanged.emit();
}

void FileGridModel::applyPlaces(
    uint64_t generation,
    const std::unordered_map<std::string, GeoPlace>& places) {
    if (generation != m_generation || places.empty()) return;
    for (const auto& [k, v] : places) {
        m_places[k] = v;
    }
    onSummaryChanged.emit();
    onModelChanged.emit();
}

void FileGridModel::rebuildVisibleRows() {
    m_visibleRows.clear();
    m_visibleRows.reserve(m_files.size());
    for (size_t row = 0; row < m_files.size(); ++row) {
        if (m_filter.accepts(m_files[row])) {
            m_visibleRows.push_back(row);
        }
    }
}

void FileGridModel::recomputePlans() {
    rebuildVisibleRows();
    m_plans = DatePlanner::plan(m_files, m_dateChange);
    recomputeGeo();

    m_newNames.clear();
    m_newNames.reserve(m_files.size());
    const bool renaming = !m_renameMaskText.empty() && m_renameMask.isValid();
    for (size_t row = 0; row < m_files.size(); ++row) {
        const MediaFile& file = m_files[row];
        const DatePlanner::Plan& plan = m_plans[row];
        const ege::DateTime when =
            plan.newTime.isValid() ? plan.newTime : file.captureTime;
        m_newNames.push_back(
            (renaming && when.isValid() && file.isWritable() && file.preflightProblem.empty())
                ? m_renameMask.preview(when, file.fileName())
                : std::string{});
    }

    onModelChanged.emit();
    onSummaryChanged.emit();
}

int FileGridModel::plannedChangeCount() const {
    int count = 0;
    for (size_t row = 0; row < m_files.size(); ++row) {
        if (rowWillChange(row)) ++count;
    }
    return count;
}

int FileGridModel::plannedChangeAlreadyWrittenCount() const {
    int count = 0;
    for (size_t row = 0; row < m_files.size(); ++row) {
        if (rowWillChange(row) && m_writtenThisSession.contains(m_files[row].path)) {
            ++count;
        }
    }
    return count;
}

int64_t FileGridModel::plannedBytes() const {
    int64_t total = 0;
    for (size_t row = 0; row < m_files.size(); ++row) {
        if (rowWillChange(row)) total += m_files[row].sizeBytes;
    }
    return total;
}

std::vector<BatchRunner::Item> FileGridModel::buildBatch(
    const TagRecipe::Options& options) const {
    std::vector<BatchRunner::Item> items;
    const bool renaming = !m_renameMaskText.empty() && m_renameMask.isValid();

    for (size_t row = 0; row < m_files.size(); ++row) {
        if (!rowWillChange(row)) continue;

        const MediaFile& file = m_files[row];
        const DatePlanner::Plan& plan = m_plans[row];

        TagRecipe::Options perFile = options;
        perFile.metadata = m_metadata;
        perFile.privacy = m_privacy;
        if (row < m_geoResults.size() && m_geoResults[row].ok()) {
            perFile.geoPosition = m_geoResults[row].position;
        }
        if (renaming) {
            perFile.renameMask = m_renameMask.exifToolDateFormat();
            perFile.renameSourceTag =
                plan.newTime.isValid() ? std::string("CreateDate") : file.captureTimeSource;
        }

        BatchRunner::Item item;
        item.path = file.path;
        item.sizeBytes = file.sizeBytes;

        const std::string finalName = (renaming && row < m_newNames.size()) ? m_newNames[row] : std::string{};
        const bool inPlace = options.destinationDirectory.empty();
        const bool shouldBackup = options.createBackup && inPlace && !options.writeToSidecar;

        const bool applyWm = !options.writeToSidecar && m_watermark.enabled &&
                             WatermarkRenderer::isSupported(file.path);
        if (applyWm) {
            const ege::DateTime dateForWm = plan.newTime.isValid() ? plan.newTime : file.captureTime;
            const std::string wmText = WatermarkRenderer::formatText(
                m_watermark.text, dateForWm, m_metadata.caption, m_metadata.copyright, file.cameraModel);

            const bool hasDest = !options.destinationDirectory.empty();
            const std::string srcPath = file.path;

            if (hasDest) {
                const std::string destPath = ege::joinPath(options.destinationDirectory, file.fileName());
                item.preAction = [srcPath, destPath, wmOpts = m_watermark, wmText](std::string* err) {
                    if (!WatermarkRenderer::applyToFile(srcPath, destPath, wmOpts, wmText)) {
                        if (err) *err = "Failed to render watermark to: " + destPath;
                        return false;
                    }
                    return true;
                };

                TagRecipe::Options wmRecipeOpts = perFile;
                wmRecipeOpts.destinationDirectory.clear();
                wmRecipeOpts.overwriteInPlace = false;
                wmRecipeOpts.copyTagsFromFile = srcPath;

                MediaFile destMediaFile = file;
                destMediaFile.path = destPath;
                item.command = TagRecipe::forFile(destMediaFile, plan.newTime, wmRecipeOpts);
            } else {
                const std::string tempPath = srcPath + ".ege_wm_tmp.jpg";

                item.cleanupAction = [tempPath]() {
                    if (ege::fileExists(tempPath)) ege::removeFile(tempPath);
                };

                item.preAction = [srcPath, tempPath, wmOpts = m_watermark, wmText, shouldBackup](std::string* err) {
                    if (shouldBackup && !FileUtils::createBackupFile(srcPath, err)) {
                        return false;
                    }
                    if (ege::fileExists(tempPath)) ege::removeFile(tempPath);
                    if (!WatermarkRenderer::applyToFile(srcPath, tempPath, wmOpts, wmText)) {
                        if (ege::fileExists(tempPath)) ege::removeFile(tempPath);
                        if (err) *err = "Failed to render watermark to temporary file.";
                        return false;
                    }
                    return true;
                };

                TagRecipe::Options wmRecipeOpts = perFile;
                wmRecipeOpts.destinationDirectory.clear();
                wmRecipeOpts.overwriteInPlace = false;
                wmRecipeOpts.copyTagsFromFile = srcPath;
                wmRecipeOpts.renameMask.clear();
                wmRecipeOpts.renameSourceTag.clear();

                MediaFile tempMediaFile = file;
                tempMediaFile.path = tempPath;
                item.command = TagRecipe::forFile(tempMediaFile, plan.newTime, wmRecipeOpts);

                const std::string finalPath = (!finalName.empty() && finalName != file.fileName())
                    ? ege::joinPath(ege::parentDirOf(srcPath), finalName)
                    : srcPath;

                item.postAction = [srcPath, tempPath, finalPath](std::string* err) {
                    if (!FileUtils::atomicReplaceFile(tempPath, srcPath, err)) return false;
                    if (finalPath != srcPath) {
                        return FileUtils::atomicReplaceFile(srcPath, finalPath, err);
                    }
                    return true;
                };
            }
        } else {
            item.command = TagRecipe::forFile(file, plan.newTime, perFile);
            if (shouldBackup) {
                item.preAction = [srcPath = file.path](std::string* err) {
                    return FileUtils::createBackupFile(srcPath, err);
                };
            }
        }

        // Atomic companion sidecar rename synchronization
        if (renaming && !finalName.empty() && finalName != file.fileName()) {
            const std::string targetDir = options.destinationDirectory.empty()
                ? ege::parentDirOf(file.path)
                : options.destinationDirectory;
            const std::string finalMediaPath = ege::joinPath(targetDir, finalName);
            const std::string srcPath = file.path;

            if (options.writeToSidecar) {
                const std::string oldSidecarPath = (file.hasSidecar && !file.sidecarPath.empty())
                    ? file.sidecarPath
                    : ege::joinPath(ege::parentDirOf(file.path),
                                    ege::completeBaseNameOf(file.path) + ".xmp");
                const std::string newSidecarName =
                    (file.hasSidecar && ege::endsWithIgnoreCase(file.sidecarPath, file.fileName() + ".xmp"))
                        ? (finalName + ".xmp")
                        : (ege::completeBaseNameOf(finalName) + ".xmp");
                const std::string newSidecarPath = ege::joinPath(targetDir, newSidecarName);

                auto existingPost = item.postAction;
                item.postAction = [existingPost, srcPath, finalMediaPath, oldSidecarPath, newSidecarPath](std::string* err) {
                    if (existingPost && !existingPost(err)) return false;
                    if (ege::fileExists(srcPath) && srcPath != finalMediaPath) {
                        if (!FileUtils::atomicReplaceFile(srcPath, finalMediaPath, err)) return false;
                    }
                    if (ege::fileExists(oldSidecarPath) && oldSidecarPath != newSidecarPath) {
                        if (!FileUtils::atomicReplaceFile(oldSidecarPath, newSidecarPath, err)) return false;
                    }
                    return true;
                };
            } else if (file.hasSidecar && !file.sidecarPath.empty()) {
                const std::string oldSidecarPath = file.sidecarPath;
                const std::string newSidecarName =
                    ege::endsWithIgnoreCase(oldSidecarPath, file.fileName() + ".xmp")
                        ? (finalName + ".xmp")
                        : (ege::completeBaseNameOf(finalName) + ".xmp");
                const std::string newSidecarPath = ege::joinPath(targetDir, newSidecarName);

                auto existingPost = item.postAction;
                item.postAction = [existingPost, oldSidecarPath, newSidecarPath,
                                   isCopy = !options.destinationDirectory.empty()](std::string* err) {
                    if (existingPost && !existingPost(err)) return false;
                    if (ege::fileExists(oldSidecarPath)) {
                        if (isCopy) {
                            if (!ege::copyFile(oldSidecarPath, newSidecarPath, true)) {
                                if (err) *err = "Failed to copy sidecar to: " + newSidecarPath;
                                return false;
                            }
                        } else {
                            if (!FileUtils::atomicReplaceFile(oldSidecarPath, newSidecarPath, err)) {
                                return false;
                            }
                        }
                    }
                    return true;
                };
            }
        }

        if (item.command.isEmpty() && !item.preAction) continue;
        items.push_back(std::move(item));
    }
    return items;
}

std::vector<MediaFile> FileGridModel::filesToWrite() const {
    std::vector<MediaFile> files;
    for (size_t row = 0; row < m_files.size(); ++row) {
        if (rowWillChange(row)) files.push_back(m_files[row]);
    }
    return files;
}

void FileGridModel::applyOutcome(const BatchRunner::Outcome& outcome) {
    const auto it = m_rowByPath.find(outcome.path);
    if (it == m_rowByPath.end()) return;

    MediaFile& file = m_files[it->second];
    file.error = outcome.ok ? std::string{} : outcome.message;
    if (outcome.ok) {
        m_pendingRefresh.push_back(outcome.path);
        m_writtenThisSession.insert(outcome.path);
    }
    onModelChanged.emit();
}

void FileGridModel::refreshWritten() {
    if (m_pendingRefresh.empty()) return;

    std::vector<std::string> paths = std::move(m_pendingRefresh);
    m_pendingRefresh.clear();
    std::unordered_map<std::string, std::string> sidecars;
    for (const std::string& path : paths) {
        const auto it = m_rowByPath.find(path);
        if (it != m_rowByPath.end()) {
            m_files[it->second].metadataLoaded = false;
            if (m_files[it->second].hasSidecar && !m_files[it->second].sidecarPath.empty()) {
                sidecars[path] = m_files[it->second].sidecarPath;
            }
        }
    }

    m_metadataBusy = true;
    setLoading(true);
    const uint64_t gen = m_generation;
    enqueueWorker([this, gen, paths = std::move(paths), sidecars = std::move(sidecars)]() {
        if (!m_reader) return;
        auto meta = m_reader->read(paths, sidecars);
        postToUi([this, gen, meta = std::move(meta)]() {
            if (gen != m_generation) return;
            m_metadataBusy = false;
            applyMetadata(gen, meta);
            requestNextMetadataBatch();
        });
    });
}

void FileGridModel::setLoading(bool loading) {
    if (m_loading == loading) return;
    m_loading = loading;
    onLoadingChanged.emit(loading);
}

int FileGridModel::writableCount() const {
    int count = 0;
    for (const MediaFile& file : m_files) {
        if (file.isWritable()) ++count;
    }
    return count;
}

int FileGridModel::unsupportedCount() const {
    return static_cast<int>(m_files.size()) - writableCount();
}

int64_t FileGridModel::totalBytes() const {
    int64_t total = 0;
    for (const MediaFile& file : m_files) total += file.sizeBytes;
    return total;
}
