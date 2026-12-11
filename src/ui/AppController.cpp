#include "ui/AppController.h"

#include "common/I18n.h"
#include "common/PlatformPaths.h"
#include "common/Utf8.h"
#include "core/AppSettings.h"
#include "core/FilenameDateParser.h"
#include "core/PreflightCheck.h"
#include "core/RenameMask.h"
#include "core/TagRecipe.h"
#include "exiftool/ExifToolLocator.h"
#include "geo/TrackLog.h"
#include "ui/ExportController.h"
#include "ui/FileGridModel.h"

#include <algorithm>
#include <cmath>

#ifndef EGE_APP_VERSION
#  define EGE_APP_VERSION "2.0.0.0"
#endif

namespace {

constexpr const char* kExifToolTempSuffix = "_exiftool_tmp";
constexpr int kProgressPollMs = 250;
constexpr int64_t kWorthWatchingBytes = 64LL * 1024 * 1024;
constexpr bool kRecursiveScan = true;

}  // namespace

AppController::AppController(ege::IUiDispatcher* dispatcher)
    : m_model(std::make_unique<FileGridModel>(dispatcher))
    , m_export(std::make_unique<ExportController>(dispatcher)) {
    m_dateChange.date = ege::Date::currentDate();
    m_dateChange.time = ege::Time(12, 0, 0);

    m_createBackup = AppSettings::instance().createBackup();
    m_preserveFileModified = AppSettings::instance().preserveFileModified();

    m_model->onSummaryChanged.connect([this]() { onStateChanged.emit(); });
    m_model->onLoadingChanged.connect([this](bool) { onStateChanged.emit(); });
    m_model->onSessionProblem.connect([this](const std::string& message) {
        onProblem.emit(ege::tr("AppController", "ExifTool unavailable"), message);
    });

    m_export->onProgress.connect([this](int done, int total, const std::string& currentFile) {
        m_exportDone = done;
        m_exportTotal = total;
        m_exportCurrentPath = currentFile;
        m_exportCurrentFile = currentFile.empty() ? std::string{} : ege::fileNameOf(currentFile);
        m_exportCurrentSize = currentFile.empty() ? 0 : ege::fileSize(currentFile);
        m_exportFileFraction = (m_exportCurrentSize >= kWorthWatchingBytes) ? 0.0 : -1.0;
        onExportChanged.emit();
    });

    m_export->onFileFinished.connect([this](const BatchRunner::Outcome& outcome) {
        m_model->applyOutcome(outcome);
        if (outcome.ok && removeOriginal()) {
            ege::removeFile(outcome.path);
        }
    });

    m_export->onFinished.connect([this](int succeeded, int failed, bool cancelled) {
        onExportComplete(succeeded, failed, cancelled);
    });

    m_export->onFailedToStart.connect([this](const std::string& message) {
        onExportChanged.emit();
        onStateChanged.emit();
        onProblem.emit(ege::tr("AppController", "Cannot start ExifTool"), message);
    });

    const ExifToolLocator::Result located =
        ExifToolLocator::locate(AppSettings::instance().exifToolPath());
    m_exifToolStatus = located.ok()
        ? ege::arg1(ege::tr("AppController", "ExifTool %1"), located.version)
        : ege::tr("AppController", "ExifTool not found");
    m_exifToolTooltip = located.ok() ? located.executable : located.error;
}

AppController::~AppController() = default;

bool AppController::hasFiles() const { return m_model->fileCount() > 0; }
bool AppController::loading() const { return m_model->isLoading(); }
bool AppController::exporting() const { return m_export->isBusy(); }

bool AppController::canExport() const {
    return m_model->plannedChangeCount() > 0 && !m_export->isBusy();
}

