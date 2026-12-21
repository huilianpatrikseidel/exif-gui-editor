#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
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
#include "ui/FileEditState.h"
#include "ui/FileEditStore.h"
#include "ui/FileViewFilterSort.h"
#include "ui/UiDispatcher.h"

namespace ege {
class MetadataBatchLoader;
}

struct MapMarkerCluster {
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

    using FileEditState = ege::FileEditState;

    explicit FileGridModel(ege::IUiDispatcher* dispatcher);
    ~FileGridModel();

    FileGridModel(const FileGridModel&) = delete;
    FileGridModel& operator=(const FileGridModel&) = delete;

    // --- Rows & Filtered View (Invariant #9: uses exact same filter().accepts() as buildBatch) ---
    [[nodiscard]] size_t rowCount() const noexcept { return m_files.size(); }
    [[nodiscard]] size_t visibleRowCount() const noexcept { return m_viewFilter.visibleRowCount(); }
    [[nodiscard]] size_t sourceRowForVisible(size_t visibleIdx) const noexcept {
        return m_viewFilter.sourceRowForVisible(visibleIdx);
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

    [[nodiscard]] const FileEditState* editStateForId(uint64_t id) const noexcept;
    [[nodiscard]] const FileEditState* editStateAtRow(size_t row) const noexcept;
    [[nodiscard]] const std::vector<FileEditState>& editStates() const noexcept {
        return m_editStore.states();
    }
    [[nodiscard]] bool hasAnyGalleryEdits() const;
    [[nodiscard]] bool hasAnyMapEdits() const;
    [[nodiscard]] bool hasAnyWatermarkEdits() const;
    [[nodiscard]] bool hasAnyRelativePlannedDateChange() const;

    void setDateChangeForTargets(const DateChange& change, uint64_t groupId,
                                 const std::vector<uint64_t>& targetIds = {});
    size_t mutateDateChangesForTargets(
        uint64_t groupId,
        const std::vector<uint64_t>& targetIds,
        const std::function<bool(size_t row, const MediaFile& file, DateChange& dc)>& mutator);
    void setRenameMaskForTargets(const std::string& mask,
                                 const std::vector<uint64_t>& targetIds = {});
    void setMetadataChangeForTargets(const MetadataChange& change,
                                     const std::vector<uint64_t>& targetIds = {});
    void setPrivacyChangeForTargets(const PrivacyChange& change,
                                    const std::vector<uint64_t>& targetIds = {});
    void setWatermarkOptionsForTargets(const WatermarkRenderer::Options& options,
                                       const std::vector<uint64_t>& targetIds = {});
    void setGeoChangeForTargets(const GeoChange& change,
                                const std::vector<uint64_t>& targetIds = {});
    void applyGeoModeForTargets(const GeoChange& templateGeo,
                                const std::vector<uint64_t>& targetIds = {});
    void setGeoTimeBoundsForTargets(int maxInterpSecs,
                                    int maxExtrapSecs,
                                    bool unlimitedTimeWindow,
                                    const std::vector<uint64_t>& targetIds = {});
    void clearPinForTargets(const std::vector<uint64_t>& targetIds = {});
    void resetAllEdits();

    void setDateChange(const DateChange& change);
    [[nodiscard]] DateChange dateChange() const;

    void setRenameMask(const std::string& mask);
    [[nodiscard]] std::string renameMaskError() const;

    void setMetadataChange(const MetadataChange& change);
    [[nodiscard]] MetadataChange metadataChange() const;

    void setPrivacyChange(const PrivacyChange& change);
    [[nodiscard]] PrivacyChange privacyChange() const;

    void setWatermarkOptions(const WatermarkRenderer::Options& options);
    [[nodiscard]] WatermarkRenderer::Options watermarkOptions() const;

    void setFilter(const FileFilter& filter);
    [[nodiscard]] FileFilter filter() const { return m_viewFilter.filter(); }
    [[nodiscard]] int filteredOutCount() const;
    void setStickyIds(const std::vector<uint64_t>& ids);

    void setSortOrder(const FileSortOrder& order);
    [[nodiscard]] FileSortOrder sortOrder() const noexcept { return m_viewFilter.sortOrder(); }
    [[nodiscard]] const std::vector<size_t>& customOrder() const noexcept { return m_viewFilter.customOrder(); }
    [[nodiscard]] std::vector<size_t> displayOrderRows() const;
    bool reorderCustom(const std::vector<uint64_t>& movedIds, size_t targetVisibleIndex);
    void restoreCustomOrder(const FileSortOrder& sortOrder, const std::vector<size_t>& customOrder);

    [[nodiscard]] std::vector<std::string> camerasPresent() const;

    void setGeoChange(const GeoChange& change);
    void refreshPlaces();
    void restoreEditStates(std::vector<FileEditState> states);
    void applyEditPatch(const std::vector<std::pair<size_t, FileEditState>>& patch);

    [[nodiscard]] std::vector<MapMarkerCluster> positionMarkers(int limit = 500) const;
    [[nodiscard]] const std::vector<GeoPoint>& routePoints() const noexcept { return m_routePoints; }
    [[nodiscard]] bool routeDashed() const noexcept { return m_routeDashed; }
    [[nodiscard]] std::vector<uint64_t> visibleIdsAtPosition(double lat, double lon) const;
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
    struct ProjectionScope;

    void applyScanResults(uint64_t generation, std::vector<MediaFile> files);
    void applyAppendResults(uint64_t generation, std::vector<MediaFile> files);
    void applyMetadata(uint64_t generation, const std::unordered_map<std::string, MediaMetadata>& metadata);
    void applyPlaces(uint64_t generation, const std::unordered_map<std::string, GeoPlace>& places);
    void applyPreflight(uint64_t generation, const std::unordered_map<std::string, std::string>& problems);

    void requestPlaces();
    void requestNextMetadataBatch();
    void recomputePlans();
    void recomputeGeo();
    void recomputeGeoForOrder(const std::vector<size_t>& orderedRows);

    [[nodiscard]] bool rowWillChange(size_t row) const;
    void setLoading(bool loading);

    std::unique_ptr<ege::MetadataBatchLoader> m_loader;

    std::vector<MediaFile> m_files;
    ege::FileEditStore m_editStore;
    ege::FileViewFilterSort m_viewFilter;
    std::vector<DatePlanner::Plan> m_plans;
    std::unordered_map<std::string, size_t> m_rowByPath;

    std::vector<std::string> m_newNames;
    std::vector<size_t> m_seqNumbers;
    std::vector<bool> m_rawWillChange;

    std::vector<GeoPoint> m_routePoints;
    bool m_routeDashed = true;
    std::vector<GeoResolver::Result> m_geoResults;
    std::unordered_map<std::string, GeoPlace> m_places;
    std::string m_trackError;

    uint64_t m_generation = 0;

    size_t m_nextMetadataRow = 0;
    std::vector<std::string> m_pendingRefresh;
    std::unordered_set<std::string> m_writtenThisSession;
    bool m_loading = false;
};
