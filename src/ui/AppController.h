#pragma once

#include <chrono>
#include <cstdint>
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
#include "ui/FileGridModel.h"
#include "ui/UiDispatcher.h"

class ExportController;

// Pure C++20 root controller (zero Qt / QObject / moc).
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

    // --- Date Change ---------------------------------------------------------
    [[nodiscard]] const DateChange& dateChange() const { return m_dateChange; }
    void setDateChange(const DateChange& change);
    void setDateMode(DateChange::Mode mode);
    void setDateShift(int days, int hours, int minutes, int seconds);
    void setDateAbsolute(ege::Date date, ege::Time time, bool applyDate, bool applyTime);
    void setDateIncrementSeconds(int seconds);
    void setDateFileTimestamps(bool setModified, bool setCreated);
    [[nodiscard]] std::vector<std::string> knownFilenamePatterns() const;

    // --- Output Options ------------------------------------------------------
    [[nodiscard]] std::string destinationFolder() const { return m_destinationFolder; }
    void setDestinationFolder(const std::string& folder);
    [[nodiscard]] bool removeOriginal() const { return m_removeOriginal && !m_destinationFolder.empty(); }
    void setRemoveOriginal(bool remove);
    [[nodiscard]] bool createBackup() const { return m_createBackup; }
    void setCreateBackup(bool enabled);
    [[nodiscard]] bool preserveFileModified() const { return m_preserveFileModified; }
    void setPreserveFileModified(bool enabled);
    [[nodiscard]] bool writeToSidecar() const { return m_writeToSidecar; }
    void setWriteToSidecar(bool enabled);

    // --- Rename & Presets ----------------------------------------------------
    [[nodiscard]] std::string renameMask() const { return m_renameMask; }
    void setRenameMask(const std::string& mask);
    [[nodiscard]] std::string renameMaskError() const;
    [[nodiscard]] std::string defaultRenameMask() const;
    [[nodiscard]] std::vector<std::string> renameTokens() const;
    [[nodiscard]] std::vector<RenamePreset> factoryRenamePresets() const;
    [[nodiscard]] std::vector<RenamePreset> userRenamePresets() const;
    void addUserRenamePreset(const std::string& name, const std::string& mask);
    void updateUserRenamePreset(int index, const std::string& name, const std::string& mask);
    void deleteUserRenamePreset(int index);

    // --- Location & Map ------------------------------------------------------
    [[nodiscard]] int geoMode() const { return m_geoMode; }
    void setGeoMode(int mode);
    [[nodiscard]] std::string trackFile() const { return m_geo.trackFile; }
    void setTrackFile(const std::string& file);
    [[nodiscard]] int geoMaxInterpolationSecs() const { return m_geo.maxInterpolationSecs; }
    void setGeoMaxInterpolationSecs(int seconds);
    [[nodiscard]] int geoMaxExtrapolationSecs() const { return m_geo.maxExtrapolationSecs; }
    void setGeoMaxExtrapolationSecs(int seconds);
    [[nodiscard]] std::string geoStatus() const;
    [[nodiscard]] bool showPlaceNames() const;
    void setShowPlaceNames(bool enabled);

    [[nodiscard]] double pinLatitude() const { return m_geo.manualPosition.latitude; }
    [[nodiscard]] double pinLongitude() const { return m_geo.manualPosition.longitude; }
    [[nodiscard]] bool hasPin() const { return m_geo.manualPosition.isValid(); }
    [[nodiscard]] int pinTarget() const { return static_cast<int>(m_geo.pinTarget); }
    void setPinTarget(int target);
    [[nodiscard]] std::string pinPlaceName() const;
    [[nodiscard]] std::vector<MapMarkerCluster> mapMarkers() const;
    [[nodiscard]] std::optional<std::pair<double, double>> mapStartCenter() const;

    void setPin(double latitude, double longitude);
    void clearPin();

    [[nodiscard]] bool mapVisible() const { return m_mapVisible; }
    void setMapVisible(bool visible);

    // --- Metadata ------------------------------------------------------------
    [[nodiscard]] std::string copyright() const { return m_metadata.copyright; }
    void setCopyright(const std::string& text);
    [[nodiscard]] std::string creator() const { return m_metadata.creator; }
    void setCreator(const std::string& text);
    [[nodiscard]] std::string credit() const { return m_metadata.credit; }
    void setCredit(const std::string& text);
    [[nodiscard]] std::string caption() const { return m_metadata.caption; }
    void setCaption(const std::string& text);
    [[nodiscard]] std::string keywords() const;
    void setKeywords(const std::string& text);

    // --- Privacy -------------------------------------------------------------
    [[nodiscard]] bool stripAll() const { return m_privacy.stripAll; }
    void setStripAll(bool enabled);
    [[nodiscard]] bool stripCameraIdentity() const { return m_privacy.stripCameraIdentity; }
    void setStripCameraIdentity(bool enabled);
    [[nodiscard]] bool stripGps() const { return m_privacy.stripGps; }
    void setStripGps(bool enabled);
    [[nodiscard]] bool keepDatesWhenStripping() const { return m_privacy.keepDates; }
    void setKeepDatesWhenStripping(bool enabled);
    [[nodiscard]] std::string privacyWarning() const;

    // --- Filters -------------------------------------------------------------
    [[nodiscard]] int filterKinds() const { return static_cast<int>(m_filter.kinds); }
    void setFilterKinds(int kinds);
    [[nodiscard]] std::string filterCamera() const { return m_filter.camera; }
    void setFilterCamera(const std::string& camera);
    [[nodiscard]] std::string filterName() const { return m_filter.nameContains; }
    void setFilterName(const std::string& text);
    [[nodiscard]] ege::Date filterFrom() const { return m_filter.from; }
    void setFilterFrom(const ege::Date& date);
    [[nodiscard]] ege::Date filterTo() const { return m_filter.to; }
    void setFilterTo(const ege::Date& date);
    [[nodiscard]] std::vector<std::string> camerasPresent() const;
    [[nodiscard]] std::string filterStatus() const;
    [[nodiscard]] const FileFilter& filter() const { return m_filter; }
    void clearFilters();

    // --- Watermark -----------------------------------------------------------
    [[nodiscard]] bool watermarkEnabled() const { return m_watermark.enabled; }
    void setWatermarkEnabled(bool enabled);
    [[nodiscard]] std::string watermarkText() const { return m_watermark.text; }
    void setWatermarkText(const std::string& text);
    [[nodiscard]] int watermarkPosition() const { return static_cast<int>(m_watermark.position); }
    void setWatermarkPosition(int pos);
    [[nodiscard]] int watermarkSizePercent() const { return m_watermark.sizePercent; }
    void setWatermarkSizePercent(int size);
    [[nodiscard]] double watermarkOpacity() const { return m_watermark.opacity; }
    void setWatermarkOpacity(double opacity);
    [[nodiscard]] bool watermarkDropShadow() const { return m_watermark.dropShadow; }
    void setWatermarkDropShadow(bool shadow);

    // --- Export & Progress ---------------------------------------------------
    [[nodiscard]] bool exporting() const;
    [[nodiscard]] int exportDone() const { return m_exportDone; }
    [[nodiscard]] int exportTotal() const { return m_exportTotal; }
    [[nodiscard]] std::string exportCurrentFile() const { return m_exportCurrentFile; }
    [[nodiscard]] double exportFileFraction() const { return m_exportFileFraction; }

    void openPaths(const std::vector<std::string>& paths);
    void appendPaths(const std::vector<std::string>& paths);
    void clearSession();
    void resetAllEdits();
    void cancelScan();

    [[nodiscard]] uint64_t selectedFileId() const noexcept { return m_selectedFileId; }
    void setSelectedFileId(uint64_t id);
    [[nodiscard]] const MediaFile* selectedFile() const;
    [[nodiscard]] std::string selectedFilePlaceName() const;
    void loadMetadataFromSelected();
    [[nodiscard]] const WatermarkRenderer::Options& watermarkOptions() const noexcept { return m_watermark; }
    [[nodiscard]] const MetadataChange& metadataChange() const noexcept { return m_metadata; }
    [[nodiscard]] bool hasGalleryEdits() const;
    [[nodiscard]] bool hasMapEdits() const;
    [[nodiscard]] bool hasWatermarkEdits() const;
    [[nodiscard]] bool hasOutputEdits() const;
    [[nodiscard]] std::vector<FileGridModel::ReviewRow> buildExportReviewRows() const;

    [[nodiscard]] std::string exportConfirmation() const;
    void startExport();
    void cancelExport();

    /// Called by UI realtime watch while exporting() is true to monitor large _exiftool_tmp files.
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
    guik::Signal<> onExportChanged;
    guik::Signal<const std::string&, bool> onExportFinished;
    guik::Signal<const std::string&, const std::string&> onProblem;
    guik::Signal<> onThemeChanged;
    guik::Signal<> onLanguageChanged;
    guik::Signal<> onSettingsChanged;
    guik::Signal<> onUserRenamePresetsChanged;
    guik::Signal<uint64_t> onSelectionChanged;

private:
    void onExportComplete(int succeeded, int failed, bool cancelled);
    void pushGeoChange();
    void pushMetadataChange();
    void pushPrivacyChange();
    void pushWatermark();
    void pushFilter();

    std::unique_ptr<FileGridModel> m_model;
    std::unique_ptr<ExportController> m_export;

    DateChange m_dateChange;
    int m_exportDone = 0;
    int m_exportTotal = 0;
    std::string m_exportCurrentFile;
    std::string m_exportCurrentPath;
    int64_t m_exportCurrentSize = 0;
    double m_exportFileFraction = -1.0;
    std::chrono::steady_clock::time_point m_lastPollTime{};

    std::string m_destinationFolder;
    std::string m_renameMask;
    GeoChange m_geo;
    int m_geoMode = GeoNone;
    bool m_mapVisible = false;
    MetadataChange m_metadata;
    PrivacyChange m_privacy;
    WatermarkRenderer::Options m_watermark;
    FileFilter m_filter;

    bool m_removeOriginal = false;
    bool m_createBackup = false;
    bool m_preserveFileModified = false;
    bool m_writeToSidecar = false;
    uint64_t m_selectedFileId = 0;
    std::string m_exifToolStatus;
    std::string m_exifToolTooltip;
};
