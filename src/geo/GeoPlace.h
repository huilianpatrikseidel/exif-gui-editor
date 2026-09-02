#pragma once
#include <QString>
#include "GeoLibExport.h"

// Where a position is, in words.
//
// Display only. A place name is a reading aid, not metadata the app invents,
// so nothing here is ever written into a file - see
// docs/04-planning/decisions.md.
struct GEOLIB_EXPORT GeoPlace {
    QString city;
    QString region;
    QString subregion;
    QString country;
    QString countryCode;  // ISO 3166-1 alpha-2
    QString timeZone;     // IANA, e.g. "America/Sao_Paulo"

    // Distance to the matched city. Negative when unknown.
    //
    // Worth carrying rather than discarding: the database answers with the
    // nearest city at any distance, so the number is the only thing separating
    // "this photo is in Santa Maria" from "this photo is somewhere within a
    // thousand kilometres of Tristan da Cunha".
    double distanceKm = -1.0;

    bool isValid() const;

    // The one line a tile has room for. Marked "near" once the match is far
    // enough away that it names a direction rather than a place.
    QString shortName() const;

    // Everything known, for the tooltip.
    QString displayName() const;

    // Past this the city is no longer where the photo was taken.
    static constexpr double nearThresholdKm = 10.0;
};
