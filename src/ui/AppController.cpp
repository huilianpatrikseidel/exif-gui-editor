#include "ui/AppController.h"

#include <algorithm>

#include "common/I18n.h"
#include "common/PlatformPaths.h"
#include "common/Utf8.h"
#include "core/RenameMask.h"
#include "ui/DateEditController.h"
#include "ui/ExportCoordinator.h"
#include "ui/FileEditState.h"
#include "ui/GeoController.h"
#include "ui/MetadataPrivacyController.h"
#include "ui/SessionController.h"

#ifndef EGE_APP_VERSION
#  define EGE_APP_VERSION "1.0.0.0"
#endif

namespace {

constexpr bool kRecursiveScan = true;
constexpr uint64_t kMergeRenameMask = 3;

}  // namespace

AppController::AppController(ege::IUiDispatcher* dispatcher)
    : m_model(std::make_unique<FileGridModel>(dispatcher)) {
    auto selIdFn = [this]() { return m_selectedFileId; };
    auto targetsFn = [this]() -> const std::vector<uint64_t>& { return activeTargetIds(); };
    auto recordFn = [this](std::string desc, uint64_t mergeId, std::function<void()> apply) {
        recordEditCommand(std::move(desc), mergeId, std::move(apply));
    };

    m_dateCtrl = std::make_unique<ege::DateEditController>(*m_model, selIdFn, targetsFn, recordFn);
    m_metaCtrl = std::make_unique<ege::MetadataPrivacyController>(*m_model, selIdFn, targetsFn, recordFn);
    m_geo = std::make_unique<ege::GeoController>(
        *m_model, selIdFn, targetsFn, recordFn, [this]() { onOutputChanged.emit(); });

    m_exportCoord = std::make_unique<ege::ExportCoordinator>(dispatcher, *m_model);
    m_exportCoord->onExportChanged.connect([this]() { onExportChanged.emit(); });
    m_exportCoord->onExportFinished.connect([this](const std::string& summary, bool hadErr) {
        onExportFinished.emit(summary, hadErr);
    });
    m_exportCoord->onOutputChanged.connect([this]() { onOutputChanged.emit(); });
    m_exportCoord->onStateChanged.connect([this]() { onStateChanged.emit(); });
    m_exportCoord->onProblem.connect([this](const std::string& title, const std::string& msg) {
        onProblem.emit(title, msg);
    });

    m_model->onSummaryChanged.connect([this]() { onStateChanged.emit(); });
    m_model->onLoadingChanged.connect([this](bool) { onStateChanged.emit(); });
    m_model->onSessionProblem.connect([this](const std::string& message) {
        onProblem.emit(ege::tr("AppController", "ExifTool unavailable"), message);
    });

    m_history.onStackChanged.connect([this]() { onUndoChanged.emit(); });
    m_history.onHistoryApplied.connect([this]() {
        onOutputChanged.emit();
        onStateChanged.emit();
    });
    m_presets.onUserRenamePresetsChanged.connect([this]() { onUserRenamePresetsChanged.emit(); });
    m_presets.onUserWorkflowPresetsChanged.connect([this]() { onUserWorkflowPresetsChanged.emit(); });

    const auto etInfo = ege::SessionController::probeExifTool(AppSettings::instance().exifToolPath());
    m_exifToolStatus = etInfo.status;
    m_exifToolTooltip = etInfo.tooltip;
}

AppController::~AppController() = default;

bool AppController::hasFiles() const { return m_model->fileCount() > 0; }
bool AppController::loading() const { return m_model->isLoading(); }
std::string AppController::summaryText() const { return ege::SessionController::summaryText(*m_model); }
std::string AppController::statusText() const { return ege::SessionController::statusText(*m_model, selectedFileCount()); }

// --- Undo / Redo & History ---------------------------------------------------

