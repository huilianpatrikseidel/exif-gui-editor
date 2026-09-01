#pragma once
#include <QDateTime>
#include <QList>
#include <QString>
#include "GeoLibExport.h"
#include "geo/GeoPoint.h"

// Works out where a file was, from a set of known positions.
//
// One resolver serves both sources the user asked for: a track log parsed by
// TrackLog, and the positions of neighbouring files that already carry GPS.
// Both are just anchors with timestamps.
//
// It is also what the grid previews, so a file the resolver refuses is a file
// the batch will leave alone - the same relationship DatePlanner has with
// TagRecipe.
class GEOLIB_EXPORT GeoResolver {
public:
    struct Options {
        // Mirrors ExifTool's GeoMaxIntSecs / GeoMaxExtSecs, defaults included,
        // so a track that ExifTool would accept is one this previews.
        int maxInterpolationSecs = 1800;
        int maxExtrapolationSecs = 1800;
    };

    struct Result {
        GeoPoint position;
        // False when the answer came from one side only. The UI says which,
        // because extrapolating half an hour past the end of a track is a
        // guess and interpolating between two fixes is not.
        bool interpolated = false;
        QString reason;  // why there is no position, for the tile

        bool ok() const { return position.isValid(); }
    };

    // `anchors` must be sorted by timestamp; TrackLog::load guarantees it, and
    // so does anchorsFrom().
    // The default is spelled out in the .cpp: a default argument constructing
    // Options here would need the class to be complete before it is.
    static Result resolve(const QList<GeoPoint>& anchors, const QDateTime& when,
                          const Options& options);
    static Result resolve(const QList<GeoPoint>& anchors, const QDateTime& when);
};
