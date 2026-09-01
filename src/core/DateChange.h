#pragma once
#include <QDate>
#include <QDateTime>
#include <QTime>
#include "CoreLibExport.h"

// What the user asked for in the Date and time section.
//
// Purely a description of intent - it names no files and touches nothing.
// DatePlanner turns it into a target time per file, and TagRecipe turns that
// into ExifTool arguments. Keeping the three apart is what makes the preview in
// the grid exactly the thing that will be written.
struct CORELIB_EXPORT DateChange {
    enum class Mode {
        None,          // leave capture times alone
        Shift,         // move by an offset, keeping each file's own time
        Absolute,      // set every file to the same date and/or time
        FromFilename,  // read it out of the name
    };

    Mode mode = Mode::None;

    // --- Shift ---------------------------------------------------------------
    // Kept as separate fields rather than one total, because a day is a calendar
    // day: adding 86400 seconds across a daylight-saving boundary is not the
    // same as adding one day, and the user means the latter.
    int days = 0;
    int hours = 0;
    int minutes = 0;
    int seconds = 0;

    // --- Absolute ------------------------------------------------------------
    QDate date;
    QTime time;
    // The original tool has a checkbox on each half, so "set the time but keep
    // the date" is expressible. Whichever is unchecked keeps the file's value.
    bool applyDate = true;
    bool applyTime = true;

    // Added per file, in grid order. What makes a burst of photos that all
    // carry the same second land in a stable, meaningful sequence.
    int incrementSeconds = 0;

    // --- Filesystem timestamps ----------------------------------------------
    // Both driven from the resulting capture time, not from each other.
    bool setFileModified = false;
    bool setFileCreated = false;

    // True when applying this would change nothing.
    bool isNoop() const;

    // Whether applying this twice differs from applying it once.
    //
    // Only Shift is relative: it reads each file's current time and moves it, so
    // a second export compounds. Absolute and FromFilename both compute a target
    // that does not depend on what is already stored, so re-running them
    // produces the identical value - DatePlanner then reports willChange false
    // and the Export button disables itself with no special handling.
    //
    // This is the whole difference between a warning that is necessary and one
    // that would be noise.
    bool isRelative() const { return mode == Mode::Shift; }

    // The offset as a single duration. Only meaningful for Mode::Shift.
    bool hasShift() const { return days || hours || minutes || seconds; }

    // Applies the shift to a time. Calendar days first, then the clock parts.
    QDateTime shifted(const QDateTime& from) const;
};