std::string AppController::summaryText() const {
    if (m_model->fileCount() == 0) {
        return ege::tr("AppController", "No files loaded.");
    }

    std::string text = ege::trn("AppController", "%n file(s)", m_model->fileCount()) +
                       " · " + ege::formatDataSize(m_model->totalBytes(), 1);
    if (m_model->unsupportedCount() > 0) {
        text += " · " + ege::trn("AppController", "%n cannot be written", m_model->unsupportedCount());
    }

    const int changeCount = m_model->plannedChangeCount();
    if (changeCount > 0) {
        text += "\n" + ege::trn("AppController", "%n file(s) will change", changeCount) +
                " · " + ege::formatDataSize(m_model->plannedBytes(), 1) +
                ege::tr("AppController", " to rewrite");
    }
    return text;
}

std::string AppController::statusText() const {
    if (m_model->isLoading()) return ege::tr("AppController", "Reading metadata…");
    if (m_model->fileCount() > 0) {
        return ege::trn("AppController", "%n file(s) loaded", m_model->fileCount());
    }
    return {};
}

// --- Date Change ------------------------------------------------------------

void AppController::setDateChange(const DateChange& change) {
    m_dateChange = change;
    m_model->setDateChange(m_dateChange);
    onOutputChanged.emit();
    onStateChanged.emit();
}

void AppController::setDateMode(DateChange::Mode mode) {
    if (m_dateChange.mode == mode) return;
    m_dateChange.mode = mode;
    setDateChange(m_dateChange);
}

void AppController::setDateShift(int days, int hours, int minutes, int seconds) {
    if (m_dateChange.days == days && m_dateChange.hours == hours &&
        m_dateChange.minutes == minutes && m_dateChange.seconds == seconds) return;
    m_dateChange.days = days;
    m_dateChange.hours = hours;
    m_dateChange.minutes = minutes;
    m_dateChange.seconds = seconds;
    setDateChange(m_dateChange);
}

void AppController::setDateAbsolute(ege::Date date, ege::Time time, bool applyDate, bool applyTime) {
    m_dateChange.date = date;
    m_dateChange.time = time;
    m_dateChange.applyDate = applyDate;
    m_dateChange.applyTime = applyTime;
    setDateChange(m_dateChange);
}

void AppController::setDateIncrementSeconds(int seconds) {
    if (m_dateChange.incrementSeconds == seconds) return;
    m_dateChange.incrementSeconds = seconds;
    setDateChange(m_dateChange);
}

void AppController::setDateFileTimestamps(bool setModified, bool setCreated) {
    if (m_dateChange.setFileModified == setModified && m_dateChange.setFileCreated == setCreated) return;
    m_dateChange.setFileModified = setModified;
    m_dateChange.setFileCreated = setCreated;
    setDateChange(m_dateChange);
}

std::vector<std::string> AppController::knownFilenamePatterns() const {
    return FilenameDateParser::knownPatterns();
}

// --- Output Options ---------------------------------------------------------

void AppController::setDestinationFolder(const std::string& folder) {
    const std::string path = ege::localPathFromUrlOrPath(folder);
    if (m_destinationFolder == path) return;
    m_destinationFolder = path;
    onOutputChanged.emit();
    onStateChanged.emit();
}

void AppController::setRemoveOriginal(bool remove) {
    if (m_removeOriginal == remove) return;
    m_removeOriginal = remove;
    onOutputChanged.emit();
}

void AppController::setCreateBackup(bool enabled) {
    if (m_createBackup == enabled) return;
    m_createBackup = enabled;
    AppSettings::instance().setCreateBackup(enabled);
    onOutputChanged.emit();
}

void AppController::setPreserveFileModified(bool enabled) {
    if (m_preserveFileModified == enabled) return;
    m_preserveFileModified = enabled;
    AppSettings::instance().setPreserveFileModified(enabled);
    onOutputChanged.emit();
}

void AppController::setWriteToSidecar(bool enabled) {
    if (m_writeToSidecar == enabled) return;
    m_writeToSidecar = enabled;
    onOutputChanged.emit();
    onStateChanged.emit();
}

