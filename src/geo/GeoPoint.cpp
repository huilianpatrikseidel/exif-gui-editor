#include "geo/GeoPoint.h"
#include "common/Utf8.h"

#include <cmath>

bool GeoPoint::isValid() const {
    if (std::isnan(latitude) || std::isnan(longitude)) return false;
    if (latitude < -90.0 || latitude > 90.0) return false;
    if (longitude < -180.0 || longitude > 180.0) return false;
    // Exactly (0, 0) is in the Gulf of Guinea and is almost always a zeroed
    // field rather than a real fix, so it is rejected along with the rest.
    return !(std::abs(latitude) <= 1e-12 && std::abs(longitude) <= 1e-12);
}

std::string GeoPoint::toDisplayString(int precision) const {
    if (!isValid()) return {};
    return ege::formatDouble(latitude, precision) + ", " + ege::formatDouble(longitude, precision);
}

GeoPoint GeoPoint::interpolate(const GeoPoint& before, const GeoPoint& after,
                               const ege::DateTime& at) {
    if (!before.timestamp.isValid() || !after.timestamp.isValid()) return {};

    const int64_t span = before.timestamp.msecsTo(after.timestamp);
    if (span == 0) return before;

    const double t = static_cast<double>(before.timestamp.msecsTo(at)) /
                     static_cast<double>(span);

    GeoPoint result;
    result.latitude  = before.latitude  + (after.latitude  - before.latitude)  * t;
    result.longitude = before.longitude + (after.longitude - before.longitude) * t;
    if (before.hasAltitude && after.hasAltitude) {
        result.altitude = before.altitude + (after.altitude - before.altitude) * t;
        result.hasAltitude = true;
    }
    result.timestamp = at;
    return result;
}
