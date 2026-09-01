#pragma once
#include <QList>
#include <QString>
#include "GeoLibExport.h"
#include "geo/GeoPoint.h"

// Reads a GPS track file into anchors.
//
// **For the preview only.** The writing is done by ExifTool's `-geotag`, which
// understands GPX, NMEA, KML, IGC, Garmin XML and TCX, Magellan, Honeywell,
// Winplus, Bramor, Google Takeout JSON and CSV. Reimplementing that would be
// absurd; reimplementing GPX so the grid can say what will happen is not.
//
// Same split as RenameMask: C++ computes the preview, ExifTool does the write.
// Where the two could disagree, the UI says the preview is unavailable rather
// than guessing.
class GEOLIB_EXPORT TrackLog {
public:
    // Sorted by timestamp. Empty on failure, with `error` set.
    static QList<GeoPoint> load(const QString& path, QString* error = nullptr);
    static QList<GeoPoint> parseGpx(const QByteArray& xml, QString* error = nullptr);

    // Whether this class can read the file well enough to preview it. False for
    // the formats only ExifTool understands - those still write correctly.
    static bool canPreview(const QString& path);
};
