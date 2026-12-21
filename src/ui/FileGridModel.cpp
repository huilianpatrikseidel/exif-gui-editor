#include "ui/FileGridModel.h"

#include <algorithm>
#include <unordered_set>

#include "core/AppSettings.h"
#include "geo/PlaceLookup.h"
#include "ui/BatchPlanBuilder.h"
#include "ui/FileTileProjector.h"
#include "ui/MetadataBatchLoader.h"

namespace {

ege::FileTileProjector::Context makeContext(
    const std::vector<MediaFile>& files,
    const std::vector<ege::FileEditState>& edits,
    const std::vector<DatePlanner::Plan>& plans,
    const std::vector<GeoResolver::Result>& geoResults,
    const std::vector<std::string>& newNames,
    const std::unordered_map<std::string, GeoPlace>& places,
    const FileFilter& filter,
    const std::vector<size_t>& visibleRows,
    const std::unordered_set<std::string>& writtenThisSession) {
    return {
        files, edits, plans, geoResults, newNames, places,
        filter, visibleRows, writtenThisSession
    };
}

}  // namespace

FileGridModel::FileGridModel(ege::IUiDispatcher* dispatcher)
    : m_loader(std::make_unique<ege::MetadataBatchLoader>(dispatcher)) {
    m_loader->onReaderReady.connect([this]() { requestNextMetadataBatch(); });
    m_loader->onSessionProblem.connect([this](const std::string& err) {
        setLoading(false);
        onSessionProblem.emit(err);
    });
}

FileGridModel::~FileGridModel() {
    m_loader.reset();
}

FileGridModel::TileViewData FileGridModel::tileAtVisibleRow(size_t visibleIdx) const {
    if (visibleIdx >= m_viewFilter.visibleRowCount()) return {};
    return tileAtRow(m_viewFilter.sourceRowForVisible(visibleIdx));
}

FileGridModel::TileViewData FileGridModel::tileAtRow(size_t row) const {
    return ege::FileTileProjector::tileAtRow(
        makeContext(m_files, m_editStore.states(), m_plans, m_geoResults, m_newNames,
                    m_places, m_viewFilter.filter(), m_viewFilter.visibleRows(),
                    m_writtenThisSession),
        row);
}

void FileGridModel::cancelScan() {
    if (m_loader) m_loader->cancelScan();
}

void FileGridModel::clear() {
    if (m_loader) m_loader->cancelScan();
    ++m_generation;
    m_files.clear();
    m_editStore.clear();
    m_plans.clear();
    m_newNames.clear();
    m_seqNumbers.clear();
    m_rawWillChange.clear();
    m_geoResults.clear();
    m_routePoints.clear();
    m_places.clear();
    m_rowByPath.clear();
    m_viewFilter.clearVisible();
    m_writtenThisSession.clear();
    m_pendingRefresh.clear();
    m_nextMetadataRow = 0;
    onModelChanged.emit();
    onSummaryChanged.emit();
}

void FileGridModel::load(const std::vector<std::string>& paths, bool recursive) {
    clear();
    setLoading(true);
    const uint64_t gen = m_generation;
    m_loader->startScan(paths, recursive, gen, [this](uint64_t g, std::vector<MediaFile> files) {
        applyScanResults(g, std::move(files));
    });
}

void FileGridModel::append(const std::vector<std::string>& paths, bool recursive) {
    if (m_files.empty()) {
        load(paths, recursive);
        return;
    }
    if (m_loader) m_loader->cancelScan();
    setLoading(true);
    const uint64_t gen = m_generation;
    m_loader->startScan(paths, recursive, gen, [this](uint64_t g, std::vector<MediaFile> files) {
        applyAppendResults(g, std::move(files));
    });
}

