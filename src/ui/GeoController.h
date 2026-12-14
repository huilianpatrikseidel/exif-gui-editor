#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "core/GeoChange.h"
#include "geo/GeoPoint.h"
#include "ui/AppLibExport.h"
#include "ui/FileGridModel.h"

namespace ege {

/// Cohesive coordinator for Map/Location state, manual pins, Neighbours, TrackLog,
/// map marker queries, route polyline, and direct GPS removal, extracted from AppController.
class APPLIB_EXPORT GeoController {
public:
    using TargetIdsFn = std::function<const std::vector<uint64_t>&()>;
    using SelectedIdFn = std::function<uint64_t()>;
    using RecordCommandFn = std::function<void(std::string desc, uint64_t mergeId, std::function<void()> fn)>;
    using NotifyFn = std::function<void()>;

    static constexpr int kModeNone = 0;
    static constexpr int kModeTrackLog = 1;
    static constexpr int kModeNeighbours = 2;
    static constexpr int kModeManual = 3;

    GeoController(FileGridModel& model,
                  SelectedIdFn selectedIdFn,
                  TargetIdsFn targetIdsFn,
                  RecordCommandFn recordFn,
                  NotifyFn notifyOutputFn);

    [[nodiscard]] GeoChange geoChange() const;
    [[nodiscard]] bool geoMixed() const;
    [[nodiscard]] int geoMode() const;
    [[nodiscard]] std::string trackFile() const;
    [[nodiscard]] int geoMaxInterpolationSecs() const;
    [[nodiscard]] int geoMaxExtrapolationSecs() const;
    [[nodiscard]] bool geoUnlimitedTime() const;
    [[nodiscard]] double pinLatitude() const;
    [[nodiscard]] double pinLongitude() const;
    [[nodiscard]] bool hasPin() const;
    [[nodiscard]] std::string pinPlaceName() const;
    [[nodiscard]] std::string geoStatus() const;
    [[nodiscard]] bool showPlaceNames() const;

    [[nodiscard]] std::vector<MapMarkerCluster> mapMarkers() const;
    [[nodiscard]] const std::vector<GeoPoint>& mapRoutePoints() const noexcept;
    [[nodiscard]] bool mapRouteDashed() const noexcept;
    [[nodiscard]] std::optional<std::pair<double, double>> mapStartCenter() const;
    [[nodiscard]] std::vector<uint64_t> visibleIdsAtMarker(double lat, double lon) const;

    void setGeoMode(int mode);
    void setTrackFile(const std::string& file);
    void setGeoMaxInterpolationSecs(int seconds);
    void setGeoMaxExtrapolationSecs(int seconds);
    void setGeoUnlimitedTime(bool unlimited);
    void setShowPlaceNames(bool enabled);
    void setPin(double latitude, double longitude, bool coalesceDrag = false);
    void clearPin();
    void stripGps();
    void resetDraft();

    [[nodiscard]] const GeoChange& draftGeo() const noexcept { return m_draftGeo; }
    void setDraftGeo(const GeoChange& gc) { m_draftGeo = gc; }

private:
    static constexpr uint64_t kDragPinMergeId = 101;
    void pushGeoChange(const GeoChange& geo, std::string desc, uint64_t mergeId = 0);

    FileGridModel& m_model;
    SelectedIdFn m_selectedIdFn;
    TargetIdsFn m_targetIdsFn;
    RecordCommandFn m_recordFn;
    NotifyFn m_notifyOutputFn;
    GeoChange m_draftGeo;
};

}  // namespace ege
