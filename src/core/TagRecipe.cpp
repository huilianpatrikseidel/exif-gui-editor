#include "TagRecipe.h"

#include <QDir>

QStringList TagRecipe::photoDateTags() {
    return {
        // The EXIF trio. Spelled out rather than using the AllDates shortcut so
        // the group is explicit and the set is visible at a glance.
        "EXIF:DateTimeOriginal",
        "EXIF:CreateDate",
        "EXIF:ModifyDate",

        // XMP is what Adobe and most cataloguing software read.
        "XMP:DateTimeOriginal",
        "XMP:CreateDate",
        "XMP:ModifyDate",
        "XMP-photoshop:DateCreated",
    };
}

QStringList TagRecipe::videoDateTags() {
    return {
        // mvhd. UTC per the specification.
        "QuickTime:CreateDate",
        "QuickTime:ModifyDate",
        // tkhd and mdhd, for every track.
        "QuickTime:TrackCreateDate",
        "QuickTime:TrackModifyDate",
        "QuickTime:MediaCreateDate",
        "QuickTime:MediaModifyDate",

        // Local time with an explicit offset; what Android writes.
        "UserData:DateTimeOriginal",

        // com.apple.quicktime.creationdate - what Apple Photos reads, and Google
        // Photos honours it too. Verified to write without warnings on a plain
        // Android MP4, which matters because a warning now fails the whole file.
        "Keys:CreationDate",

        "XMP:CreateDate",
        "XMP:ModifyDate",
        "XMP:DateTimeOriginal",
    };
}

QString TagRecipe::formatDateTime(const QDateTime& when) {
    // Local time, no offset suffix. With QuickTimeUTC set, ExifTool converts to
    // UTC for the QuickTime atoms and leaves XMP and UserData local - which is
    // exactly the split the format calls for.
    return when.toLocalTime().toString("yyyy:MM:dd HH:mm:ss");
}

ExifToolCommand TagRecipe::forFile(const MediaFile& file, const QDateTime& when,
                                   const Options& options) {
    ExifToolCommand command;
    if (!file.isWritable()) return command;
    // A rename with no date change is still work worth doing; a command with
    // neither is not.
    const bool renaming =
        !options.renameMask.isEmpty() && !options.renameSourceTag.isEmpty();
    const bool geotagging =
        !options.geoTrackFile.isEmpty() || options.geoPosition.isValid();
    if (!when.isValid() && !renaming && !geotagging) return command;

    const QString value = when.isValid() ? formatDateTime(when) : QString();

    if (options.destinationDirectory.isEmpty()) {
        command.add(options.overwriteInPlace ? "-overwrite_original_in_place"
                                             : "-overwrite_original");
    } else {
        // A trailing separator makes ExifTool keep the original file name.
        QString destination = QDir::toNativeSeparators(options.destinationDirectory);
        if (!destination.endsWith(QDir::separator())) destination += QDir::separator();
        command.option("-o", destination);
    }

    if (options.preserveFileModified && !options.setFileModified) {
        command.add("-P");
    }

    const bool isVideo = (file.kind == MediaFile::Kind::Video);
    if (isVideo && options.quickTimeUtc) {
        command.api("QuickTimeUTC", "1");
    }

    if (when.isValid()) {
        const QStringList tags = isVideo ? videoDateTags() : photoDateTags();
        for (const QString& tag : tags) {
            command.setTag(tag, value);
        }
    }

    // Filesystem stamps take the same value, so a file's own three dates cannot
    // disagree with each other. FileCreateDate is Windows-only and ExifTool
    // simply ignores it elsewhere.
    if (when.isValid()) {
        if (options.setFileModified) command.setTag("FileModifyDate", value);
        if (options.setFileCreated) command.setTag("FileCreateDate", value);
    }

    // Renaming rides along with the tag writes rather than being a second pass:
    // one rewrite of a multi-gigabyte file is enough. A rename on its own does
    // not rewrite the file at all - ExifTool just moves it.
    if (renaming) {
        command.option("-d", options.renameMask);
        command.copyTag("FileName", options.renameSourceTag);
    }

    if (geotagging) {
        GeoTagRecipe::Options geo;
        geo.trackFile = options.geoTrackFile;
        geo.quickTimeUtc = options.quickTimeUtc;
        geo.maxInterpolationSecs = options.geoMaxInterpolationSecs;
        geo.maxExtrapolationSecs = options.geoMaxExtrapolationSecs;
        // The output mode was already decided above; appendTo adds only the geo
        // arguments so it cannot contradict it.
        GeoTagRecipe::appendTo(command, file.kind == MediaFile::Kind::Video,
                               options.geoPosition, geo);
    }

    command.addFile(file.path);
    return command;
}
