#include "ui/GeoController.h"

#include "common/I18n.h"
#include "common/Utf8.h"
#include "core/AppSettings.h"

namespace ege {

namespace {

bool sameGeo(const GeoChange& a, const GeoChange& b) {
    return a.mode == b.mode && a.trackFile == b.trackFile &&
           a.manualPosition.latitude == b.manualPosition.latitude &&
           a.manualPosition.longitude == b.manualPosition.longitude &&
           a.manualPosition.isValid() == b.manualPosition.isValid() &&
           a.maxInterpolationSecs == b.maxInterpolationSecs &&
           a.maxExtrapolationSecs == b.maxExtrapolationSecs &&
           a.unlimitedTimeWindow == b.unlimitedTimeWindow;
}

}  // namespace

GeoController::GeoController(FileGridModel& model,
                             SelectedIdFn selectedIdFn,
                             TargetIdsFn targetIdsFn,
                             RecordCommandFn recordFn,
                             NotifyFn notifyOutputFn)
    : m_model(model)
    , m_selectedIdFn(std::move(selectedIdFn))
    , m_targetIdsFn(std::move(targetIdsFn))
    , m_recordFn(std::move(recordFn))
    , m_notifyOutputFn(std::move(notifyOutputFn)) {}

void GeoController::resetDraft() {
    m_draftGeo = GeoChange{};
}

GeoChange GeoController::geoChange() const {
    const uint64_t selId = m_selectedIdFn ? m_selectedIdFn() : 0;
    auto res = inspectEditField(
        &m_model, selId, m_draftGeo,
        [](const FileEditState& s) { return s.geo; },
        sameGeo);
    if (res.second && selId == 0) {
        const size_t vis = m_model.visibleRowCount();
        for (size_t i = 0; i < vis; ++i) {
            const auto* st = m_model.editStateAtRow(m_model.sourceRowForVisible(i));
            if (st && st->geo.mode == GeoChange::Mode::Neighbours) {
                return st->geo;
            }
        }
    }
    return res.first;
}

bool GeoController::geoMixed() const {
    const uint64_t selId = m_selectedIdFn ? m_selectedIdFn() : 0;
    return inspectEditField(
        &m_model, selId, m_draftGeo,
        [](const FileEditState& s) { return s.geo; },
        sameGeo).second;
}

int GeoController::geoMode() const {
    switch (geoChange().mode) {
        case GeoChange::Mode::TrackLog:   return kModeTrackLog;
        case GeoChange::Mode::Neighbours: return kModeNeighbours;
        case GeoChange::Mode::Manual:     return kModeManual;
        default:                          return kModeNone;
    }
}

std::string GeoController::trackFile() const { return geoChange().trackFile; }
int GeoController::geoMaxInterpolationSecs() const { return geoChange().maxInterpolationSecs; }
int GeoController::geoMaxExtrapolationSecs() const { return geoChange().maxExtrapolationSecs; }
bool GeoController::geoUnlimitedTime() const { return geoChange().unlimitedTimeWindow; }
double GeoController::pinLatitude() const { return geoChange().manualPosition.latitude; }
double GeoController::pinLongitude() const { return geoChange().manualPosition.longitude; }

bool GeoController::hasPin() const {
    const GeoChange gc = geoChange();
    return gc.mode == GeoChange::Mode::Manual && gc.manualPosition.isValid();
}

std::string GeoController::pinPlaceName() const {
    const GeoChange gc = geoChange();
    if (!gc.manualPosition.isValid()) return {};
    return m_model.placeNameFor(gc.manualPosition);
}

bool GeoController::showPlaceNames() const {
    return AppSettings::instance().showPlaceNames();
}

void GeoController::setShowPlaceNames(bool enabled) {
    if (AppSettings::instance().showPlaceNames() == enabled) return;
    AppSettings::instance().setShowPlaceNames(enabled);
    m_model.refreshPlaces();
    if (m_notifyOutputFn) m_notifyOutputFn();
}

std::string GeoController::geoStatus() const {
    const int gm = geoMode();
    if (gm == kModeNone && !m_model.hasAnyMapEdits()) return {};

    const std::string problem = m_model.trackError();
    if (!problem.empty()) return problem;

    if (gm == kModeManual && !hasPin()) {
        return ege::tr("AppController", "Click the map to choose a position.");
    }

    const int pending = m_model.pendingGeoCount();
    if (pending == 0) {
        return (gm == kModeManual)
            ? ege::tr("AppController", "No writable file can receive a position.")
            : ege::tr("AppController", "No file is close enough in time to be given a position.");
    }
    return ege::trn("AppController", "%n file(s) will get a position.", pending);
}

std::vector<MapMarkerCluster> GeoController::mapMarkers() const {
    return m_model.positionMarkers();
}

const std::vector<GeoPoint>& GeoController::mapRoutePoints() const noexcept {
    return m_model.routePoints();
}

bool GeoController::mapRouteDashed() const noexcept {
    return m_model.routeDashed();
}

std::optional<std::pair<double, double>> GeoController::mapStartCenter() const {
    if (hasPin()) {
        const GeoChange gc = geoChange();
        return std::make_pair(gc.manualPosition.latitude, gc.manualPosition.longitude);
    }
    const auto markers = m_model.positionMarkers(1);
    if (markers.empty()) return std::nullopt;
    return std::make_pair(markers.front().latitude, markers.front().longitude);
}

std::vector<uint64_t> GeoController::visibleIdsAtMarker(double lat, double lon) const {
    return m_model.visibleIdsAtPosition(lat, lon);
}

void GeoController::pushGeoChange(const GeoChange& geo, std::string desc, uint64_t mergeId) {
    const auto targets = m_targetIdsFn ? m_targetIdsFn() : std::vector<uint64_t>{};
    m_recordFn(std::move(desc), mergeId, [this, geo, targets]() {
        m_draftGeo = geo;
        m_model.setGeoChangeForTargets(geo, targets);
    });
}

void GeoController::setGeoMode(int mode) {
    GeoChange gc = geoChange();
    GeoChange::Mode nextMode = GeoChange::Mode::None;
    switch (mode) {
        case kModeTrackLog:   nextMode = GeoChange::Mode::TrackLog; break;
        case kModeNeighbours: nextMode = GeoChange::Mode::Neighbours; break;
        case kModeManual:     nextMode = GeoChange::Mode::Manual; break;
        default:              nextMode = GeoChange::Mode::None; break;
    }
    if (!geoMixed() && gc.mode == nextMode) return;
    gc.mode = nextMode;
    if (nextMode != GeoChange::Mode::Manual) {
        gc.manualPosition = GeoPoint();
    }
    if (nextMode == GeoChange::Mode::Neighbours) {
        const auto targets = m_targetIdsFn ? m_targetIdsFn() : std::vector<uint64_t>{};
        m_recordFn(ege::tr("History", "Interpolate from neighbours"), 0, [this, gc, targets]() {
            m_draftGeo = gc;
            m_model.applyGeoModeForTargets(gc, targets);
        });
        return;
    }
    std::string desc;
    switch (nextMode) {
        case GeoChange::Mode::TrackLog: desc = ege::tr("History", "Use GPS track"); break;
        case GeoChange::Mode::Manual:   desc = ege::tr("History", "Select manual pin mode"); break;
        default:                        desc = ege::tr("History", "Clear location edit"); break;
    }
    pushGeoChange(gc, std::move(desc));
}

void GeoController::setTrackFile(const std::string& file) {
    GeoChange gc = geoChange();
    const std::string path = ege::localPathFromUrlOrPath(file);
    if (!geoMixed() && gc.trackFile == path) return;
    gc.trackFile = path;
    pushGeoChange(gc, ege::tr("History", "Choose GPS track"));
}

void GeoController::setGeoMaxInterpolationSecs(int seconds) {
    GeoChange gc = geoChange();
    if (!geoMixed() && gc.maxInterpolationSecs == seconds) return;
    const auto targets = m_targetIdsFn ? m_targetIdsFn() : std::vector<uint64_t>{};
    m_recordFn(ege::tr("History", "Change GPS gap limit"), 102, [this, gc, seconds, targets]() {
        m_draftGeo.maxInterpolationSecs = seconds;
        m_model.setGeoTimeBoundsForTargets(seconds, gc.maxExtrapolationSecs,
                                           gc.unlimitedTimeWindow, targets);
    });
}

void GeoController::setGeoMaxExtrapolationSecs(int seconds) {
    GeoChange gc = geoChange();
    if (!geoMixed() && gc.maxExtrapolationSecs == seconds) return;
    const auto targets = m_targetIdsFn ? m_targetIdsFn() : std::vector<uint64_t>{};
    m_recordFn(ege::tr("History", "Change GPS end limit"), 103, [this, gc, seconds, targets]() {
        m_draftGeo.maxExtrapolationSecs = seconds;
        m_model.setGeoTimeBoundsForTargets(gc.maxInterpolationSecs, seconds,
                                           gc.unlimitedTimeWindow, targets);
    });
}

void GeoController::setGeoUnlimitedTime(bool unlimited) {
    GeoChange gc = geoChange();
    if (!geoMixed() && gc.unlimitedTimeWindow == unlimited) return;
    const auto targets = m_targetIdsFn ? m_targetIdsFn() : std::vector<uint64_t>{};
    m_recordFn(ege::tr("History", "Toggle unlimited GPS window"), 0, [this, gc, unlimited, targets]() {
        m_draftGeo.unlimitedTimeWindow = unlimited;
        m_model.setGeoTimeBoundsForTargets(gc.maxInterpolationSecs, gc.maxExtrapolationSecs,
                                           unlimited, targets);
    });
}

void GeoController::setPin(double latitude, double longitude, bool coalesceDrag) {
    GeoPoint point;
    point.latitude = latitude;
    point.longitude = longitude;
    if (!point.isValid()) return;

    GeoChange gc = geoChange();
    gc.mode = GeoChange::Mode::Manual;
    gc.manualPosition = point;
    pushGeoChange(gc, ege::tr("History", "Place GPS pin"), coalesceDrag ? kDragPinMergeId : 0);
}

void GeoController::clearPin() {
    if (!hasPin() && !geoMixed()) return;
    const auto targets = m_targetIdsFn ? m_targetIdsFn() : std::vector<uint64_t>{};
    m_recordFn(ege::tr("History", "Remove GPS pin"), 0, [this, targets]() {
        m_draftGeo.manualPosition = GeoPoint();
        if (m_draftGeo.mode == GeoChange::Mode::Manual) {
            m_draftGeo.mode = GeoChange::Mode::None;
        }
        m_model.clearPinForTargets(targets);
    });
}

void GeoController::stripGps() {
    const auto targets = m_targetIdsFn ? m_targetIdsFn() : std::vector<uint64_t>{};
    m_recordFn(ege::tr("History", "Remove GPS location"), 0, [this, targets]() {
        m_draftGeo.manualPosition = GeoPoint();
        m_draftGeo.mode = GeoChange::Mode::None;
        m_model.clearPinForTargets(targets);
        PrivacyChange priv;
        if (const uint64_t selId = m_selectedIdFn ? m_selectedIdFn() : 0; selId != 0) {
            if (const auto* st = m_model.editStateForId(selId)) priv = st->privacy;
        }
        priv.stripGps = true;
        m_model.setPrivacyChangeForTargets(priv, targets);
    });
}

}  // namespace ege