void AppController::recordEditCommand(std::string desc, uint64_t mergeId, std::function<void()> apply) {
    if (!m_model) return;
    ege::EditHistoryController::DraftBindings drafts{
        m_dateCtrl->draftDate(),
        *m_geo,
        m_metaCtrl->draftWatermark(),
        m_dateCtrl->activeDateGroupId(),
        m_dateCtrl->lastDateTargetIds()
    };
    m_history.record(*m_model, drafts, std::move(desc), mergeId, apply);
}

bool AppController::undo() { return m_history.undo(); }
bool AppController::redo() { return m_history.redo(); }
bool AppController::jumpToHistory(size_t targetCursor) { return m_history.jumpTo(targetCursor); }
void AppController::clearHistory() { m_history.clear(); }

// --- Date Change (delegated to DateEditController) --------------------------

DateChange AppController::dateChange() const { return m_dateCtrl->dateChange(); }
bool AppController::dateMixed() const { return m_dateCtrl->dateMixed(); }
void AppController::setDateChangeForTargets(const DateChange& change, const std::vector<uint64_t>& targetIds) {
    m_dateCtrl->setDateChangeForTargets(change, targetIds);
}
void AppController::setDateChange(const DateChange& change) { m_dateCtrl->setDateChange(change); }
void AppController::setDateMode(DateChange::Mode mode) { m_dateCtrl->setDateMode(mode); }
void AppController::setDateShift(int d, int h, int m, int s) { m_dateCtrl->setDateShift(d, h, m, s); }
void AppController::setDateAbsolute(ege::Date d, ege::Time t, bool ad, bool at) {
    m_dateCtrl->setDateAbsolute(d, t, ad, at);
}
void AppController::setDateAbsoluteDate(ege::Date date) { m_dateCtrl->setDateAbsoluteDate(date); }
void AppController::setDateAbsoluteTime(ege::Time time) { m_dateCtrl->setDateAbsoluteTime(time); }
void AppController::setDateAbsoluteFlags(bool ad, bool at) { m_dateCtrl->setDateAbsoluteFlags(ad, at); }
void AppController::setDateFilenameFallbackTime(bool en, ege::Time t) { m_dateCtrl->setDateFilenameFallbackTime(en, t); }
bool AppController::hasFilenameDateInTargets() const { return m_dateCtrl->hasFilenameDateInTargets(); }
bool AppController::applyFilenameDateToAbsolute() { return m_dateCtrl->applyFilenameDateToAbsolute(); }
void AppController::setDateIncrementSeconds(int s) { m_dateCtrl->setDateIncrementSeconds(s); }
void AppController::setDateFileTimestamps(bool mod, bool cr) { m_dateCtrl->setDateFileTimestamps(mod, cr); }
std::vector<std::string> AppController::knownFilenamePatterns() const { return m_dateCtrl->knownFilenamePatterns(); }

// --- Output Options (delegated to ExportCoordinator) ------------------------

std::string AppController::destinationFolder() const { return m_exportCoord->destinationFolder(); }
void AppController::setDestinationFolder(const std::string& folder) { m_exportCoord->setDestinationFolder(folder); }
bool AppController::removeOriginal() const { return m_exportCoord->removeOriginal(); }
void AppController::setRemoveOriginal(bool remove) { m_exportCoord->setRemoveOriginal(remove); }
bool AppController::createBackup() const { return m_exportCoord->createBackup(); }
void AppController::setCreateBackup(bool enabled) { m_exportCoord->setCreateBackup(enabled); }
bool AppController::preserveFileModified() const { return m_exportCoord->preserveFileModified(); }
void AppController::setPreserveFileModified(bool enabled) { m_exportCoord->setPreserveFileModified(enabled); }
bool AppController::writeToSidecar() const { return m_exportCoord->writeToSidecar(); }
void AppController::setWriteToSidecar(bool enabled) { m_exportCoord->setWriteToSidecar(enabled); }

// --- Rename & Presets -------------------------------------------------------

