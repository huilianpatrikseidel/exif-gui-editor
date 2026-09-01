#pragma once
#include <QByteArray>
#include <QList>
#include <QString>
#include "GeoLibExport.h"
#include "geo/GeoPoint.h"

// Turns known positions into a GPX file ExifTool can geotag from.
//
// This is what makes "interpolate between neighbouring files" cost almost
// nothing: the files that already carry GPS become anchors in a track, and the
// files that do not are then geotagged by ExifTool exactly as if a real GPS
// logger had produced it. The interpolation engine, the tolerances and the
// format support all come along for free.
class GEOLIB_EXPORT SyntheticGpxWriter {
public:
    // Anchors without a timestamp or a usable position are skipped: a GPX point
    // with no <time> is one ExifTool cannot match against anything.
    static QByteArray build(const QList<GeoPoint>& anchors);

    // Writes to a temporary file and returns its path. The caller owns it;
    // GeoTagRecipe's user deletes it once the batch is done.
    static QString writeTemporary(const QList<GeoPoint>& anchors,
                                  QString* error = nullptr);

    static int usableAnchorCount(const QList<GeoPoint>& anchors);
};
