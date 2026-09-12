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


// --- descriptive fields ------------------------------------------------------
//
// Every list below was measured against ExifTool 13.59 by writing the tag to a
// real file of that kind and reading it back. The video groups are the reason
// this is split: Keywords exists in Keys and QuickTime but *not* in UserData or
// ItemList, and asking for one that does not exist is a severe warning that
// fails the whole file.

QStringList TagRecipe::copyrightTags(bool isVideo) {
    if (isVideo) {
        return {"UserData:Copyright", "Keys:Copyright", "ItemList:Copyright",
                "XMP-dc:Rights"};
    }
    return {"EXIF:Copyright", "XMP-dc:Rights", "IPTC:CopyrightNotice"};
}

QStringList TagRecipe::creatorTags(bool isVideo) {
    if (isVideo) {
        return {"UserData:Artist", "Keys:Artist", "ItemList:Artist", "XMP-dc:Creator"};
    }
    return {"EXIF:Artist", "XMP-dc:Creator", "IPTC:By-line"};
}

QStringList TagRecipe::creditTags(bool isVideo) {
    // No QuickTime equivalent worth the risk; XMP travels with the file and is
    // what cataloguing software reads anyway.
    if (isVideo) return {"XMP-photoshop:Credit"};
    return {"IPTC:Credit", "XMP-photoshop:Credit"};
}

QStringList TagRecipe::captionTags(bool isVideo) {
    if (isVideo) {
        return {"UserData:Description", "Keys:Description", "ItemList:Description",
                "XMP-dc:Description"};
    }
    return {"EXIF:ImageDescription", "XMP-dc:Description", "IPTC:Caption-Abstract"};
}

QStringList TagRecipe::keywordTags(bool isVideo) {
    // Keys only. UserData:Keywords and ItemList:Keywords do not exist, and
    // naming either one costs the file - measured.
    if (isVideo) return {"Keys:Keywords", "XMP-dc:Subject"};
    return {"IPTC:Keywords", "XMP-dc:Subject"};
}

QStringList TagRecipe::cameraIdentityTags(bool isVideo) {
    // Every entry below was checked by deleting it on its own from a real file
    // of that kind. Five plausible-looking names did not survive that check -
    // EXIF:BodySerialNumber, EXIF:CameraOwnerName, ItemList:Make,
    // ItemList:Model and UserData:Software - and each would have failed the
    // whole file, because "doesn't exist or isn't writable" carries no [minor]
    // prefix. Do not add to this list from memory.
    if (isVideo) {
        return {"UserData:Make", "UserData:Model",
                "Keys:Make", "Keys:Model", "Keys:Software",
                "QuickTime:Software",
                "XMP:Make", "XMP:Model", "XMP:SerialNumber"};
    }
    return {
        "EXIF:Make", "EXIF:Model",
        // The serials are what still tie a set of photos to one physical body
        // and lens after the make and model are gone.
        "EXIF:SerialNumber", "EXIF:CameraSerialNumber", "EXIF:LensSerialNumber",
        "EXIF:LensModel", "EXIF:LensInfo", "EXIF:LensMake",
        "EXIF:Software", "EXIF:HostComputer",
        "XMP:Make", "XMP:Model", "XMP:Lens",
        "XMP:SerialNumber", "XMP:CameraSerialNumber", "XMP:LensSerialNumber",
        "XMP:CreatorTool",
        // Maker notes carry the body serial and shutter count on their own, in
        // a vendor block nothing above touches.
        "MakerNotes:all",
    };
}