std::string AppController::renameMask() const {
    return ege::inspectEditField(
        m_model.get(), m_selectedFileId, std::string{},
        [](const ege::FileEditState& s) { return s.renameMaskText; },
        [](const std::string& a, const std::string& b) { return a == b; }).first;
}

bool AppController::renameMixed() const {
    return ege::inspectEditField(
        m_model.get(), m_selectedFileId, std::string{},
        [](const ege::FileEditState& s) { return s.renameMaskText; },
        [](const std::string& a, const std::string& b) { return a == b; }).second;
}

void AppController::setRenameMask(const std::string& mask) {
    if (!renameMixed() && renameMask() == mask) return;
    const auto targets = activeTargetIds();
    recordEditCommand(ege::tr("History", "Edit rename pattern"), kMergeRenameMask, [this, mask, targets]() {
        m_model->setRenameMaskForTargets(mask, targets);
    });
}

std::string AppController::renameMaskError() const {
    const std::string mask = renameMask();
    if (!mask.empty()) return RenameMask(mask).error();
    return m_model ? m_model->renameMaskError() : std::string{};
}

std::string AppController::defaultRenameMask() const { return RenameMask::defaultMask(); }
std::vector<std::string> AppController::renameTokens() const { return RenameMask::describeTokens(); }
std::vector<RenamePreset> AppController::factoryRenamePresets() const { return m_presets.factoryRenamePresets(); }
std::vector<RenamePreset> AppController::userRenamePresets() const { return m_presets.userRenamePresets(); }
void AppController::addUserRenamePreset(const std::string& n, const std::string& m) { m_presets.addUserRenamePreset(n, m); }
void AppController::updateUserRenamePreset(int i, const std::string& n, const std::string& m) {
    m_presets.updateUserRenamePreset(i, n, m);
}
void AppController::deleteUserRenamePreset(int i) { m_presets.deleteUserRenamePreset(i); }

std::vector<WorkflowPreset> AppController::userWorkflowPresets() const { return m_presets.userWorkflowPresets(); }
void AppController::saveCurrentAsWorkflowPreset(const std::string& name, bool incRen, bool incMeta, bool incPriv, bool incWm) {
    m_presets.saveWorkflowPreset(
        name, incRen, renameMask(), incMeta, metadataChange(), incPriv, privacyChange(), incWm, watermarkOptions());
}
void AppController::deleteWorkflowPreset(int i) { m_presets.deleteWorkflowPreset(i); }
bool AppController::applyWorkflowPreset(int index) {
    return m_presets.applyWorkflowPreset(
        index, m_model.get(), activeTargetIds(), m_metaCtrl->draftWatermark(),
        [this](std::string desc, std::function<void()> fn) {
            recordEditCommand(std::move(desc), 0, std::move(fn));
        });
}

// --- Location & Map (delegated to GeoController) -----------------------------

