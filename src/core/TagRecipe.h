#pragma once
#include <QDateTime>
#include <QStringList>
#include "CoreLibExport.h"
#include "core/MediaFile.h"
#include "geo/GeoPoint.h"
#include "geo/GeoTagRecipe.h"
#include "exiftool/ExifToolCommand.h"

// Turns "this file should say this time" into ExifTool arguments.
//
// The invariant lives here: every date tag a file has is written in one pass
// from one value. Writing them independently is how the source video ended up
// with QuickTime:ModifyDate three hours out of step with its own CreateDate.
// See CLAUDE.md.
class CORELIB_EXPORT TagRecipe {
public:
    struct Options {
        // Treat QuickTime dates as UTC (-api QuickTimeUTC=1). On by default
        // because that is what the format specifies; the user types local time
        // and ExifTool stores UTC in mvhd/tkhd/mdhd while XMP and UserData keep
        // local. Turning it off writes the typed value literally.
        bool quickTimeUtc = true;

        bool setFileModified = false;
        bool setFileCreated = false;

        // -P. Keeps the filesystem modification date the write would otherwise
        // bump. Ignored when setFileModified is on, since they contradict.
        bool preserveFileModified = false;

        // -overwrite_original_in_place instead of -overwrite_original: slower,
        // but keeps ACLs and alternate data streams.
        bool overwriteInPlace = false;

        // Empty writes in place. Otherwise ExifTool copies and edits in one
        // pass via -o, which for a multi-gigabyte video is half the I/O of
        // copying first and rewriting after.
        QString destinationDirectory;

        // Empty leaves names alone. This is the mask verbatim - ExifTool's -d
        // format - not a pre-substituted string; see RenameMask.
        QString renameMask;

        // Which tag the name is derived from. When a date is being written this
        // is CreateDate, so the new value is used. For a rename with no date
        // change it is whatever tag the grid read the displayed date from, so
        // the preview and the result cannot disagree.
        QString renameSourceTag;

        // Geolocation. Composed into the same command as the dates and the
        // rename: three separate passes would rewrite a multi-gigabyte video
        // three times.
        //
        // geoPosition is per file - the one GeoResolver computed for the
        // preview - so the model sets it on a copy of these options, the same
        // way it does for renameSourceTag.
        QString geoTrackFile;
        GeoPoint geoPosition;
        int geoMaxInterpolationSecs = 1800;
        int geoMaxExtrapolationSecs = 1800;
    };

    // The command that writes `when` into `file`. An invalid `when` yields an
    // empty command, which the runner skips.
    static ExifToolCommand forFile(const MediaFile& file, const QDateTime& when,
                                   const Options& options);

    // Exposed so tests can assert the sets directly rather than by inspecting a
    // built command.
    static QStringList photoDateTags();
    static QStringList videoDateTags();

    // ExifTool's date format, in local time and without an offset suffix.
    static QString formatDateTime(const QDateTime& when);
};