void FileGridModel::applyScanResults(uint64_t generation, std::vector<MediaFile> files) {
    if (generation != m_generation) return;

    m_files = std::move(files);
    m_editStore.reset(m_files.size());
    m_viewFilter.resetOrder(m_files.size());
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

    const size_t oldCount = m_files.size();
    bool added = false;
    for (auto& mf : files) {
        if (m_rowByPath.find(mf.path) != m_rowByPath.end()) continue;
        const size_t newRow = m_files.size();
        m_rowByPath[mf.path] = newRow;
        m_files.push_back(std::move(mf));
        m_editStore.appendEmpty();
        added = true;
    }
    if (!added) {
        if ((!m_loader || !m_loader->isMetadataBusy()) && m_nextMetadataRow >= m_files.size()) {
            setLoading(false);
        }
        return;
    }

    m_viewFilter.appendOrder(oldCount, m_files.size());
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
    return ege::FileTileProjector::buildReviewRows(
        makeContext(m_files, m_editStore.states(), m_plans, m_geoResults, m_newNames,
                    m_places, m_viewFilter.filter(), m_viewFilter.visibleRows(),
                    m_writtenThisSession));
}

void FileGridModel::requestNextMetadataBatch() {
    if (!m_loader || !m_loader->readerReady() || m_loader->isMetadataBusy()) return;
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

    m_loader->requestMetadataBatch(
        m_generation, std::move(batch), std::move(sidecars), std::move(toInspect),
        [this](uint64_t gen, std::unordered_map<std::string, MediaMetadata> meta) {
            if (gen != m_generation) return;
            applyMetadata(gen, meta);
            requestNextMetadataBatch();
        },
        [this](uint64_t gen, std::unordered_map<std::string, std::string> problems) {
            applyPreflight(gen, problems);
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
        recomputePlans();
    }
}

const FileGridModel::FileEditState* FileGridModel::editStateForId(uint64_t id) const noexcept {
    return m_editStore.forId(id);
}

const FileGridModel::FileEditState* FileGridModel::editStateAtRow(size_t row) const noexcept {
    return m_editStore.atRow(row);
}

bool FileGridModel::hasAnyGalleryEdits() const {
    return m_editStore.hasAnyGalleryEdits();
}

bool FileGridModel::hasAnyMapEdits() const {
    return m_editStore.hasAnyMapEdits();
}

bool FileGridModel::hasAnyWatermarkEdits() const {
    return m_editStore.hasAnyWatermarkEdits();
}

bool FileGridModel::hasAnyRelativePlannedDateChange() const {
    return ege::FileTileProjector::hasAnyRelativePlannedDateChange(
        makeContext(m_files, m_editStore.states(), m_plans, m_geoResults, m_newNames,
                    m_places, m_viewFilter.filter(), m_viewFilter.visibleRows(),
                    m_writtenThisSession));
}

void FileGridModel::resetAllEdits() {
    m_editStore.reset(m_files.size());
    recomputePlans();
}

void FileGridModel::setDateChangeForTargets(const DateChange& change, uint64_t groupId,
                                            const std::vector<uint64_t>& targetIds) {
    m_editStore.setDateChange(change, groupId, m_files.size(), m_viewFilter.visibleRows(), targetIds);
    recomputePlans();
}

size_t FileGridModel::mutateDateChangesForTargets(
    uint64_t groupId,
    const std::vector<uint64_t>& targetIds,
    const std::function<bool(size_t row, const MediaFile& file, DateChange& dc)>& mutator) {
    const size_t mutated = m_editStore.mutateDateChanges(
        groupId, m_files.size(), m_viewFilter.visibleRows(), targetIds, m_files, mutator);
    if (mutated > 0) recomputePlans();
    return mutated;
}

void FileGridModel::setDateChange(const DateChange& change) {
    setDateChangeForTargets(change, 0, {});
}

DateChange FileGridModel::dateChange() const {
    return m_editStore.firstDateChange();
}

void FileGridModel::setRenameMaskForTargets(const std::string& mask,
                                            const std::vector<uint64_t>& targetIds) {
    m_editStore.setRenameMask(mask, m_files.size(), m_viewFilter.visibleRows(), targetIds);
    recomputePlans();
}

void FileGridModel::setRenameMask(const std::string& mask) {
    setRenameMaskForTargets(mask, {});
}

std::string FileGridModel::renameMaskError() const {
    return m_editStore.firstRenameMaskError();
}

bool FileGridModel::rowWillChange(size_t row) const {
    return ege::FileTileProjector::rowWillChange(
        makeContext(m_files, m_editStore.states(), m_plans, m_geoResults, m_newNames,
                    m_places, m_viewFilter.filter(), m_viewFilter.visibleRows(),
                    m_writtenThisSession),
        row);
}

int FileGridModel::filteredOutCount() const {
    return m_viewFilter.filteredOutCount(m_files.size());
}

std::vector<std::string> FileGridModel::camerasPresent() const {
    return ege::FileViewFilterSort::camerasPresent(m_files);
}

void FileGridModel::setMetadataChangeForTargets(const MetadataChange& change,
                                                const std::vector<uint64_t>& targetIds) {
    m_editStore.setMetadataChange(change, m_files.size(), m_viewFilter.visibleRows(), targetIds);
    recomputePlans();
}

void FileGridModel::setMetadataChange(const MetadataChange& change) {
    setMetadataChangeForTargets(change, {});
}

MetadataChange FileGridModel::metadataChange() const {
    return m_editStore.firstMetadataChange();
}

void FileGridModel::setPrivacyChangeForTargets(const PrivacyChange& change,
                                               const std::vector<uint64_t>& targetIds) {
    m_editStore.setPrivacyChange(change, m_files.size(), m_viewFilter.visibleRows(), targetIds);
    recomputePlans();
}

void FileGridModel::setPrivacyChange(const PrivacyChange& change) {
    setPrivacyChangeForTargets(change, {});
}

PrivacyChange FileGridModel::privacyChange() const {
    return m_editStore.firstPrivacyChange();
}

void FileGridModel::setWatermarkOptionsForTargets(const WatermarkRenderer::Options& options,
                                                  const std::vector<uint64_t>& targetIds) {
    m_editStore.setWatermarkOptions(options, m_files.size(), m_viewFilter.visibleRows(), targetIds);
    recomputePlans();
}

void FileGridModel::setWatermarkOptions(const WatermarkRenderer::Options& options) {
    setWatermarkOptionsForTargets(options, {});
}

WatermarkRenderer::Options FileGridModel::watermarkOptions() const {
    return m_editStore.firstWatermarkOptions();
}

void FileGridModel::setFilter(const FileFilter& filter) {
    m_viewFilter.setFilter(filter);
    recomputePlans();
}

void FileGridModel::setStickyIds(const std::vector<uint64_t>& ids) {
    m_viewFilter.setStickyIds(ids);
    if (m_viewFilter.filter().editStatus != FileFilter::EditStatusFilter::Everything) {
        m_viewFilter.rebuild(m_files, m_editStore.states(), m_plans, m_rawWillChange);
        onModelChanged.emit();
        onSummaryChanged.emit();
    }
}

void FileGridModel::setSortOrder(const FileSortOrder& order) {
    if (!m_viewFilter.setSortOrder(order)) return;
    recomputePlans();
}

std::vector<size_t> FileGridModel::displayOrderRows() const {
    return m_viewFilter.displayOrderRows(m_files, m_editStore.states(), m_plans);
}

bool FileGridModel::reorderCustom(const std::vector<uint64_t>& movedIds, size_t targetVisibleIndex) {
    if (!m_viewFilter.applyCustomMove(movedIds, targetVisibleIndex, m_files, m_editStore.states(), m_plans)) {
        return false;
    }
    recomputePlans();
    return true;
}

void FileGridModel::restoreCustomOrder(const FileSortOrder& sortOrder, const std::vector<size_t>& customOrder) {
    m_viewFilter.setCustomOrder(customOrder, m_files.size());
    m_viewFilter.setSortOrder(sortOrder);
    recomputePlans();
}

void FileGridModel::restoreEditStates(std::vector<FileEditState> states) {
    m_editStore.restore(std::move(states), m_files.size());
    recomputePlans();
}

void FileGridModel::applyEditPatch(const std::vector<std::pair<size_t, FileEditState>>& patch) {
    m_editStore.applyPatch(patch, m_files.size());
    recomputePlans();
}

std::vector<uint64_t> FileGridModel::visibleIdsAtPosition(double lat, double lon) const {
    return ege::FileTileProjector::visibleIdsAtPosition(
        makeContext(m_files, m_editStore.states(), m_plans, m_geoResults, m_newNames,
                    m_places, m_viewFilter.filter(), m_viewFilter.visibleRows(),
                    m_writtenThisSession),
        lat, lon);
}

int FileGridModel::pendingGeoCount() const {
    return ege::FileTileProjector::pendingGeoCount(m_geoResults);
}

void FileGridModel::setGeoChangeForTargets(const GeoChange& change,
                                           const std::vector<uint64_t>& targetIds) {
    m_editStore.setGeoChange(change, m_files.size(), m_viewFilter.visibleRows(), targetIds);
    recomputePlans();
}

void FileGridModel::applyGeoModeForTargets(const GeoChange& templateGeo,
                                           const std::vector<uint64_t>& targetIds) {
    m_editStore.applyGeoMode(templateGeo, m_files.size(), m_viewFilter.visibleRows(), targetIds);
    recomputePlans();
}

void FileGridModel::setGeoTimeBoundsForTargets(int maxInterpSecs,
                                               int maxExtrapSecs,
                                               bool unlimitedTimeWindow,
                                               const std::vector<uint64_t>& targetIds) {
    m_editStore.setGeoTimeBounds(
        maxInterpSecs, maxExtrapSecs, unlimitedTimeWindow,
        m_files.size(), m_viewFilter.visibleRows(), targetIds);
    recomputePlans();
}

void FileGridModel::clearPinForTargets(const std::vector<uint64_t>& targetIds) {
    m_editStore.clearPins(m_files.size(), m_viewFilter.visibleRows(), targetIds);
    recomputePlans();
}

void FileGridModel::setGeoChange(const GeoChange& change) {
    setGeoChangeForTargets(change, {});
}

void FileGridModel::recomputeGeo() {
    recomputeGeoForOrder(m_viewFilter.visibleRows());
}

void FileGridModel::recomputeGeoForOrder(const std::vector<size_t>& orderedRows) {
    auto out = ege::BatchPlanBuilder::computeGeo(
        m_files, m_editStore.states(), m_plans, orderedRows, m_viewFilter.filter());
    m_geoResults = std::move(out.results);
    m_routePoints = std::move(out.routePoints);
    m_routeDashed = out.routeDashed;
    m_trackError = std::move(out.trackError);
    requestPlaces();
}

std::string FileGridModel::placeNameFor(const GeoPoint& point) const {
    return ege::FileTileProjector::placeNameFor(m_places, point);
}

std::vector<MapMarkerCluster> FileGridModel::positionMarkers(int limit) const {
    return ege::FileTileProjector::positionMarkers(
        makeContext(m_files, m_editStore.states(), m_plans, m_geoResults, m_newNames,
                    m_places, m_viewFilter.filter(), m_viewFilter.visibleRows(),
                    m_writtenThisSession),
        limit);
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
    for (const FileEditState& edit : m_editStore.states()) {
        want(edit.geo.manualPosition);
    }
    if (wanted.empty() || !m_loader) return;

    m_loader->requestPlaces(
        m_generation, std::move(wanted),
        [this](uint64_t gen, std::unordered_map<std::string, GeoPlace> places) {
            applyPlaces(gen, places);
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

void FileGridModel::recomputePlans() {
    m_editStore.ensureSized(m_files.size());
    const auto& edits = m_editStore.states();

    std::vector<DateChange> changes;
    std::vector<uint64_t> groupIds;
    changes.reserve(m_files.size());
    groupIds.reserve(m_files.size());
    for (const FileEditState& edit : edits) {
        changes.push_back(edit.date);
        groupIds.push_back(edit.dateGroupId);
    }

    const std::vector<DatePlanner::Plan> emptyPlans;
    const std::vector<size_t> sortOrder = m_viewFilter.displayOrderRows(m_files, edits, emptyPlans);
    m_plans = DatePlanner::planPerFile(m_files, changes, groupIds, sortOrder);

    const std::vector<size_t> displayOrder = m_viewFilter.displayOrderRows(m_files, edits, m_plans);
    recomputeGeoForOrder(displayOrder);

    auto renamePlan = ege::BatchPlanBuilder::computeRenamePlans(
        m_files, edits, m_plans, displayOrder, m_viewFilter.filter());
    m_newNames = std::move(renamePlan.newNames);
    m_seqNumbers = std::move(renamePlan.seqNumbers);

    m_rawWillChange.assign(m_files.size(), false);
    for (size_t row = 0; row < m_files.size(); ++row) {
        m_rawWillChange[row] = ege::BatchPlanBuilder::rowWillChange(
            row, m_files, edits, m_plans, m_geoResults, m_newNames, m_viewFilter.filter());
    }
    m_viewFilter.rebuild(m_files, edits, m_plans, m_rawWillChange);

    onModelChanged.emit();
    onSummaryChanged.emit();
}

int FileGridModel::plannedChangeCount() const {
    return ege::FileTileProjector::plannedChangeCount(
        makeContext(m_files, m_editStore.states(), m_plans, m_geoResults, m_newNames,
                    m_places, m_viewFilter.filter(), m_viewFilter.visibleRows(),
                    m_writtenThisSession));
}

int FileGridModel::plannedChangeAlreadyWrittenCount() const {
    return ege::FileTileProjector::plannedChangeAlreadyWrittenCount(
        makeContext(m_files, m_editStore.states(), m_plans, m_geoResults, m_newNames,
                    m_places, m_viewFilter.filter(), m_viewFilter.visibleRows(),
                    m_writtenThisSession));
}

int64_t FileGridModel::plannedBytes() const {
    return ege::FileTileProjector::plannedBytes(
        makeContext(m_files, m_editStore.states(), m_plans, m_geoResults, m_newNames,
                    m_places, m_viewFilter.filter(), m_viewFilter.visibleRows(),
                    m_writtenThisSession));
}

std::vector<BatchRunner::Item> FileGridModel::buildBatch(
    const TagRecipe::Options& options) const {
    return ege::BatchPlanBuilder::buildBatch(
        m_files, m_editStore.states(), m_plans, m_geoResults,
        m_newNames, displayOrderRows(), m_seqNumbers, m_viewFilter.filter(), options);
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

    if (m_loader) {
        setLoading(true);
        m_loader->requestRefresh(
            m_generation, std::move(paths), std::move(sidecars),
            [this](uint64_t gen, std::unordered_map<std::string, MediaMetadata> meta) {
                if (gen != m_generation) return;
                applyMetadata(gen, meta);
                requestNextMetadataBatch();
            });
    }
}

void FileGridModel::setLoading(bool loading) {
    if (m_loading == loading) return;
    m_loading = loading;
    onLoadingChanged.emit(loading);
}

int FileGridModel::writableCount() const {
    return ege::FileTileProjector::writableCount(m_files);
}

int FileGridModel::unsupportedCount() const {
    return static_cast<int>(m_files.size()) - writableCount();
}

int64_t FileGridModel::totalBytes() const {
    return ege::FileTileProjector::totalBytes(m_files);
}
