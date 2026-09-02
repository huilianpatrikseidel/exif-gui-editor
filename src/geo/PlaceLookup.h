#pragma once
#include <QHash>
#include <QList>
#include <QString>
#include "GeoLibExport.h"
#include "geo/GeoPlace.h"
#include "geo/GeoPoint.h"

class ExifToolSession;

// Turns coordinates into place names, offline.
//
// ExifTool ships Geolocation.dat (3.15 MB) inside the standard Windows
// distribution, so this needs no network and no API key. Two things make it
// usable behind a grid of thousands of files:
//
//  - **A cache**, keyed by the coordinate rounded to two decimals (~1.1 km).
//    That bounds a batch's cost by the number of square kilometres it covers
//    rather than the number of files in it: an afternoon around one town is a
//    handful of lookups. Note it bounds the count - it does not promise that
//    two neighbouring points share a key, since either side of a cell boundary
//    is still two cells.
//
//  - **A distance cap.** Without `-api GeolocMaxDist` the database answers with
//    the nearest city however absurdly far away it is: the middle of the South
//    Atlantic returns Tristan da Cunha at 1163 km, Antarctica returns Chile at
//    4243 km, and the nonsense coordinate 999,999 returns Chile at 2934 km. A
//    grid that confidently mislabels a photo is worse than one that says
//    nothing, so out-of-range means no answer.
//
// Lookups do not need a file. `-api geolocation=LAT,LON` with a `-p` format and
// `-f` resolves a bare coordinate, which is what lets the same class serve both
// the positions read from files and the ones interpolated for files that have
// none. Given a file that already carries GPS, ExifTool prefers the file's own
// position over the option, so the file-less form is the only one that answers
// the question actually being asked.
class GEOLIB_EXPORT PlaceLookup {
public:
    explicit PlaceLookup(ExifToolSession* session);

    // Beyond this the nearest city names a direction rather than a location,
    // and resolve() reports nothing at all. Defaults to 100 km.
    void setMaxDistanceKm(int km);
    int maxDistanceKm() const { return m_maxDistanceKm; }

    // An invalid point, or one with no city in range, yields an invalid
    // GeoPlace. That is an answer, not an error.
    GeoPlace resolve(const GeoPoint& point);

    // Keyed by cacheKey(), so callers holding several files at the same place
    // get one entry and one lookup.
    QHash<QString, GeoPlace> resolveAll(const QList<GeoPoint>& points);

    void clearCache();
    int cacheSize() const { return m_cache.size(); }

    // --- exposed for tests ----------------------------------------------------

    // Coordinates rounded to two decimals, "lat,lon". Also the exact string
    // handed to `-api geolocation=`, so what is cached is what was asked.
    static QString cacheKey(const GeoPoint& point);

    // Parses the pipe-separated line printFormat() produces. ExifTool writes a
    // bare "-" for each tag it has no value for, and `|` cannot appear in a
    // place name, which is why the format uses it.
    static GeoPlace parseLine(const QString& line);

    static QString printFormat();

private:
    ExifToolSession* m_session = nullptr;
    QHash<QString, GeoPlace> m_cache;
    int m_maxDistanceKm = 100;
};