// --- Rename & Presets -------------------------------------------------------

void AppController::setRenameMask(const std::string& mask) {
    if (m_renameMask == mask) return;
    m_renameMask = mask;
    m_model->setRenameMask(mask);
    onOutputChanged.emit();
    onStateChanged.emit();
}

std::string AppController::renameMaskError() const { return m_model->renameMaskError(); }
std::string AppController::defaultRenameMask() const { return RenameMask::defaultMask(); }
std::vector<std::string> AppController::renameTokens() const { return RenameMask::describeTokens(); }

std::vector<RenamePreset> AppController::factoryRenamePresets() const {
    return {
        {ege::tr("AppController", "Date & Time - Original Name"), "%Y-%m-%d %H-%M-%S - %f%-c.%e"},
        {ege::tr("AppController", "Date & Time (YYYY-MM-DD_HH-mm-ss)"), "%Y-%m-%d_%H-%M-%S%-c.%e"},
        {ege::tr("AppController", "Compact Date (YYYYMMDD_HHMMSS)"), "%Y%m%d_%H%M%S_%f%-c.%e"},
        {ege::tr("AppController", "Date Only (YYYY-MM-DD)"), "%Y-%m-%d_%f%-c.%e"},
        {ege::tr("AppController", "Original Name - Date & Time"), "%f_%Y-%m-%d_%H-%M-%S%-c.%e"},
    };
}

std::vector<RenamePreset> AppController::userRenamePresets() const {
    return AppSettings::instance().userRenamePresets();
}

void AppController::addUserRenamePreset(const std::string& name, const std::string& mask) {
    const std::string n = ege::trim(name);
    const std::string m = ege::trim(mask);
    if (n.empty() || m.empty()) return;
    auto list = AppSettings::instance().userRenamePresets();
    list.push_back({n, m});
    AppSettings::instance().setUserRenamePresets(list);
    onUserRenamePresetsChanged.emit();
}

void AppController::updateUserRenamePreset(int index, const std::string& name, const std::string& mask) {
    auto list = AppSettings::instance().userRenamePresets();
    if (index < 0 || static_cast<size_t>(index) >= list.size()) return;
    const std::string n = ege::trim(name);
    const std::string m = ege::trim(mask);
    if (n.empty() || m.empty()) return;
    list[static_cast<size_t>(index)] = {n, m};
    AppSettings::instance().setUserRenamePresets(list);
    onUserRenamePresetsChanged.emit();
}

void AppController::deleteUserRenamePreset(int index) {
    auto list = AppSettings::instance().userRenamePresets();
    if (index < 0 || static_cast<size_t>(index) >= list.size()) return;
    list.erase(list.begin() + index);
    AppSettings::instance().setUserRenamePresets(list);
    onUserRenamePresetsChanged.emit();
}

// --- Location & Map ---------------------------------------------------------

void AppController::pushGeoChange() {
    switch (m_geoMode) {
        case GeoTrackLog:   m_geo.mode = GeoChange::Mode::TrackLog; break;
        case GeoNeighbours: m_geo.mode = GeoChange::Mode::Neighbours; break;
        case GeoManual:     m_geo.mode = GeoChange::Mode::Manual; break;
        default:            m_geo.mode = GeoChange::Mode::None; break;
    }
    uint64_t effSel = m_selectedFileId;
    if (effSel == 0 && m_model && m_model->visibleRowCount() > 0) {
        effSel = m_model->tileAtVisibleRow(0).id;
    }
    m_geo.selectedFileId = effSel;
    m_model->setGeoChange(m_geo);
    onOutputChanged.emit();
    onStateChanged.emit();
}

void AppController::setPinTarget(int target) {
    const auto pt = static_cast<GeoChange::PinTarget>(std::clamp(target, 0, 2));
    if (m_geo.pinTarget == pt) return;
    m_geo.pinTarget = pt;
    pushGeoChange();
}

