#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <guik/core/signal.hpp>

#include "common/DateTime.h"
#include "core/AppSettings.h"
#include "core/DateChange.h"
#include "core/FileFilter.h"
#include "core/GeoChange.h"
#include "core/MetadataChange.h"
#include "core/PrivacyChange.h"
#include "imaging/WatermarkRenderer.h"
#include "ui/AppLibExport.h"
#include "ui/EditHistoryController.h"
#include "ui/FileGridModel.h"
#include "ui/PresetController.h"
#include "ui/UiDispatcher.h"

namespace ege {
class DateEditController;
class GeoController;
class ExportCoordinator;
class MetadataPrivacyController;
}

// Thin C++20 root controller coordinating selection, undo history, filters/sort,
// batch edits, presets, and sub-coordinators (GeoController, ExportCoordinator).
class APPLIB_EXPORT AppController {
public:
    enum GeoMode { GeoNone = 0, GeoTrackLog = 1, GeoNeighbours = 2, GeoManual = 3 };

    explicit AppController(ege::IUiDispatcher* dispatcher);
    ~AppController();

    AppController(const AppController&) = delete;
    AppController& operator=(const AppController&) = delete;

    [[nodiscard]] FileGridModel* fileModel() const { return m_model.get(); }

    // --- File & Status Summary -----------------------------------------------
    [[nodiscard]] bool hasFiles() const;
    [[nodiscard]] bool loading() const;
    [[nodiscard]] std::string summaryText() const;
    [[nodiscard]] std::string statusText() const;
    [[nodiscard]] std::string exifToolStatus() const { return m_exifToolStatus; }
    [[nodiscard]] std::string exifToolTooltip() const { return m_exifToolTooltip; }
    [[nodiscard]] bool canExport() const;

    // --- Undo / Redo & History (delegated to EditHistoryController) ----------
    bool undo();
    bool redo();
    bool jumpToHistory(size_t targetCursor);
    void clearHistory();
    [[nodiscard]] bool canUndo() const noexcept { return m_history.canUndo(); }
    [[nodiscard]] bool canRedo() const noexcept { return m_history.canRedo(); }
    [[nodiscard]] std::string undoDescription() const { return m_history.undoDescription(); }
    [[nodiscard]] std::string redoDescription() const { return m_history.redoDescription(); }
    [[nodiscard]] std::vector<std::string> historyDescriptions() const { return m_history.descriptions(); }
    [[nodiscard]] size_t historyCursor() const noexcept { return m_history.cursor(); }

    // --- Date Change ---------------------------------------------------------
    [[nodiscard]] DateChange dateChange() const;
    [[nodiscard]] bool dateMixed() const;
    void setDateChange(const DateChange& change);
    void setDateChangeForTargets(const DateChange& change, const std::vector<uint64_t>& targetIds);
    void setDateMode(DateChange::Mode mode);
    void setDateShift(int days, int hours, int minutes, int seconds);
    void setDateAbsolute(ege::Date date, ege::Time time, bool applyDate, bool applyTime);
    void setDateAbsoluteDate(ege::Date date);
    void setDateAbsoluteTime(ege::Time time);
    void setDateAbsoluteFlags(bool applyDate, bool applyTime);
    void setDateFilenameFallbackTime(bool enabled, ege::Time time);
    void setDateIncrementSeconds(int seconds);
    void setDateFileTimestamps(bool setModified, bool setCreated);
    [[nodiscard]] bool hasFilenameDateInTargets() const;
    bool applyFilenameDateToAbsolute();
    [[nodiscard]] std::vector<std::string> knownFilenamePatterns() const;

    // --- Output Options ------------------------------------------------------
    [[nodiscard]] std::string destinationFolder() const;
    void setDestinationFolder(const std::string& folder);
    [[nodiscard]] bool removeOriginal() const;
    void setRemoveOriginal(bool remove);
    [[nodiscard]] bool createBackup() const;
    void setCreateBackup(bool enabled);
    [[nodiscard]] bool preserveFileModified() const;
    void setPreserveFileModified(bool enabled);
    [[nodiscard]] bool writeToSidecar() const;
    void setWriteToSidecar(bool enabled);

    // --- Rename & Presets (delegated to PresetController) --------------------
    [[nodiscard]] std::string renameMask() const;
    [[nodiscard]] bool renameMixed() const;
    void setRenameMask(const std::string& mask);
    [[nodiscard]] std::string renameMaskError() const;
    [[nodiscard]] std::string defaultRenameMask() const;
    [[nodiscard]] std::vector<std::string> renameTokens() const;
    [[nodiscard]] std::vector<RenamePreset> factoryRenamePresets() const;
    [[nodiscard]] std::vector<RenamePreset> userRenamePresets() const;
    void addUserRenamePreset(const std::string& name, const std::string& mask);
    void updateUserRenamePreset(int index, const std::string& name, const std::string& mask);
    void deleteUserRenamePreset(int index);

