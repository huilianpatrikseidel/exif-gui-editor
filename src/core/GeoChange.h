#pragma once

#include <cstdint>
#include <string>

#include "core/CoreLibExport.h"
#include "geo/GeoPoint.h"

struct CORELIB_EXPORT GeoChange {
    enum class Mode {
        None,
        TrackLog,     // a GPS log covering the session
        Neighbours,   // interpolate from the files that already carry a position
        Manual,       // one position, dropped on the map, for every file
    };

    enum class PinTarget {
        MissingOnly = 0,  // files without an existing position (default)
        SelectedOnly = 1, // only the currently selected file
        AllFiles = 2,     // all visible files (overwriting existing positions)
    };

    Mode mode = Mode::None;
    PinTarget pinTarget = PinTarget::MissingOnly;
    uint64_t selectedFileId = 0;
    std::string trackFile;  // only for Mode::TrackLog
    GeoPoint manualPosition;

    int maxInterpolationSecs = 1800;
    int maxExtrapolationSecs = 1800;

    [[nodiscard]] bool isNoop() const {
        if (mode == Mode::TrackLog) return trackFile.empty();
        if (mode == Mode::Manual) return !manualPosition.isValid();
        return mode == Mode::None;
    }
};
