#pragma once

#include <string>

#include "geo/GeoLibExport.h"

// Where a position is, in words.
//
// Display only. A place name is a reading aid, not metadata the app invents,
// so nothing here is ever written into a file.
struct GEOLIB_EXPORT GeoPlace {
    std::string city;
    std::string region;
    std::string subregion;
    std::string country;
    std::string countryCode;  // ISO 3166-1 alpha-2
    std::string timeZone;     // IANA, e.g. "America/Sao_Paulo"

    // Distance to the matched city. Negative when unknown.
    double distanceKm = -1.0;

    [[nodiscard]] bool isValid() const;

    // The one line a tile has room for. Marked "near" once the match is far
    // enough away that it names a direction rather than a place.
    [[nodiscard]] std::string shortName() const;

    // Everything known, for the tooltip.
    [[nodiscard]] std::string displayName() const;

    // Past this the city is no longer where the photo was taken.
    static constexpr double nearThresholdKm = 10.0;
};