    // --- Workflow Presets ----------------------------------------------------
    [[nodiscard]] std::vector<WorkflowPreset> userWorkflowPresets() const;
    void saveCurrentAsWorkflowPreset(const std::string& name,
                                     bool includeRename,
                                     bool includeMetadata,
                                     bool includePrivacy,
                                     bool includeWatermark);
    void deleteWorkflowPreset(int index);
    bool applyWorkflowPreset(int index);

    // --- Location & Map (delegated to GeoController) -------------------------
    [[nodiscard]] GeoChange geoChange() const;
    [[nodiscard]] bool geoMixed() const;
    [[nodiscard]] int geoMode() const;
    void setGeoMode(int mode);
    [[nodiscard]] std::string trackFile() const;
    void setTrackFile(const std::string& file);
    [[nodiscard]] int geoMaxInterpolationSecs() const;
    void setGeoMaxInterpolationSecs(int seconds);
    [[nodiscard]] int geoMaxExtrapolationSecs() const;
    void setGeoMaxExtrapolationSecs(int seconds);
    [[nodiscard]] bool geoUnlimitedTime() const;
    void setGeoUnlimitedTime(bool unlimited);
    [[nodiscard]] std::string geoStatus() const;
    [[nodiscard]] bool showPlaceNames() const;
    void setShowPlaceNames(bool enabled);

    [[nodiscard]] double pinLatitude() const;
    [[nodiscard]] double pinLongitude() const;
    [[nodiscard]] bool hasPin() const;
    [[nodiscard]] std::string pinPlaceName() const;
    [[nodiscard]] std::vector<MapMarkerCluster> mapMarkers() const;
    [[nodiscard]] const std::vector<GeoPoint>& mapRoutePoints() const noexcept;
    [[nodiscard]] bool mapRouteDashed() const noexcept;
    [[nodiscard]] std::optional<std::pair<double, double>> mapStartCenter() const;

    void setPin(double latitude, double longitude, bool coalesceDrag = false);
    void clearPin();
    void stripGpsFromMap();
    void selectFilesAtMarker(double latitude, double longitude);

    // --- Metadata & Technical Tags -------------------------------------------
    [[nodiscard]] std::string copyright() const;
    void setCopyright(const std::string& text);
    [[nodiscard]] std::string creator() const;
    void setCreator(const std::string& text);
    [[nodiscard]] std::string credit() const;
    void setCredit(const std::string& text);
    [[nodiscard]] std::string caption() const;
    void setCaption(const std::string& text);
    [[nodiscard]] std::string keywords() const;
    void setKeywords(const std::string& text);
    [[nodiscard]] std::string timeZoneOffset() const;
    void setTimeZoneOffset(const std::string& tz);
    [[nodiscard]] int exifOrientation() const;
    void setExifOrientation(int orientation);
    [[nodiscard]] bool metadataMixed() const;

    // --- Copy Attributes From Selected/Source File ---------------------------
    void copyAttributesFromFile(uint64_t sourceId, bool copyDate, bool copyGps, bool copyMetadata);

    // --- Privacy -------------------------------------------------------------
    [[nodiscard]] PrivacyChange privacyChange() const;
    [[nodiscard]] bool privacyMixed() const;
    [[nodiscard]] bool stripAll() const;
    void setStripAll(bool enabled);
    [[nodiscard]] bool stripCameraIdentity() const;
    void setStripCameraIdentity(bool enabled);
    [[nodiscard]] bool stripGps() const;
    void setStripGps(bool enabled);
    [[nodiscard]] bool keepDatesWhenStripping() const;
    void setKeepDatesWhenStripping(bool enabled);
    [[nodiscard]] std::string privacyWarning() const;

    // --- Filters & Sorting ---------------------------------------------------
    [[nodiscard]] int filterKinds() const { return static_cast<int>(m_filter.kinds); }
    void setFilterKinds(int kinds);
    [[nodiscard]] int filterGps() const { return static_cast<int>(m_filter.gps); }
    void setFilterGps(int gpsFilter);
    [[nodiscard]] int filterEditStatus() const { return static_cast<int>(m_filter.editStatus); }
    void setFilterEditStatus(int statusFilter);
    [[nodiscard]] std::string filterCamera() const { return m_filter.camera; }
    void setFilterCamera(const std::string& camera);
    [[nodiscard]] std::string filterName() const { return m_filter.nameContains; }
    void setFilterName(const std::string& text);
    [[nodiscard]] ege::Date filterFrom() const { return m_filter.from; }
    void setFilterFrom(const ege::Date& date);
    [[nodiscard]] ege::Date filterTo() const { return m_filter.to; }
    void setFilterTo(const ege::Date& date);
    void setFilterDateRange(const ege::Date& from, const ege::Date& to);
    [[nodiscard]] FileSortOrder sortOrder() const;
    void setSortOrder(FileSortOrder::Field field, bool ascending);
    void reorderFiles(const std::vector<uint64_t>& movedIds, size_t targetVisibleIndex);
    [[nodiscard]] std::vector<std::string> camerasPresent() const;
    [[nodiscard]] std::string filterStatus() const;
    [[nodiscard]] const FileFilter& filter() const { return m_filter; }
    void clearFilters();

