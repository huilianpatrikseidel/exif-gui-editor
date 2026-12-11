#pragma once

#include <limits>
#include <string>

#include "common/DateTime.h"
#include "geo/GeoLibExport.h"

// One point on the Earth, optionally at a known time and elevation.
//
// Plain value type so both the EXIF reader and the GPX parser speak the same
// language without dragging Qt Position or anything heavier into the library.
struct GEOLIB_EXPORT GeoPoint {
    double latitude  = std::numeric_limits<double>::quiet_NaN();
    double longitude = std::numeric_limits<double>::quiet_NaN();
    double altitude  = 0.0;
    bool hasAltitude = false;
    ege::DateTime timestamp;

    [[nodiscard]] bool isValid() const;

    // Readable coordinates for tiles and tooltips.
    [[nodiscard]] std::string toDisplayString(int precision = 5) const;

    // Linear interpolation between two timed fixes. Good enough for cameras
    // spaced minutes apart; great-circle math would not move the needle by a
    // pixel on any normal trip.
    static GeoPoint interpolate(const GeoPoint& before, const GeoPoint& after,
                                const ege::DateTime& at);
};