void AppController::setGeoMode(int mode) {
    if (m_geoMode == mode) return;
    m_geoMode = mode;
    pushGeoChange();
}

void AppController::setTrackFile(const std::string& file) {
    const std::string path = ege::localPathFromUrlOrPath(file);
    if (m_geo.trackFile == path) return;
    m_geo.trackFile = path;
    pushGeoChange();
}

void AppController::setGeoMaxInterpolationSecs(int seconds) {
    if (m_geo.maxInterpolationSecs == seconds) return;
    m_geo.maxInterpolationSecs = seconds;
    pushGeoChange();
}

void AppController::setGeoMaxExtrapolationSecs(int seconds) {
    if (m_geo.maxExtrapolationSecs == seconds) return;
    m_geo.maxExtrapolationSecs = seconds;
    pushGeoChange();
}

bool AppController::showPlaceNames() const {
    return AppSettings::instance().showPlaceNames();
}

void AppController::setShowPlaceNames(bool enabled) {
    if (AppSettings::instance().showPlaceNames() == enabled) return;
    AppSettings::instance().setShowPlaceNames(enabled);
    m_model->refreshPlaces();
    onOutputChanged.emit();
}

std::string AppController::geoStatus() const {
    if (m_geoMode == GeoNone) return {};

    const std::string problem = m_model->trackError();
    if (!problem.empty()) return problem;

    if (m_geoMode == GeoManual && !hasPin()) {
        return ege::tr("AppController", "Click the map to choose a position.");
    }

    const int pending = m_model->pendingGeoCount();
    if (pending == 0) {
        return (m_geoMode == GeoManual)
            ? ege::tr("AppController", "Every file here already carries a position.")
            : ege::tr("AppController", "No file is close enough in time to be given a position.");
    }
    return ege::trn("AppController", "%n file(s) will get a position.", pending);
}

std::string AppController::pinPlaceName() const {
    if (!hasPin()) return {};
    return m_model->placeNameFor(m_geo.manualPosition);
}

std::vector<MapMarkerCluster> AppController::mapMarkers() const {
    return m_model->positionMarkers();
}

std::optional<std::pair<double, double>> AppController::mapStartCenter() const {
    if (hasPin()) {
        return std::make_pair(m_geo.manualPosition.latitude, m_geo.manualPosition.longitude);
    }
    const auto markers = m_model->positionMarkers(1);
    if (markers.empty()) return std::nullopt;
    return std::make_pair(markers.front().latitude, markers.front().longitude);
}

void AppController::setPin(double latitude, double longitude) {
    GeoPoint point;
    point.latitude = latitude;
    point.longitude = longitude;
    if (!point.isValid()) return;

    m_geo.manualPosition = point;
    m_geoMode = GeoManual;
    pushGeoChange();
}

void AppController::clearPin() {
    if (!hasPin()) return;
    m_geo.manualPosition = GeoPoint();
    pushGeoChange();
}

void AppController::setMapVisible(bool visible) {
    if (m_mapVisible == visible) return;
    m_mapVisible = visible;
    onOutputChanged.emit();
}

void AppController::openPaths(const std::vector<std::string>& paths) {
    std::vector<std::string> cleaned;
    cleaned.reserve(paths.size());
    for (const std::string& p : paths) {
        const std::string local = ege::localPathFromUrlOrPath(p);
        if (!local.empty()) cleaned.push_back(local);
    }
    if (cleaned.empty()) return;
    m_selectedFileId = 0;
    m_model->load(cleaned, kRecursiveScan);
}

void AppController::appendPaths(const std::vector<std::string>& paths) {
    if (!m_model || paths.empty()) return;
    std::vector<std::string> cleaned;
    cleaned.reserve(paths.size());
    for (const std::string& raw : paths) {
        std::string p = ege::trim(raw);
        if (p.size() >= 2 && p.front() == '"' && p.back() == '"') {
            p = p.substr(1, p.size() - 2);
        }
        if (p.rfind("file:///", 0) == 0) p = p.substr(8);
        if (!p.empty()) cleaned.push_back(std::move(p));
    }
    if (cleaned.empty()) return;
    m_model->append(cleaned, kRecursiveScan);
}