    // --- Watermark -----------------------------------------------------------
    [[nodiscard]] WatermarkRenderer::Options watermarkOptions() const;
    [[nodiscard]] bool watermarkMixed() const;
    [[nodiscard]] bool watermarkEnabled() const;
    void setWatermarkEnabled(bool enabled);
    [[nodiscard]] std::string watermarkText() const;
    void setWatermarkText(const std::string& text);
    [[nodiscard]] int watermarkPosition() const;
    void setWatermarkPosition(int pos);
    [[nodiscard]] int watermarkSizePercent() const;
    void setWatermarkSizePercent(int size);
    [[nodiscard]] double watermarkOpacity() const;
    void setWatermarkOpacity(double opacity);
    [[nodiscard]] bool watermarkDropShadow() const;
    void setWatermarkDropShadow(bool shadow);

    // --- Export & Session (delegated to ExportCoordinator) -------------------
    [[nodiscard]] bool exporting() const;
    [[nodiscard]] int exportDone() const;
    [[nodiscard]] int exportTotal() const;
    [[nodiscard]] std::string exportCurrentFile() const;
    [[nodiscard]] double exportFileFraction() const;
    [[nodiscard]] std::string exportFilePhase() const;

    void openPaths(const std::vector<std::string>& paths);
    void appendPaths(const std::vector<std::string>& paths);
    void clearSession();
    void resetAllEdits();
    void cancelScan();

    [[nodiscard]] uint64_t selectedFileId() const noexcept { return m_selectedFileId; }
    [[nodiscard]] const std::vector<uint64_t>& selectedFileIds() const noexcept { return m_selectedFileIds; }
    [[nodiscard]] size_t selectedFileCount() const noexcept {
        return !m_selectedFileIds.empty() ? m_selectedFileIds.size() : (m_selectedFileId != 0 ? 1u : 0u);
    }
    void setSelectedFileId(uint64_t id);
    void setSelectedFileIds(std::vector<uint64_t> ids, uint64_t primaryId = 0);
    void selectAllVisibleFiles();
    void clearFileSelection();
    [[nodiscard]] const MediaFile* selectedFile() const;
    [[nodiscard]] std::string selectedFilePlaceName() const;
    void loadMetadataFromSelected();
    [[nodiscard]] MetadataChange metadataChange() const;
    [[nodiscard]] const FileGridModel::FileEditState* editStateForId(uint64_t id) const noexcept;
    [[nodiscard]] bool hasGalleryEdits() const;
    [[nodiscard]] bool hasMapEdits() const;
    [[nodiscard]] bool hasWatermarkEdits() const;
    [[nodiscard]] bool hasOutputEdits() const;
    [[nodiscard]] std::vector<FileGridModel::ReviewRow> buildExportReviewRows() const;

    [[nodiscard]] std::string exportConfirmation() const;
    void startExport();
    void cancelExport();
    void pollCurrentFile();

    // --- Settings ------------------------------------------------------------
    [[nodiscard]] std::string theme() const;
    void setTheme(const std::string& theme);
    [[nodiscard]] std::string language() const;
    void setLanguage(const std::string& lang);
    [[nodiscard]] bool quickTimeUtc() const;
    void setQuickTimeUtc(bool enabled);
    [[nodiscard]] std::string exifToolPath() const;
    void setExifToolPath(const std::string& path);
    [[nodiscard]] std::string appVersion() const;
    [[nodiscard]] std::string buildNumber() const;
    [[nodiscard]] std::string mapCacheDirectory() const;

    // --- Signals -------------------------------------------------------------
    guik::Signal<> onStateChanged;
    guik::Signal<> onOutputChanged;
    guik::Signal<> onUndoChanged;
    guik::Signal<> onExportChanged;
    guik::Signal<const std::string&, bool> onExportFinished;
    guik::Signal<const std::string&, const std::string&> onProblem;
    guik::Signal<> onThemeChanged;
    guik::Signal<> onLanguageChanged;
    guik::Signal<> onSettingsChanged;
    guik::Signal<> onUserRenamePresetsChanged;
    guik::Signal<> onUserWorkflowPresetsChanged;
    guik::Signal<uint64_t> onSelectionChanged;
    guik::Signal<const std::vector<uint64_t>&> onMultiSelectionChanged;

private:
    void recordEditCommand(std::string desc, uint64_t mergeId, std::function<void()> apply);
    void pushFilter();
    [[nodiscard]] const std::vector<uint64_t>& activeTargetIds() const noexcept { return m_selectedFileIds; }

    std::unique_ptr<FileGridModel> m_model;
    std::unique_ptr<ege::DateEditController> m_dateCtrl;
    std::unique_ptr<ege::MetadataPrivacyController> m_metaCtrl;
    std::unique_ptr<ege::GeoController> m_geo;
    std::unique_ptr<ege::ExportCoordinator> m_exportCoord;
    ege::EditHistoryController m_history;
    ege::PresetController m_presets;

    FileFilter m_filter;
    uint64_t m_selectedFileId = 0;
    std::vector<uint64_t> m_selectedFileIds;
    std::string m_exifToolStatus;
    std::string m_exifToolTooltip;
};
