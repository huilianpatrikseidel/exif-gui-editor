#include "GeoResolver.h"

#include <QCoreApplication>

#include <algorithm>

namespace {

QString tr(const char* text) {
    return QCoreApplication::translate("GeoResolver", text);
}

QString describeGap(qint64 seconds) {
    if (seconds < 120) return QCoreApplication::translate("GeoResolver", "%1 s").arg(seconds);
    if (seconds < 7200) {
        return QCoreApplication::translate("GeoResolver", "%1 min").arg(seconds / 60);
    }
    return QCoreApplication::translate("GeoResolver", "%1 h").arg(seconds / 3600);
}

}  // namespace

GeoResolver::Result GeoResolver::resolve(const QList<GeoPoint>& anchors,
                                         const QDateTime& when) {
    return resolve(anchors, when, Options());
}

GeoResolver::Result GeoResolver::resolve(const QList<GeoPoint>& anchors,
                                         const QDateTime& when,
                                         const Options& options) {
    Result result;

    if (anchors.isEmpty()) {
        result.reason = tr("no positions to work from");
        return result;
    }
    if (!when.isValid()) {
        // Without a time there is nothing to match against, whatever the track
        // contains.
        result.reason = tr("no date to match against the track");
        return result;
    }

    // First anchor at or after `when`. Comparing QDateTime handles the offsets:
    // GPX times are UTC, capture times are usually local, and both know it.
    const auto after = std::lower_bound(
        anchors.begin(), anchors.end(), when,
        [](const GeoPoint& point, const QDateTime& moment) {
            return point.timestamp < moment;
        });

    // Before the track starts, or after it ends: extrapolation, and only within
    // the allowance.
    if (after == anchors.begin() || after == anchors.end()) {
        const GeoPoint& nearest = (after == anchors.begin()) ? anchors.first()
                                                             : anchors.last();
        const qint64 gap = qAbs(nearest.timestamp.secsTo(when));
        if (gap > options.maxExtrapolationSecs) {
            result.reason = tr("%1 outside the track").arg(describeGap(gap));
            return result;
        }
        result.position = nearest;
        result.position.timestamp = when;
        result.interpolated = false;
        return result;
    }

    const GeoPoint& before = *(after - 1);
    const GeoPoint& next = *after;

    // An exact hit needs no interpolation and no tolerance check.
    if (next.timestamp == when) {
        result.position = next;
        result.interpolated = true;
        return result;
    }

    const qint64 span = before.timestamp.secsTo(next.timestamp);
    if (span > options.maxInterpolationSecs) {
        // The two fixes are real but too far apart to claim anything about the
        // middle - the device was off, or out of sky.
        result.reason = tr("gap of %1 between fixes").arg(describeGap(span));
        return result;
    }

    result.position = GeoPoint::interpolate(before, next, when);
    result.interpolated = true;
    if (!result.position.isValid()) {
        result.reason = tr("the surrounding positions are unusable");
    }
    return result;
}
