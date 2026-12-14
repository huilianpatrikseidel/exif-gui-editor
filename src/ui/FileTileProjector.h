#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "core/DatePlanner.h"
#include "core/FileFilter.h"
#include "core/MediaFile.h"
#include "geo/GeoResolver.h"
#include "geo/PlaceLookup.h"
#include "ui/AppLibExport.h"
#include "ui/FileEditState.h"
#include "ui/FileGridModel.h"

namespace ege {

/// Stateless projection helpers that compute tiles, review rows, map markers, and summaries from FileGridModel state.
class APPLIB_EXPORT FileTileProjector {
public:
    struct Context {
        const std::vector<MediaFile>& files;
        const std::vector<FileEditState>& edits;
        const std::vector<DatePlanner::Plan>& plans;
        const std::vector<GeoResolver::Result>& geoResults;
        const std::vector<std::string>& newNames;
        const std::unordered_map<std::string, GeoPlace>& places;
        const FileFilter& filter;
        const std::vector<size_t>& visibleRows;
        const std::unordered_set<std::string>& writtenThisSession;
    };

    [[nodiscard]] static bool rowWillChange(const Context& ctx, size_t row);
    [[nodiscard]] static GeoPoint placeAnchorFor(const Context& ctx, size_t row);
    [[nodiscard]] static std::string placeNameFor(
        const std::unordered_map<std::string, GeoPlace>& places,
        const GeoPoint& point);

    [[nodiscard]] static FileGridModel::TileViewData tileAtRow(const Context& ctx, size_t row);
    [[nodiscard]] static std::vector<FileGridModel::ReviewRow> buildReviewRows(const Context& ctx);
    [[nodiscard]] static std::vector<MapMarkerCluster> positionMarkers(const Context& ctx, int limit);
    [[nodiscard]] static std::vector<uint64_t> visibleIdsAtPosition(
        const Context& ctx,
        double lat,
        double lon);

    [[nodiscard]] static bool hasAnyRelativePlannedDateChange(const Context& ctx);
    [[nodiscard]] static int pendingGeoCount(const std::vector<GeoResolver::Result>& geoResults);
    [[nodiscard]] static int writableCount(const std::vector<MediaFile>& files);
    [[nodiscard]] static int plannedChangeCount(const Context& ctx);
    [[nodiscard]] static int plannedChangeAlreadyWrittenCount(const Context& ctx);
    [[nodiscard]] static int64_t totalBytes(const std::vector<MediaFile>& files);
    [[nodiscard]] static int64_t plannedBytes(const Context& ctx);
};

}  // namespace ege
