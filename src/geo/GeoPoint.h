#pragma once
#include <QDateTime>
#include <QString>
#include "GeoLibExport.h"

// A single position, optionally stamped with the time it was recorded.
//
// Coordinates stay in decimal degrees everywhere in this project. ExifTool
// converts to and from ISO-6709 itself when writing QuickTime GPSCoordinates
// (ConvInvISO6709 in QuickTime.pm), so nothing here should ever build that
// string by hand.
struct GEOLIB_EXPORT GeoPoint {
    double latitude = 0.0;    // degrees, positive north
    double longitude = 0.0;   // degrees, positive east
    double altitude = 0.0;    // metres above sea level
    bool hasAltitude = false;
    QDateTime timestamp;      // UTC; invalid for a position with no time

    bool isValid() const;

    // Human-readable form for the file grid, e.g. "-29.68472, -53.80694".
    QString toDisplayString(int precision = 5) const;

    // Linear interpolation between two anchors at the given moment. Used to
    // seed the synthetic GPX that drives ExifTool's own geotag interpolation,
    // and to preview the result before anything is written.
    static GeoPoint interpolate(const GeoPoint& before, const GeoPoint& after,
                                const QDateTime& at);
};