void AppController::clearSession() {
    if (!m_model) return;
    m_selectedFileId = 0;
    m_model->clear();
    onSelectionChanged.emit(0);
    onStateChanged.emit();
}

void AppController::resetAllEdits() {
    m_dateChange = DateChange{};
    m_renameMask.clear();
    m_geo = GeoChange{};
    m_geoMode = GeoNone;
    m_metadata = MetadataChange{};
    m_privacy = PrivacyChange{};
    m_watermark = WatermarkRenderer::Options{};
    if (m_model) {
        m_model->setDateChange(m_dateChange);
        m_model->setRenameMask(m_renameMask);
        m_model->setGeoChange(m_geo);
        m_model->setMetadataChange(m_metadata);
        m_model->setPrivacyChange(m_privacy);
        m_model->setWatermarkOptions(m_watermark);
    }
    onOutputChanged.emit();
    onStateChanged.emit();
}

void AppController::setSelectedFileId(uint64_t id) {
    if (m_selectedFileId == id) return;
    m_selectedFileId = id;
    if (m_geoMode == GeoManual && m_geo.pinTarget == GeoChange::PinTarget::SelectedOnly) {
        pushGeoChange();
    }
    onSelectionChanged.emit(m_selectedFileId);
}

const MediaFile* AppController::selectedFile() const {
    if (!m_model) return nullptr;
    if (const MediaFile* f = m_model->fileById(m_selectedFileId)) return f;
    if (m_model->visibleRowCount() > 0) {
        const auto td = m_model->tileAtVisibleRow(0);
        return m_model->fileById(td.id);
    }
    return nullptr;
}

std::string AppController::selectedFilePlaceName() const {
    if (!m_model) return {};
    const MediaFile* f = selectedFile();
    if (!f || !f->position.isValid()) return {};
    return m_model->placeNameFor(f->position);
}

void AppController::loadMetadataFromSelected() {
    const MediaFile* f = selectedFile();
    if (!f) return;
    m_metadata.copyright = f->copyright;
    m_metadata.creator = f->creator;
    m_metadata.credit = f->credit;
    m_metadata.caption = f->caption;
    m_metadata.keywords = f->keywords;
    pushMetadataChange();
}

bool AppController::hasGalleryEdits() const {
    return !m_dateChange.isNoop() || !m_renameMask.empty() || !m_metadata.isNoop() || !m_privacy.isNoop();
}

bool AppController::hasMapEdits() const {
    return !m_geo.isNoop() && m_model && m_model->pendingGeoCount() > 0;
}

bool AppController::hasWatermarkEdits() const {
    return m_watermark.enabled && !m_watermark.text.empty();
}

bool AppController::hasOutputEdits() const {
    return m_model && m_model->plannedChangeCount() > 0;
}

std::vector<FileGridModel::ReviewRow> AppController::buildExportReviewRows() const {
    return m_model ? m_model->buildReviewRows() : std::vector<FileGridModel::ReviewRow>{};
}

void AppController::cancelScan() {
    if (m_model) m_model->cancelScan();
}