GeoChange AppController::geoChange() const { return m_geo->geoChange(); }
bool AppController::geoMixed() const { return m_geo->geoMixed(); }
int AppController::geoMode() const { return m_geo->geoMode(); }
void AppController::setGeoMode(int mode) { m_geo->setGeoMode(mode); }
std::string AppController::trackFile() const { return m_geo->trackFile(); }
void AppController::setTrackFile(const std::string& file) { m_geo->setTrackFile(file); }
int AppController::geoMaxInterpolationSecs() const { return m_geo->geoMaxInterpolationSecs(); }
void AppController::setGeoMaxInterpolationSecs(int s) { m_geo->setGeoMaxInterpolationSecs(s); }
int AppController::geoMaxExtrapolationSecs() const { return m_geo->geoMaxExtrapolationSecs(); }
void AppController::setGeoMaxExtrapolationSecs(int s) { m_geo->setGeoMaxExtrapolationSecs(s); }
bool AppController::geoUnlimitedTime() const { return m_geo->geoUnlimitedTime(); }
void AppController::setGeoUnlimitedTime(bool u) { m_geo->setGeoUnlimitedTime(u); }
std::string AppController::geoStatus() const { return m_geo->geoStatus(); }
bool AppController::showPlaceNames() const { return m_geo->showPlaceNames(); }
void AppController::setShowPlaceNames(bool en) { m_geo->setShowPlaceNames(en); }
double AppController::pinLatitude() const { return m_geo->pinLatitude(); }
double AppController::pinLongitude() const { return m_geo->pinLongitude(); }
bool AppController::hasPin() const { return m_geo->hasPin(); }
std::string AppController::pinPlaceName() const { return m_geo->pinPlaceName(); }
std::vector<MapMarkerCluster> AppController::mapMarkers() const { return m_geo->mapMarkers(); }
const std::vector<GeoPoint>& AppController::mapRoutePoints() const noexcept { return m_geo->mapRoutePoints(); }
bool AppController::mapRouteDashed() const noexcept { return m_geo->mapRouteDashed(); }
std::optional<std::pair<double, double>> AppController::mapStartCenter() const { return m_geo->mapStartCenter(); }
void AppController::setPin(double lat, double lon, bool coalesceDrag) { m_geo->setPin(lat, lon, coalesceDrag); }
void AppController::clearPin() { m_geo->clearPin(); }
void AppController::stripGpsFromMap() { m_geo->stripGps(); }
void AppController::selectFilesAtMarker(double lat, double lon) {
    auto ids = m_geo->visibleIdsAtMarker(lat, lon);
    if (!ids.empty()) setSelectedFileIds(ids, ids.front());
}

// --- Session & Selection ----------------------------------------------------

void AppController::openPaths(const std::vector<std::string>& paths) {
    const auto cleaned = ege::SessionController::normalizeInputPaths(paths);
    if (cleaned.empty()) return;
    m_selectedFileId = 0;
    m_selectedFileIds.clear();
    m_history.clear();
    m_model->load(cleaned, kRecursiveScan);
}

void AppController::appendPaths(const std::vector<std::string>& paths) {
    if (!m_model || paths.empty()) return;
    const auto cleaned = ege::SessionController::normalizeInputPaths(paths);
    if (cleaned.empty()) return;
    m_model->append(cleaned, kRecursiveScan);
}

void AppController::clearSession() {
    if (!m_model) return;
    m_selectedFileId = 0;
    m_selectedFileIds.clear();
    m_dateCtrl->resetDraft();
    m_geo->resetDraft();
    m_metaCtrl->resetDraft();
    m_history.clear();
    m_model->clear();
    onSelectionChanged.emit(0);
    onMultiSelectionChanged.emit(m_selectedFileIds);
    onStateChanged.emit();
}

void AppController::resetAllEdits() {
    recordEditCommand(ege::tr("History", "Reset all edits"), 0, [this]() {
        m_dateCtrl->resetDraft();
        m_geo->resetDraft();
        m_metaCtrl->resetDraft();
        if (m_model) m_model->resetAllEdits();
    });
}

void AppController::setSelectedFileId(uint64_t id) {
    if (id == 0) {
        clearFileSelection();
        return;
    }
    setSelectedFileIds({id}, id);
}

void AppController::setSelectedFileIds(std::vector<uint64_t> ids, uint64_t primaryId) {
    std::vector<uint64_t> clean;
    clean.reserve(ids.size());
    for (uint64_t id : ids) {
        if (id == 0) continue;
        if (std::find(clean.begin(), clean.end(), id) == clean.end()) clean.push_back(id);
    }
    const uint64_t nextPrimary = clean.empty()
        ? 0
        : (primaryId != 0 && std::find(clean.begin(), clean.end(), primaryId) != clean.end()
               ? primaryId
               : clean.back());

    if (m_selectedFileId == nextPrimary && m_selectedFileIds == clean) return;
    m_selectedFileId = nextPrimary;
    m_selectedFileIds = std::move(clean);
    if (m_model) {
        m_model->setStickyIds(m_selectedFileIds);
    }
    onSelectionChanged.emit(m_selectedFileId);
    onMultiSelectionChanged.emit(m_selectedFileIds);
}

