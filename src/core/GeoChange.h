#pragma once

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include "core/CoreLibExport.h"
#include "geo/GeoPoint.h"

struct CORELIB_EXPORT GeoChange {
    enum class Mode {
        None,
        TrackLog,     // a GPS log covering the session
        Neighbours,   // interpolate from files that already carry or were pinned a position
        Manual,       // one position, dropped on the map, for target files
    };

    Mode mode = Mode::None;
    uint64_t selectedFileId = 0;
    std::vector<uint64_t> selectedFileIds;
    std::string trackFile;  // only for Mode::TrackLog
    GeoPoint manualPosition;

    int maxInterpolationSecs = 1800;
    int maxExtrapolationSecs = 1800;
    bool unlimitedTimeWindow = true;  // used in Mode::Neighbours to bridge arbitrary session gaps

    [[nodiscard]] bool isFileSelected(uint64_t id) const noexcept {
        if (id == 0) return false;
        if (!selectedFileIds.empty()) {
            return std::find(selectedFileIds.begin(), selectedFileIds.end(), id) != selectedFileIds.end();
        }
        return selectedFileId == id;
    }

    [[nodiscard]] bool isNoop() const {
        if (mode == Mode::TrackLog) return trackFile.empty();
        if (mode == Mode::Manual) return !manualPosition.isValid();
        return mode == Mode::None;
    }
};
