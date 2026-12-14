#pragma once

#include "common/DateTime.h"
#include "core/CoreLibExport.h"

struct CORELIB_EXPORT DateChange {
    enum class Mode {
        None,
        Shift,         // add/subtract days, hours, minutes, seconds
        Absolute,      // set date and/or time directly
        FromFilename,  // extract the timestamp from each file's own name
    };

    Mode mode = Mode::None;

    // Mode::Shift
    int days = 0;
    int hours = 0;
    int minutes = 0;
    int seconds = 0;

    // Mode::Absolute
    ege::Date date;
    ege::Time time;
    bool applyDate = true;
    bool applyTime = true;

    // Mode::FromFilename: optional fallback time when filename only contains a date
    bool useFilenameFallbackTime = false;
    ege::Time filenameFallbackTime{12, 0, 0};

    // Spread files sharing one timestamp into a sequence (+N seconds per file)
    int incrementSeconds = 0;

    // Also update filesystem timestamps
    bool setFileModified = false;
    bool setFileCreated = false;

    [[nodiscard]] bool hasShift() const {
        return days != 0 || hours != 0 || minutes != 0 || seconds != 0;
    }
    [[nodiscard]] bool isRelative() const { return mode == Mode::Shift; }
    [[nodiscard]] bool isNoop() const;

    [[nodiscard]] ege::DateTime shifted(const ege::DateTime& from) const;
};