std::string AppController::exportConfirmation() const {
    const int count = m_model->plannedChangeCount();
    const int64_t bytes = m_model->plannedBytes();

    std::string message;
    if (m_writeToSidecar) {
        message = ege::trn(
            "AppController",
            "%n file(s) will have their metadata saved to sidecar (.xmp) files.\n\n"
            "The original media files will not be modified. Continue?",
            count);
    } else if (m_destinationFolder.empty()) {
        message = ege::arg1(
            ege::trn("AppController",
                     "%n file(s) will be rewritten in place, %1 in total.\n\n"
                     "The originals are replaced. Continue?",
                     count),
            ege::formatDataSize(bytes, 1));
    } else {
        message = ege::arg1(
            ege::trn("AppController", "%n file(s) will be written to %1.\n\nContinue?", count),
            ege::toNativeSeparators(m_destinationFolder));
    }

    // Repeat-export warning ONLY when relative shift and already-written count > 0 (CLAUDE.md invariant #10).
    const int repeats = m_model->plannedChangeAlreadyWrittenCount();
    if (m_dateChange.isRelative() && repeats > 0) {
        message = ege::trn(
                      "AppController",
                      "%n of these file(s) were already written once in this session.\n\n"
                      "This is a relative adjustment, so it applies on top of the change "
                      "already made rather than replacing it.\n\n",
                      repeats) +
                  message;
    }
    return message;
}

// --- Metadata ---------------------------------------------------------------

void AppController::setCopyright(const std::string& text) {
    if (m_metadata.copyright == text) return;
    m_metadata.copyright = text;
    pushMetadataChange();
}

void AppController::setCreator(const std::string& text) {
    if (m_metadata.creator == text) return;
    m_metadata.creator = text;
    pushMetadataChange();
}

void AppController::setCredit(const std::string& text) {
    if (m_metadata.credit == text) return;
    m_metadata.credit = text;
    pushMetadataChange();
}

void AppController::setCaption(const std::string& text) {
    if (m_metadata.caption == text) return;
    m_metadata.caption = text;
    pushMetadataChange();
}

std::string AppController::keywords() const {
    return ege::join(m_metadata.keywords, ", ");
}

void AppController::setKeywords(const std::string& text) {
    std::vector<std::string> parsed;
    for (const std::string& part : ege::split(text, ',', true)) {
        const std::string trimmed = ege::trim(part);
        if (!trimmed.empty()) parsed.push_back(trimmed);
    }
    if (m_metadata.keywords == parsed) return;
    m_metadata.keywords = std::move(parsed);
    pushMetadataChange();
}

void AppController::pushMetadataChange() {
    m_model->setMetadataChange(m_metadata);
    onOutputChanged.emit();
    onStateChanged.emit();
}

// --- Privacy ----------------------------------------------------------------

void AppController::setStripAll(bool enabled) {
    if (m_privacy.stripAll == enabled) return;
    m_privacy.stripAll = enabled;
    pushPrivacyChange();
}

void AppController::setStripCameraIdentity(bool enabled) {
    if (m_privacy.stripCameraIdentity == enabled) return;
    m_privacy.stripCameraIdentity = enabled;
    pushPrivacyChange();
}

void AppController::setStripGps(bool enabled) {
    if (m_privacy.stripGps == enabled) return;
    m_privacy.stripGps = enabled;
    pushPrivacyChange();
}

void AppController::setKeepDatesWhenStripping(bool enabled) {
    if (m_privacy.keepDates == enabled) return;
    m_privacy.keepDates = enabled;
    pushPrivacyChange();
}

std::string AppController::privacyWarning() const {
    if (!m_privacy.stripAll) return {};
    if (!m_privacy.keepDates) {
        return ege::tr("AppController",
                       "Every date will be removed as well. Photos will no longer know "
                       "when they were taken.");
    }
    return ege::tr("AppController",
                   "A video keeps its QuickTime creation date either way - it is part "
                   "of the file's structure, not metadata.");
}

void AppController::pushPrivacyChange() {
    m_model->setPrivacyChange(m_privacy);
    onOutputChanged.emit();
    onStateChanged.emit();
}

// --- Filters ----------------------------------------------------------------

void AppController::setFilterKinds(int kinds) {
    const auto value = static_cast<FileFilter::Kinds>(kinds);
    if (m_filter.kinds == value) return;
    m_filter.kinds = value;
    pushFilter();
}

void AppController::setFilterCamera(const std::string& camera) {
    if (m_filter.camera == camera) return;
    m_filter.camera = camera;
    pushFilter();
}