void AppController::selectAllVisibleFiles() {
    if (!m_model) return;
    const size_t n = m_model->visibleRowCount();
    std::vector<uint64_t> ids;
    ids.reserve(n);
    for (size_t i = 0; i < n; ++i) {
        const uint64_t id = m_model->tileAtVisibleRow(i).id;
        if (id != 0) ids.push_back(id);
    }
    setSelectedFileIds(std::move(ids), m_selectedFileId);
}

void AppController::clearFileSelection() { setSelectedFileIds({}, 0); }

const MediaFile* AppController::selectedFile() const {
    if (!m_model) return nullptr;
    if (const MediaFile* f = m_model->fileById(m_selectedFileId)) return f;
    if (m_model->visibleRowCount() > 0) return m_model->fileById(m_model->tileAtVisibleRow(0).id);
    return nullptr;
}

std::string AppController::selectedFilePlaceName() const {
    if (!m_model) return {};
    const MediaFile* f = selectedFile();
    return (f && f->position.isValid()) ? m_model->placeNameFor(f->position) : std::string{};
}

const ege::FileEditState* AppController::editStateForId(uint64_t id) const noexcept {
    return m_model ? m_model->editStateForId(id) : nullptr;
}

void AppController::loadMetadataFromSelected() { m_metaCtrl->loadMetadataFromFile(selectedFile()); }

void AppController::copyAttributesFromFile(uint64_t sourceId, bool copyDate, bool copyGps, bool copyMetadata) {
    if (!m_model || sourceId == 0 || (!copyDate && !copyGps && !copyMetadata)) return;
    if (!m_model->fileById(sourceId)) return;

    std::vector<uint64_t> targets;
    if (!ege::SessionController::buildCopyAttributeTargets(*m_model, sourceId, activeTargetIds(), targets)) {
        return;
    }

    recordEditCommand(ege::tr("History", "Copy attributes from photo"), 0, [&]() {
        ege::SessionController::applyCopyAttributes(
            *m_model, sourceId, targets,
            [this](const std::vector<uint64_t>& ids, bool forceNew) {
                return m_dateCtrl->allocateDateGroupId(ids, forceNew);
            },
            copyDate, copyGps, copyMetadata);
    });
}

bool AppController::hasGalleryEdits() const { return m_model && m_model->hasAnyGalleryEdits(); }
bool AppController::hasMapEdits() const {
    return m_model && m_model->hasAnyMapEdits() && m_model->pendingGeoCount() > 0;
}
bool AppController::hasWatermarkEdits() const { return m_model && m_model->hasAnyWatermarkEdits(); }
bool AppController::hasOutputEdits() const { return m_model && m_model->plannedChangeCount() > 0; }
std::vector<FileGridModel::ReviewRow> AppController::buildExportReviewRows() const {
    return m_model ? m_model->buildReviewRows() : std::vector<FileGridModel::ReviewRow>{};
}
void AppController::cancelScan() { if (m_model) m_model->cancelScan(); }

// --- Metadata, Privacy & Watermark (delegated to MetadataPrivacyController) -

MetadataChange AppController::metadataChange() const { return m_metaCtrl->metadataChange(); }
bool AppController::metadataMixed() const { return m_metaCtrl->metadataMixed(); }
std::string AppController::copyright() const { return metadataChange().copyright; }
std::string AppController::creator() const { return metadataChange().creator; }
std::string AppController::credit() const { return metadataChange().credit; }
std::string AppController::caption() const { return metadataChange().caption; }
std::string AppController::timeZoneOffset() const { return metadataChange().timeZoneOffset; }
int AppController::exifOrientation() const { return metadataChange().exifOrientation; }
void AppController::setCopyright(const std::string& t) { m_metaCtrl->setCopyright(t); }
void AppController::setCreator(const std::string& t) { m_metaCtrl->setCreator(t); }
void AppController::setCredit(const std::string& t) { m_metaCtrl->setCredit(t); }
void AppController::setCaption(const std::string& t) { m_metaCtrl->setCaption(t); }
std::string AppController::keywords() const { return m_metaCtrl->keywords(); }
void AppController::setKeywords(const std::string& t) { m_metaCtrl->setKeywords(t); }
void AppController::setTimeZoneOffset(const std::string& tz) { m_metaCtrl->setTimeZoneOffset(tz); }
void AppController::setExifOrientation(int o) { m_metaCtrl->setExifOrientation(o); }

