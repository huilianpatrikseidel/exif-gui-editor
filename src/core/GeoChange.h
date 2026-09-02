#pragma once
#include <QString>
#include "CoreLibExport.h"
#include "geo/GeoPoint.h"

// What the user asked for in the Location section.
//
// Intent only, like DateChange: it names no files and resolves no positions.
// GeoResolver turns it into a position per file, and GeoTagRecipe turns that
// into arguments - the same three-step split the dates use, and for the same
// reason: the preview and the write come from one computation.
struct CORELIB_EXPORT GeoChange {
    enum class Mode {
        None,
        TrackLog,     // a GPS log covering the session
        Neighbours,   // interpolate from the files that already carry a position
        Manual,       // one position, dropped on the map, for every file
    };

    Mode mode = Mode::None;
    QString trackFile;      // only for Mode::TrackLog

    // Only for Mode::Manual. Carries no timestamp: a pin is a place, not a
    // fix, so nothing about it is interpolated and the tolerances below do
    // not apply to it.
    GeoPoint manualPosition;

    // Mirror ExifTool's GeoMaxIntSecs / GeoMaxExtSecs so the preview and the
    // write agree about which files are in range.
    int maxInterpolationSecs = 1800;
    int maxExtrapolationSecs = 1800;

    bool isNoop() const {
        if (mode == Mode::TrackLog) return trackFile.isEmpty();
        if (mode == Mode::Manual) return !manualPosition.isValid();
        return mode == Mode::None;
    }
};
