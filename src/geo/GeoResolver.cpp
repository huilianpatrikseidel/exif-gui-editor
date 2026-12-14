#include "geo/GeoResolver.h"

#include "common/I18n.h"
#include "common/Utf8.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace {

std::string tr(const char* text) {
    return ege::tr("GeoResolver", text);
}

std::string describeGap(int64_t seconds) {
    if (seconds < 120) {
        return ege::arg1(tr("%1 s"), std::to_string(seconds));
    }
    if (seconds < 7200) {
        return ege::arg1(tr("%1 min"), std::to_string(seconds / 60));
    }
    return ege::arg1(tr("%1 h"), std::to_string(seconds / 3600));
}

GeoPoint interpolateByOrder(const GeoResolver::IndexedAnchor& before,
                            const GeoResolver::IndexedAnchor& after,
                            size_t order,
                            const ege::DateTime& when) {
    if (after.order <= before.order) return before.point;
    const double t = std::clamp(
        static_cast<double>(order - before.order) / static_cast<double>(after.order - before.order),
        0.0, 1.0);

    GeoPoint result;
    result.latitude = before.point.latitude + (after.point.latitude - before.point.latitude) * t;
    result.longitude = before.point.longitude + (after.point.longitude - before.point.longitude) * t;
    if (before.point.hasAltitude && after.point.hasAltitude) {
        result.altitude = before.point.altitude + (after.point.altitude - before.point.altitude) * t;
        result.hasAltitude = true;
    }
    result.timestamp = when;
    return result;
}

}  // namespace

GeoResolver::Result GeoResolver::resolve(const std::vector<GeoPoint>& anchors,
                                         const ege::DateTime& when) {
    return resolve(anchors, when, Options());
}

GeoResolver::Result GeoResolver::resolve(const std::vector<GeoPoint>& anchors,
                                         const ege::DateTime& when,
                                         const Options& options) {
    Result result;

    if (anchors.empty()) {
        result.reason = tr("no positions to work from");
        return result;
    }
    if (!when.isValid()) {
        result.reason = tr("no date to match against the track");
        return result;
    }

    const auto after = std::lower_bound(
        anchors.begin(), anchors.end(), when,
        [](const GeoPoint& point, const ege::DateTime& moment) {
            return point.timestamp < moment;
        });

    if (after == anchors.begin() || after == anchors.end()) {
        const GeoPoint& nearest = (after == anchors.begin()) ? anchors.front()
                                                             : anchors.back();
        const int64_t gap = std::abs(nearest.timestamp.secsTo(when));
        if (!options.unlimitedTimeWindow && gap > options.maxExtrapolationSecs) {
            result.reason = ege::arg1(tr("%1 outside the track"), describeGap(gap));
            return result;
        }
        result.position = nearest;
        result.position.timestamp = when;
        result.interpolated = false;
        return result;
    }

    const GeoPoint& before = *(after - 1);
    const GeoPoint& next = *after;

    if (next.timestamp == when) {
        result.position = next;
        result.interpolated = true;
        return result;
    }

    const int64_t span = before.timestamp.secsTo(next.timestamp);
    if (!options.unlimitedTimeWindow && span > options.maxInterpolationSecs) {
        result.reason = ege::arg1(tr("gap of %1 between fixes"), describeGap(span));
        return result;
    }

    result.position = GeoPoint::interpolate(before, next, when);
    result.interpolated = true;
    if (!result.position.isValid()) {
        result.reason = tr("the surrounding positions are unusable");
    }
    return result;
}

GeoResolver::Result GeoResolver::resolveIndexed(const std::vector<IndexedAnchor>& anchors,
                                                const ege::DateTime& when,
                                                size_t order,
                                                const Options& options) {
    Result result;
    if (anchors.empty()) {
        result.reason = tr("no positions to work from");
        return result;
    }

    std::vector<IndexedAnchor> timed;
    std::vector<IndexedAnchor> ordered;
    timed.reserve(anchors.size());
    ordered.reserve(anchors.size());
    for (const IndexedAnchor& a : anchors) {
        if (!a.point.isValid()) continue;
        ordered.push_back(a);
        if (a.point.timestamp.isValid()) timed.push_back(a);
    }

    if (ordered.empty()) {
        result.reason = tr("no positions to work from");
        return result;
    }

    const bool canUseTimed =
        when.isValid() && (timed.size() >= 2 || (timed.size() == 1 && ordered.size() == 1));
    if (canUseTimed) {
        std::sort(timed.begin(), timed.end(), [](const IndexedAnchor& a, const IndexedAnchor& b) {
            if (a.point.timestamp != b.point.timestamp) {
                return a.point.timestamp < b.point.timestamp;
            }
            return a.order < b.order;
        });

        const auto after = std::lower_bound(
            timed.begin(), timed.end(), std::make_pair(when, order),
            [](const IndexedAnchor& a, const std::pair<ege::DateTime, size_t>& key) {
                if (a.point.timestamp != key.first) {
                    return a.point.timestamp < key.first;
                }
                return a.order < key.second;
            });

        if (after != timed.end() && after->point.timestamp == when && after->order == order) {
            result.position = after->point;
            result.interpolated = false;
            return result;
        }

        if (after == timed.begin() || after == timed.end()) {
            const IndexedAnchor& nearest = (after == timed.begin()) ? timed.front() : timed.back();
            const int64_t gap = std::abs(nearest.point.timestamp.secsTo(when));
            if (!options.unlimitedTimeWindow && gap > options.maxExtrapolationSecs) {
                result.reason = ege::arg1(tr("%1 outside the track"), describeGap(gap));
                return result;
            }
            result.position = nearest.point;
            result.position.timestamp = when;
            result.interpolated = false;
            return result;
        }

        const IndexedAnchor& before = *(after - 1);
        const IndexedAnchor& next = *after;
        if (before.point.timestamp == next.point.timestamp) {
            result.position = interpolateByOrder(before, next, order, when);
            result.interpolated = true;
            return result;
        }

        const int64_t span = before.point.timestamp.secsTo(next.point.timestamp);
        if (!options.unlimitedTimeWindow && span > options.maxInterpolationSecs) {
            result.reason = ege::arg1(tr("gap of %1 between fixes"), describeGap(span));
            return result;
        }

        result.position = GeoPoint::interpolate(before.point, next.point, when);
        result.interpolated = true;
        if (!result.position.isValid()) {
            result.reason = tr("the surrounding positions are unusable");
        }
        return result;
    }

    if (!options.unlimitedTimeWindow) {
        result.reason = tr("no date to match against the track");
        return result;
    }

    // Unlimited fallback: resolve by gallery sequence order when capture timestamps are absent.
    std::sort(ordered.begin(), ordered.end(), [](const IndexedAnchor& a, const IndexedAnchor& b) {
        return a.order < b.order;
    });
    const auto afterOrd = std::lower_bound(
        ordered.begin(), ordered.end(), order,
        [](const IndexedAnchor& a, size_t key) { return a.order < key; });

    if (afterOrd != ordered.end() && afterOrd->order == order) {
        result.position = afterOrd->point;
        result.interpolated = false;
        return result;
    }
    if (afterOrd == ordered.begin() || afterOrd == ordered.end()) {
        const IndexedAnchor& nearest = (afterOrd == ordered.begin()) ? ordered.front() : ordered.back();
        result.position = nearest.point;
        result.interpolated = false;
        return result;
    }

    const IndexedAnchor& before = *(afterOrd - 1);
    const IndexedAnchor& next = *afterOrd;
    result.position = interpolateByOrder(before, next, order, when);
    result.interpolated = true;
    return result;
}
