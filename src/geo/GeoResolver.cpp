#include "geo/GeoResolver.h"

#include "common/I18n.h"
#include "common/Utf8.h"

#include <algorithm>
#include <cmath>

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
        if (gap > options.maxExtrapolationSecs) {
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
    if (span > options.maxInterpolationSecs) {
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