PrivacyChange AppController::privacyChange() const { return m_metaCtrl->privacyChange(); }
bool AppController::privacyMixed() const { return m_metaCtrl->privacyMixed(); }
bool AppController::stripAll() const { return privacyChange().stripAll; }
bool AppController::stripCameraIdentity() const { return privacyChange().stripCameraIdentity; }
bool AppController::stripGps() const { return privacyChange().stripGps; }
bool AppController::keepDatesWhenStripping() const { return privacyChange().keepDates; }
void AppController::setStripAll(bool en) { m_metaCtrl->setStripAll(en); }
void AppController::setStripCameraIdentity(bool en) { m_metaCtrl->setStripCameraIdentity(en); }
void AppController::setStripGps(bool en) { m_metaCtrl->setStripGps(en); }
void AppController::setKeepDatesWhenStripping(bool en) { m_metaCtrl->setKeepDatesWhenStripping(en); }
std::string AppController::privacyWarning() const { return m_metaCtrl->privacyWarning(); }

WatermarkRenderer::Options AppController::watermarkOptions() const { return m_metaCtrl->watermarkOptions(); }
bool AppController::watermarkMixed() const { return m_metaCtrl->watermarkMixed(); }
bool AppController::watermarkEnabled() const { return watermarkOptions().enabled; }
std::string AppController::watermarkText() const { return watermarkOptions().text; }
int AppController::watermarkPosition() const { return static_cast<int>(watermarkOptions().position); }
int AppController::watermarkSizePercent() const { return watermarkOptions().sizePercent; }
double AppController::watermarkOpacity() const { return watermarkOptions().opacity; }
bool AppController::watermarkDropShadow() const { return watermarkOptions().dropShadow; }
void AppController::setWatermarkEnabled(bool en) { m_metaCtrl->setWatermarkEnabled(en); }
void AppController::setWatermarkText(const std::string& t) { m_metaCtrl->setWatermarkText(t); }
void AppController::setWatermarkPosition(int pos) { m_metaCtrl->setWatermarkPosition(pos); }
void AppController::setWatermarkSizePercent(int s) { m_metaCtrl->setWatermarkSizePercent(s); }
void AppController::setWatermarkOpacity(double o) { m_metaCtrl->setWatermarkOpacity(o); }
void AppController::setWatermarkDropShadow(bool sh) { m_metaCtrl->setWatermarkDropShadow(sh); }

// --- Filters & Sorting ------------------------------------------------------

void AppController::setFilterKinds(int kinds) {
    const auto value = static_cast<FileFilter::Kinds>(kinds);
    if (m_filter.kinds == value) return;
    m_filter.kinds = value;
    pushFilter();
}

void AppController::setFilterGps(int gpsFilter) {
    const auto value = static_cast<FileFilter::GpsFilter>(std::clamp(gpsFilter, 0, 2));
    if (m_filter.gps == value) return;
    m_filter.gps = value;
    pushFilter();
}

