#include "core/DateChange.h"

bool DateChange::isNoop() const {
    switch (mode) {
        case Mode::None:
            return true;
        case Mode::Shift:
            return !hasShift() && incrementSeconds == 0;
        case Mode::Absolute:
            if (!applyDate && !applyTime) return true;
            if (applyDate && !date.isValid()) return true;
            if (applyTime && !time.isValid()) return true;
            return false;
        case Mode::FromFilename:
            return false;
    }
    return true;
}

ege::DateTime DateChange::shifted(const ege::DateTime& from) const {
    if (!from.isValid()) return {};

    // Days are applied as calendar days so the wall-clock time survives a
    // daylight-saving transition; the rest is plain duration.
    ege::DateTime result = from.addDays(days);
    result = result.addSecs(static_cast<int64_t>(hours) * 3600 +
                            static_cast<int64_t>(minutes) * 60 + seconds);
    return result;
}
