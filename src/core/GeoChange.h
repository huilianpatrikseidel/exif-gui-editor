#pragma once
#include <QString>
#include "CoreLibExport.h"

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
    };

    Mode mode = Mode::None;
    QString trackFile;  // only for Mode::TrackLog

    // Mirror ExifTool's GeoMaxIntSecs / GeoMaxExtSecs so the preview and the
    // write agree about which files are in range.
    int maxInterpolationSecs = 1800;
    int maxExtrapolationSecs = 1800;

    bool isNoop() const {
        if (mode == Mode::TrackLog) return trackFile.isEmpty();
        return mode == Mode::None;
    }
};