void AppController::setFilterName(const std::string& text) {
    if (m_filter.nameContains == text) return;
    m_filter.nameContains = text;
    pushFilter();
}

void AppController::setFilterFrom(const ege::Date& date) {
    if (m_filter.from == date) return;
    m_filter.from = date;
    pushFilter();
}

void AppController::setFilterTo(const ege::Date& date) {
    if (m_filter.to == date) return;
    m_filter.to = date;
    pushFilter();
}

void AppController::clearFilters() {
    if (m_filter.isNoop()) return;
    m_filter = FileFilter();
    pushFilter();
}

std::vector<std::string> AppController::camerasPresent() const {
    return m_model->camerasPresent();
}

std::string AppController::filterStatus() const {
    if (m_filter.isNoop()) return {};
    const int hidden = m_model->filteredOutCount();
    if (hidden == 0) return ege::tr("AppController", "Every file matches.");
    const int shown = m_model->fileCount() - hidden;
    if (shown == 0) return ege::tr("AppController", "No file matches. Nothing will be written.");
    return ege::trn("AppController", "%n file(s) hidden.", hidden);
}

void AppController::pushFilter() {
    m_model->setFilter(m_filter);
    onOutputChanged.emit();
    onStateChanged.emit();
}

// --- Export -----------------------------------------------------------------

void AppController::startExport() {
    if (m_export->isBusy()) return;

    TagRecipe::Options options;
    options.quickTimeUtc = AppSettings::instance().quickTimeUtc();
    options.destinationDirectory = m_destinationFolder;
    if (m_geo.mode == GeoChange::Mode::TrackLog) {
        options.geoTrackFile = m_geo.trackFile;
    }
    options.geoMaxInterpolationSecs = m_geo.maxInterpolationSecs;
    options.geoMaxExtrapolationSecs = m_geo.maxExtrapolationSecs;
    options.setFileModified = m_dateChange.setFileModified;
    options.setFileCreated = m_dateChange.setFileCreated;
    options.preserveFileModified = m_preserveFileModified;
    options.createBackup = m_createBackup;
    options.writeToSidecar = m_writeToSidecar;

    auto items = m_model->buildBatch(options);
    if (items.empty()) return;

    if (!m_writeToSidecar) {
        const PreflightCheck::SpaceCheck space =
            PreflightCheck::checkSpace(m_model->filesToWrite(), m_destinationFolder);
        if (!space.ok) {
            onProblem.emit(ege::tr("AppController", "Not enough space"), space.explanation);
            return;
        }
    }

    const ExifToolLocator::Result located =
        ExifToolLocator::locate(AppSettings::instance().exifToolPath());
    if (!located.ok()) {
        onProblem.emit(ege::tr("AppController", "Cannot start ExifTool"), located.error);
        return;
    }

    m_exportDone = 0;
    m_exportTotal = static_cast<int>(items.size());
    m_exportCurrentFile.clear();
    m_lastPollTime = std::chrono::steady_clock::now();
    onExportChanged.emit();
    onStateChanged.emit();

    m_export->start(located.executable, std::move(items));
}

void AppController::pollCurrentFile() {
    if (!exporting() || m_exportCurrentPath.empty() || m_exportCurrentSize < kWorthWatchingBytes) {
        return;
    }
    const auto now = std::chrono::steady_clock::now();
    if (std::chrono::duration_cast<std::chrono::milliseconds>(now - m_lastPollTime).count() < kProgressPollMs) {
        return;
    }
    m_lastPollTime = now;

    const int64_t written = ege::fileSize(m_exportCurrentPath + kExifToolTempSuffix);
    const double fraction = std::clamp(
        static_cast<double>(written) / static_cast<double>(m_exportCurrentSize), 0.0, 1.0);
    if (fraction > m_exportFileFraction) {
        m_exportFileFraction = fraction;
        onExportChanged.emit();
    }
}

