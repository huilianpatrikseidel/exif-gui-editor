#pragma once

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include <guik/core/signal.hpp>

#include "core/BatchRunner.h"
#include "core/DateChange.h"
#include "core/DatePlanner.h"
#include "core/FileFilter.h"
#include "core/GeoChange.h"
#include "core/MediaFile.h"
#include "core/MetadataChange.h"
#include "core/MetadataReader.h"
#include "core/PrivacyChange.h"
#include "core/RenameMask.h"
#include "core/TagRecipe.h"
#include "geo/GeoResolver.h"
#include "imaging/WatermarkRenderer.h"
#include "ui/AppLibExport.h"
#include "ui/UiDispatcher.h"

struct APPLIB_EXPORT MapMarkerCluster {
    double latitude = 0.0;
    double longitude = 0.0;
    int files = 0;
    bool pending = false;
    std::string place;
};

class APPLIB_EXPORT FileGridModel {
public:
    enum BadgeKind { NoBadge = 0, VideoBadge, ReadOnlyBadge, ErrorBadge, BlockedBadge };

    struct TileViewData {
        uint64_t id = 0;  // 1-based stable row id within current load
        std::string path;
        std::string fileName;
        std::string extUpper;
        MediaFile::Kind kind = MediaFile::Kind::Unknown;
        int64_t sizeBytes = 0;
        ege::DateTime captureTime;
        std::string secondaryText;
        std::string badge;
        BadgeKind badgeKind = NoBadge;
        std::string errorText;
        std::string newFileName;
        std::string geoText;
        std::string place;
        std::string tooltip;
        bool hasPosition = false;
        bool pendingGeo = false;
        bool metadataLoaded = false;
        bool willChange = false;
        bool secondaryChanged = false;
        bool filteredOut = false;
        bool hasSidecar = false;
        std::string sidecarPath;
    };

    struct ReviewRow {
        uint64_t id = 0;
        std::string fileName;
        std::string targetFileName;
        std::string dateSummary;
        std::string geoSummary;
        std::string extraSummary;
        std::string statusText;
        bool willChange = false;
        bool blocked = false;
    };

    explicit FileGridModel(ege::IUiDispatcher* dispatcher);
    ~FileGridModel();

    FileGridModel(const FileGridModel&) = delete;
    FileGridModel& operator=(const FileGridModel&) = delete;

    // --- Rows & Filtered View (Invariant #9: uses exact same m_filter.accepts() as buildBatch) ---
    [[nodiscard]] size_t rowCount() const noexcept { return m_files.size(); }
    [[nodiscard]] size_t visibleRowCount() const noexcept { return m_visibleRows.size(); }
    [[nodiscard]] size_t sourceRowForVisible(size_t visibleIdx) const noexcept {
        return (visibleIdx < m_visibleRows.size()) ? m_visibleRows[visibleIdx] : 0;
    }
    [[nodiscard]] TileViewData tileAtRow(size_t row) const;
    [[nodiscard]] TileViewData tileAtVisibleRow(size_t visibleIdx) const;
    [[nodiscard]] const MediaFile* fileById(uint64_t id) const noexcept;
    [[nodiscard]] std::optional<GeoPoint> effectivePositionForId(uint64_t id) const;
    [[nodiscard]] std::vector<ReviewRow> buildReviewRows() const;
    [[nodiscard]] const std::vector<MediaFile>& files() const noexcept { return m_files; }

    void load(const std::vector<std::string>& paths, bool recursive);
    void append(const std::vector<std::string>& paths, bool recursive);
    void clear();
    void cancelScan();

    void setDateChange(const DateChange& change);
    [[nodiscard]] DateChange dateChange() const { return m_dateChange; }

    void setRenameMask(const std::string& mask);
    [[nodiscard]] std::string renameMaskError() const;

    void setMetadataChange(const MetadataChange& change);
    [[nodiscard]] MetadataChange metadataChange() const { return m_metadata; }

    void setPrivacyChange(const PrivacyChange& change);
    [[nodiscard]] PrivacyChange privacyChange() const { return m_privacy; }

    void setWatermarkOptions(const WatermarkRenderer::Options& options);
    [[nodiscard]] WatermarkRenderer::Options watermarkOptions() const { return m_watermark; }

