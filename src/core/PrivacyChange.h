#pragma once
#include "CoreLibExport.h"

// What the user asked to have removed.
//
// Deletions are emitted **before** every write in the same command, because
// ExifTool applies assignments in the order it is given them: measured on
// 13.59, `-Copyright=kept -all=` leaves nothing behind, while
// `-all= -Copyright=kept` keeps the copyright. Getting that backwards would
// silently discard everything the Metadata section had just been told to
// write. TagRecipe owns the ordering; nothing else may append deletions.
struct CORELIB_EXPORT PrivacyChange {
    // -all=. Removes EXIF, IPTC, XMP and the QuickTime metadata atoms.
    //
    // It does **not** remove a video's dates: mvhd/tkhd/mdhd are structure
    // rather than metadata, so QuickTime:CreateDate survives (measured). On a
    // photo the dates do go, which is what keepDates is for.
    bool stripAll = false;

    // Make, Model, serial numbers, lens and the software that wrote the file.
    // What identifies the device rather than the picture.
    bool stripCameraIdentity = false;

    // Every place a position hides. `-gps:all=` alone is not enough: it leaves
    // XMP-exif behind on a photo, and on a video it does nothing whatsoever -
    // 0 files updated, all three atoms intact. Both measured.
    bool stripGps = false;

    // Re-writes the file's own capture time after a strip, so "remove
    // everything" does not also mean "forget when this was taken". Costs
    // nothing: the date is already read, and the write goes in the same
    // command, after the deletion. Ignored when the Date section is already
    // writing a date - that value wins.
    bool keepDates = true;

    bool isNoop() const {
        return !stripAll && !stripCameraIdentity && !stripGps;
    }
};