QStringList TagRecipe::gpsRemovalArguments(bool isVideo) {
    if (isVideo) {
        // -gps:all= updates nothing here: measured, 0 files updated with all
        // three atoms still in place. Each group has to be named.
        //
        // GPSCoordinates and nothing else. `UserData:GPSLatitude` looks as
        // though it should exist and does not - naming it costs the whole file,
        // because "doesn't exist or isn't writable" carries no [minor] prefix.
        // A removal list is exactly as dangerous as a write list, and has to be
        // measured the same way.
        return {"-UserData:GPSCoordinates=", "-Keys:GPSCoordinates=",
                "-ItemList:GPSCoordinates=", "-XMP:GPS*="};
    }
    // -gps:all= clears the EXIF GPS IFD but leaves XMP-exif untouched, which
    // still carries a full position - measured.
    return {"-gps:all=", "-XMP:GPS*="};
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
    const bool describing = !options.metadata.isNoop();
    const bool stripping = !options.privacy.isNoop();
    const bool copyingTags = !options.copyTagsFromFile.isEmpty();
    if (!when.isValid() && !renaming && !geotagging && !describing && !stripping && !copyingTags) {
        return command;
    }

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

    if (!options.copyTagsFromFile.isEmpty()) {
        command.option("-tagsFromFile", options.copyTagsFromFile)
               .add("-all:all")
               .add("-Orientation#=1");
    }

    if (options.preserveFileModified && !options.setFileModified) {
        command.add("-P");
    }

    const bool isVideo = (file.kind == MediaFile::Kind::Video);
    if (isVideo && options.quickTimeUtc) {
        command.api("QuickTimeUTC", "1");
    }

    // --- deletions first -----------------------------------------------------
    //
    // ExifTool applies assignments in the order it receives them, so anything
    // emitted before a `-all=` is discarded by it. Measured: `-Copyright=kept
    // -all=` leaves nothing, `-all= -Copyright=kept` keeps the copyright. Every
    // write below therefore comes after this block, and nothing may be moved
    // above it. See PrivacyChange.
    if (stripping) {
        if (options.privacy.stripAll) {
            command.add("-all=");
        }
        if (options.privacy.stripCameraIdentity) {
            for (const QString& tag : cameraIdentityTags(isVideo)) {
                command.setTag(tag, QString());
            }
        }
        if (options.privacy.stripGps) {
            command.add(gpsRemovalArguments(isVideo));
        }
    }

    // A strip that removes the dates and puts nothing back leaves a file that
    // no longer knows when it was taken. When the Date section is not already
    // supplying one, the file's own capture time is rewritten here - after the
    // deletion, so it survives.
    QDateTime effective = when;
    if (!effective.isValid() && options.privacy.stripAll && options.privacy.keepDates) {
        effective = file.captureTime;
    }
    const QString effectiveValue =
        effective.isValid() ? formatDateTime(effective) : QString();

    if (effective.isValid()) {
        const QStringList tags = isVideo ? videoDateTags() : photoDateTags();
        for (const QString& tag : tags) {
            command.setTag(tag, effectiveValue);
        }
    }

    // Filesystem stamps take the same value, so a file's own three dates cannot
    // disagree with each other. FileCreateDate is Windows-only and ExifTool
    // simply ignores it elsewhere.
    if (when.isValid()) {
        if (options.setFileModified) command.setTag("FileModifyDate", value);
        if (options.setFileCreated) command.setTag("FileCreateDate", value);
    }

    // --- descriptive fields --------------------------------------------------
    if (describing) {
        const MetadataChange& meta = options.metadata;
        const auto writeAll = [&](const QStringList& tags, const QString& text) {
            if (text.isEmpty()) return;   // empty means "leave alone", never "clear"
            for (const QString& tag : tags) command.setTag(tag, text);
        };
        writeAll(copyrightTags(isVideo), meta.copyright);
        writeAll(creatorTags(isVideo), meta.creator);
        writeAll(creditTags(isVideo), meta.credit);
        writeAll(captionTags(isVideo), meta.caption);

        // One assignment per keyword. Several within a single command build up
        // the list, while the command as a whole replaces whatever the file
        // carried - both measured, and together they are exactly "set the
        // keywords to this".
        if (!meta.keywords.isEmpty()) {
            for (const QString& tag : keywordTags(isVideo)) {
                for (const QString& keyword : meta.keywords) {
                    command.setTag(tag, keyword);
                }
            }
        }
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