    void setFilter(const FileFilter& filter);
    [[nodiscard]] FileFilter filter() const { return m_filter; }
    [[nodiscard]] int filteredOutCount() const;

    [[nodiscard]] std::vector<std::string> camerasPresent() const;

    void setGeoChange(const GeoChange& change);
    void refreshPlaces();

    [[nodiscard]] std::vector<MapMarkerCluster> positionMarkers(int limit = 500) const;
    [[nodiscard]] std::string placeNameFor(const GeoPoint& point) const;
    [[nodiscard]] std::string trackError() const { return m_trackError; }
    [[nodiscard]] int pendingGeoCount() const;

    [[nodiscard]] bool isLoading() const { return m_loading; }
    [[nodiscard]] int fileCount() const { return static_cast<int>(m_files.size()); }
    [[nodiscard]] int writableCount() const;
    [[nodiscard]] int unsupportedCount() const;
    [[nodiscard]] int plannedChangeCount() const;
    [[nodiscard]] int plannedChangeAlreadyWrittenCount() const;
    [[nodiscard]] int64_t totalBytes() const;
    [[nodiscard]] int64_t plannedBytes() const;

    [[nodiscard]] std::vector<BatchRunner::Item> buildBatch(const TagRecipe::Options& options) const;
    [[nodiscard]] std::vector<MediaFile> filesToWrite() const;

    void applyOutcome(const BatchRunner::Outcome& outcome);
    void refreshWritten();

    // Signals (always emitted on the UI dispatcher thread)
    guik::Signal<> onModelChanged;
    guik::Signal<bool> onLoadingChanged;
    guik::Signal<> onSummaryChanged;
    guik::Signal<const std::string&> onSessionProblem;

private:
    void workerLoop();
    void enqueueWorker(std::function<void()> task);
    void postToUi(std::function<void()> fn);

    void applyScanResults(uint64_t generation, std::vector<MediaFile> files);
    void applyAppendResults(uint64_t generation, std::vector<MediaFile> files);
    void applyMetadata(uint64_t generation, const std::unordered_map<std::string, MediaMetadata>& metadata);
    void applyPlaces(uint64_t generation, const std::unordered_map<std::string, GeoPlace>& places);
    void applyPreflight(uint64_t generation, const std::unordered_map<std::string, std::string>& problems);

    void requestPlaces();
    void requestNextMetadataBatch();
    void rebuildVisibleRows();
    void recomputePlans();
    void recomputeAnchors();
    void recomputeGeo();

    [[nodiscard]] bool rowWillChange(size_t row) const;
    [[nodiscard]] GeoPoint placeAnchorFor(size_t row) const;
    void setLoading(bool loading);

    ege::IUiDispatcher* m_dispatcher = nullptr;

    std::vector<MediaFile> m_files;
    std::vector<DatePlanner::Plan> m_plans;
    std::unordered_map<std::string, size_t> m_rowByPath;
    std::vector<size_t> m_visibleRows;

    DateChange m_dateChange;
    std::string m_renameMaskText;
    RenameMask m_renameMask{std::string{}};
    std::vector<std::string> m_newNames;

    MetadataChange m_metadata;
    PrivacyChange m_privacy;
    WatermarkRenderer::Options m_watermark;
    FileFilter m_filter;

    GeoChange m_geoChange;
    std::vector<GeoPoint> m_anchors;
    std::vector<GeoResolver::Result> m_geoResults;
    std::unordered_map<std::string, GeoPlace> m_places;
    std::string m_trackError;

    // Background MetadataReader worker thread
    std::unique_ptr<MetadataReader> m_reader;
    std::thread m_workerThread;
    std::mutex m_workerMutex;
    std::condition_variable m_workerCv;
    std::deque<std::function<void()>> m_workerTasks;
    bool m_workerStopping = false;
    bool m_readerReady = false;

    // Background scan thread (joined cleanly on next load or destructor)
    std::thread m_scanThread;
    std::atomic_bool m_scanCancelled{false};
    uint64_t m_generation = 0;

    size_t m_nextMetadataRow = 0;
    bool m_metadataBusy = false;
    std::vector<std::string> m_pendingRefresh;
    std::unordered_set<std::string> m_writtenThisSession;
    bool m_loading = false;
};
