#include "DateChange.h"

bool DateChange::isNoop() const {
    if (setFileModified || setFileCreated) return false;

    switch (mode) {
        case Mode::None:
            return true;
        case Mode::Shift:
            // A zero offset with a per-file increment still changes things.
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

QDateTime DateChange::shifted(const QDateTime& from) const {
    if (!from.isValid()) return {};

    // Days are applied as calendar days so the wall-clock time survives a
    // daylight-saving transition; the rest is plain duration.
    QDateTime result = from.addDays(days);
    result = result.addSecs(static_cast<qint64>(hours) * 3600 +
                            static_cast<qint64>(minutes) * 60 + seconds);
    return result;
}