void AppController::cancelExport() {
    m_export->cancel();
}

void AppController::onExportComplete(int succeeded, int failed, bool cancelled) {
    m_exportFileFraction = -1.0;
    m_exportCurrentPath.clear();
    m_model->refreshWritten();

    std::string summary;
    if (cancelled) {
        summary = ege::trn("AppController", "Cancelled after %n file(s).", succeeded + failed) + "\n";
    }
    summary += ege::trn("AppController", "%n written", succeeded);
    if (failed > 0) {
        summary += "\n" + ege::trn("AppController", "%n failed — see the tiles marked in red", failed);
    }

    onExportChanged.emit();
    onStateChanged.emit();
    onExportFinished.emit(summary, failed > 0);
}

// --- Watermark --------------------------------------------------------------

void AppController::setWatermarkEnabled(bool enabled) {
    if (m_watermark.enabled == enabled) return;
    m_watermark.enabled = enabled;
    pushWatermark();
}

void AppController::setWatermarkText(const std::string& text) {
    if (m_watermark.text == text) return;
    m_watermark.text = text;
    pushWatermark();
}

void AppController::setWatermarkPosition(int pos) {
    const auto p = static_cast<WatermarkRenderer::Position>(pos);
    if (m_watermark.position == p) return;
    m_watermark.position = p;
    pushWatermark();
}

void AppController::setWatermarkSizePercent(int size) {
    if (m_watermark.sizePercent == size) return;
    m_watermark.sizePercent = size;
    pushWatermark();
}

void AppController::setWatermarkOpacity(double opacity) {
    if (std::abs(m_watermark.opacity - opacity) < 1e-6) return;
    m_watermark.opacity = opacity;
    pushWatermark();
}

void AppController::setWatermarkDropShadow(bool shadow) {
    if (m_watermark.dropShadow == shadow) return;
    m_watermark.dropShadow = shadow;
    pushWatermark();
}

void AppController::pushWatermark() {
    m_model->setWatermarkOptions(m_watermark);
    onOutputChanged.emit();
    onStateChanged.emit();
}

// --- Settings ---------------------------------------------------------------

std::string AppController::theme() const {
    return AppSettings::instance().theme();
}

void AppController::setTheme(const std::string& theme) {
    if (AppSettings::instance().theme() == theme) return;
    AppSettings::instance().setTheme(theme);
    onThemeChanged.emit();
}

std::string AppController::language() const {
    return AppSettings::instance().language();
}

void AppController::setLanguage(const std::string& lang) {
    if (AppSettings::instance().language() == lang) return;
    AppSettings::instance().setLanguage(lang);
    ege::I18n::instance().setLanguage(lang);
    onLanguageChanged.emit();
}

bool AppController::quickTimeUtc() const {
    return AppSettings::instance().quickTimeUtc();
}

void AppController::setQuickTimeUtc(bool enabled) {
    if (AppSettings::instance().quickTimeUtc() == enabled) return;
    AppSettings::instance().setQuickTimeUtc(enabled);
    onSettingsChanged.emit();
}

std::string AppController::exifToolPath() const {
    return AppSettings::instance().exifToolPath();
}

void AppController::setExifToolPath(const std::string& path) {
    if (AppSettings::instance().exifToolPath() == path) return;
    AppSettings::instance().setExifToolPath(path);
    onSettingsChanged.emit();
}

std::string AppController::appVersion() const {
    return EGE_APP_VERSION;
}

std::string AppController::buildNumber() const {
    const std::string v = appVersion();
    const size_t idx = v.find_last_of('.');
    return (idx != std::string::npos) ? v.substr(idx + 1) : v;
}

std::string AppController::mapCacheDirectory() const {
    const std::string dir = ege::joinPath(ege::joinPath(ege::appLocalDataDir(), "cache"), "osm");
    ege::createDirectories(dir);
    return dir;
}