void AppController::setFilterEditStatus(int statusFilter) {
    const auto value = static_cast<FileFilter::EditStatusFilter>(std::clamp(statusFilter, 0, 2));
    if (m_filter.editStatus == value) return;
    m_filter.editStatus = value;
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

void AppController::setFilterDateRange(const ege::Date& from, const ege::Date& to) {
    if (m_filter.from == from && m_filter.to == to) return;
    m_filter.from = from;
    m_filter.to = to;
    pushFilter();
}

FileSortOrder AppController::sortOrder() const { return m_model ? m_model->sortOrder() : FileSortOrder{}; }

void AppController::setSortOrder(FileSortOrder::Field field, bool ascending) {
    if (!m_model) return;
    const FileSortOrder next{field, ascending};
    if (m_model->sortOrder() == next) return;
    m_model->setSortOrder(next);
    onOutputChanged.emit();
    onStateChanged.emit();
}

void AppController::reorderFiles(const std::vector<uint64_t>& movedIds, size_t targetVisibleIndex) {
    if (!m_model || movedIds.empty()) return;
    recordEditCommand(ege::tr("History", "Reorder gallery"), 0, [this, movedIds, targetVisibleIndex]() {
        m_model->reorderCustom(movedIds, targetVisibleIndex);
    });
    onOutputChanged.emit();
    onStateChanged.emit();
}

void AppController::clearFilters() {
    if (m_filter.isNoop()) return;
    m_filter = FileFilter();
    pushFilter();
}

std::vector<std::string> AppController::camerasPresent() const { return m_model->camerasPresent(); }
std::string AppController::filterStatus() const { return ege::SessionController::filterStatus(*m_model, m_filter); }

void AppController::pushFilter() {
    m_model->setStickyIds(m_selectedFileIds);
    m_model->setFilter(m_filter);
    onOutputChanged.emit();
    onStateChanged.emit();
}

// --- Export (delegated to ExportCoordinator) --------------------------------

bool AppController::exporting() const { return m_exportCoord->exporting(); }
bool AppController::canExport() const { return m_exportCoord->canExport(); }
int AppController::exportDone() const { return m_exportCoord->exportDone(); }
int AppController::exportTotal() const { return m_exportCoord->exportTotal(); }
std::string AppController::exportCurrentFile() const { return m_exportCoord->exportCurrentFile(); }
double AppController::exportFileFraction() const { return m_exportCoord->exportFileFraction(); }
std::string AppController::exportFilePhase() const { return m_exportCoord->exportFilePhase(); }
std::string AppController::exportConfirmation() const { return m_exportCoord->exportConfirmation(); }
void AppController::startExport() { m_exportCoord->startExport(); }
void AppController::pollCurrentFile() { m_exportCoord->pollCurrentFile(); }
void AppController::cancelExport() { m_exportCoord->cancelExport(); }

// --- Settings ---------------------------------------------------------------

std::string AppController::theme() const { return AppSettings::instance().theme(); }
void AppController::setTheme(const std::string& theme) {
    if (AppSettings::instance().theme() == theme) return;
    AppSettings::instance().setTheme(theme);
    onThemeChanged.emit();
}

std::string AppController::language() const { return AppSettings::instance().language(); }
void AppController::setLanguage(const std::string& lang) {
    if (AppSettings::instance().language() == lang) return;
    AppSettings::instance().setLanguage(lang);
    ege::I18n::instance().setLanguage(lang);
    onLanguageChanged.emit();
}

bool AppController::quickTimeUtc() const { return AppSettings::instance().quickTimeUtc(); }
void AppController::setQuickTimeUtc(bool enabled) {
    if (AppSettings::instance().quickTimeUtc() == enabled) return;
    AppSettings::instance().setQuickTimeUtc(enabled);
    onSettingsChanged.emit();
}

std::string AppController::exifToolPath() const { return AppSettings::instance().exifToolPath(); }
void AppController::setExifToolPath(const std::string& path) {
    if (AppSettings::instance().exifToolPath() == path) return;
    AppSettings::instance().setExifToolPath(path);
    const auto etInfo = ege::SessionController::probeExifTool(path);
    m_exifToolStatus = etInfo.status;
    m_exifToolTooltip = etInfo.tooltip;
    onSettingsChanged.emit();
}

std::string AppController::appVersion() const { return EGE_APP_VERSION; }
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
