#include "core/TagRecipe.h"

#include "common/Utf8.h"
#include "geo/GeoTagRecipe.h"

std::vector<std::string> TagRecipe::photoDateTags() {
    return {
        "EXIF:DateTimeOriginal",
        "EXIF:CreateDate",
        "EXIF:ModifyDate",
        "XMP:DateTimeOriginal",
        "XMP:CreateDate",
        "XMP:ModifyDate",
        "XMP-photoshop:DateCreated",
    };
}

std::vector<std::string> TagRecipe::videoDateTags() {
    return {
        "QuickTime:CreateDate",
        "QuickTime:ModifyDate",
        "QuickTime:TrackCreateDate",
        "QuickTime:TrackModifyDate",
        "QuickTime:MediaCreateDate",
        "QuickTime:MediaModifyDate",
        "UserData:DateTimeOriginal",
        "Keys:CreationDate",
        "XMP:CreateDate",
        "XMP:ModifyDate",
        "XMP:DateTimeOriginal",
    };
}

std::vector<std::string> TagRecipe::copyrightTags(bool isVideo) {
    if (isVideo) {
        return {"UserData:Copyright", "Keys:Copyright", "ItemList:Copyright",
                "XMP-dc:Rights"};
    }
    return {"EXIF:Copyright", "XMP-dc:Rights", "IPTC:CopyrightNotice"};
}

std::vector<std::string> TagRecipe::creatorTags(bool isVideo) {
    if (isVideo) {
        return {"UserData:Artist", "Keys:Artist", "ItemList:Artist", "XMP-dc:Creator"};
    }
    return {"EXIF:Artist", "XMP-dc:Creator", "IPTC:By-line"};
}

std::vector<std::string> TagRecipe::creditTags(bool isVideo) {
    if (isVideo) return {"XMP-photoshop:Credit"};
    return {"IPTC:Credit", "XMP-photoshop:Credit"};
}

std::vector<std::string> TagRecipe::captionTags(bool isVideo) {
    if (isVideo) {
        return {"UserData:Description", "Keys:Description", "ItemList:Description",
                "XMP-dc:Description"};
    }
    return {"EXIF:ImageDescription", "XMP-dc:Description", "IPTC:Caption-Abstract"};
}

std::vector<std::string> TagRecipe::keywordTags(bool isVideo) {
    if (isVideo) return {"Keys:Keywords", "XMP-dc:Subject"};
    return {"IPTC:Keywords", "XMP-dc:Subject"};
}

std::vector<std::string> TagRecipe::timeZoneOffsetTags(bool isVideo) {
    if (isVideo) return {};
    return {"EXIF:OffsetTimeOriginal", "EXIF:OffsetTimeDigitized", "EXIF:OffsetTime"};
}

std::vector<std::string> TagRecipe::cameraIdentityTags(bool isVideo) {
    if (isVideo) {
        return {"UserData:Make", "UserData:Model",
                "Keys:Make", "Keys:Model", "Keys:Software",
                "QuickTime:Software",
                "XMP:Make", "XMP:Model", "XMP:SerialNumber"};
    }
    return {
        "EXIF:Make", "EXIF:Model",
        "EXIF:SerialNumber", "EXIF:CameraSerialNumber", "EXIF:LensSerialNumber",
        "EXIF:LensModel", "EXIF:LensInfo", "EXIF:LensMake",
        "EXIF:Software", "EXIF:HostComputer",
        "XMP:Make", "XMP:Model", "XMP:Lens",
        "XMP:SerialNumber", "XMP:CameraSerialNumber", "XMP:LensSerialNumber",
        "XMP:CreatorTool",
        "MakerNotes:all",
    };
}

std::vector<std::string> TagRecipe::gpsRemovalArguments(bool isVideo) {
    if (isVideo) {
        return {"-UserData:GPSCoordinates=", "-Keys:GPSCoordinates=",
                "-ItemList:GPSCoordinates=", "-XMP:GPS*="};
    }
    return {"-gps:all=", "-XMP:GPS*="};
}

std::string TagRecipe::formatDateTime(const ege::DateTime& when) {
    return when.toExifString();
}

ExifToolCommand TagRecipe::forFile(const MediaFile& file, const ege::DateTime& when,
                                   const Options& options) {
    ExifToolCommand command;
    if (!file.isWritable() && !options.writeToSidecar) return command;
    if (file.kind == MediaFile::Kind::Unknown) return command;

    const bool renaming =
        !options.renameMask.empty() && !options.renameSourceTag.empty();
    const bool geotagging =
        !options.geoTrackFile.empty() || options.geoPosition.isValid();
    const bool describing = !options.metadata.isNoop();
    const bool stripping = !options.privacy.isNoop();
    const bool copyingTags = !options.copyTagsFromFile.empty();
    if (!when.isValid() && !renaming && !geotagging && !describing && !stripping && !copyingTags) {
        return command;
    }

    const std::string value = when.isValid() ? formatDateTime(when) : std::string{};

    // Non-destructive write mode to .xmp sidecar
    if (options.writeToSidecar) {
        std::string existingSidecar;
        if (file.hasSidecar && !file.sidecarPath.empty() && ege::fileExists(file.sidecarPath)) {
            existingSidecar = file.sidecarPath;
        } else if (ege::fileExists(file.path + ".xmp")) {
            existingSidecar = file.path + ".xmp";
        } else {
            const std::string classic = ege::joinPath(
                ege::parentDirOf(file.path),
                ege::completeBaseNameOf(file.path) + ".xmp");
            if (ege::fileExists(classic)) {
                existingSidecar = classic;
            }
        }

        command.add(options.overwriteInPlace ? "-overwrite_original_in_place"
                                             : "-overwrite_original");

        if (existingSidecar.empty()) {
            command.option("-tagsFromFile", file.path);
            command.option("-srcfile", "%d%f.xmp");
        }

        if (options.preserveFileModified && !options.setFileModified) {
            command.add("-P");
        }

        const bool isVideo = (file.kind == MediaFile::Kind::Video);
        if (stripping) {
            if (options.privacy.stripAll) {
                command.add("-all=");
            }
            if (options.privacy.stripCameraIdentity) {
                for (const std::string& tag : cameraIdentityTags(isVideo)) {
                    command.setTag(tag, "");
                }
            }
            if (options.privacy.stripGps) {
                command.add(gpsRemovalArguments(isVideo));
            }
        }

        ege::DateTime effective = when;
        if (!effective.isValid() && options.privacy.stripAll && options.privacy.keepDates) {
            effective = file.captureTime;
        }
        const std::string effectiveValue =
            effective.isValid() ? formatDateTime(effective) : std::string{};

        if (effective.isValid()) {
            command.setTag("XMP:DateTimeOriginal", effectiveValue);
            command.setTag("XMP:CreateDate", effectiveValue);
            command.setTag("XMP:ModifyDate", effectiveValue);
        }

        if (when.isValid()) {
            if (options.setFileModified) command.setTag("FileModifyDate", value);
            if (options.setFileCreated) command.setTag("FileCreateDate", value);
        }

        if (describing) {
            const MetadataChange& meta = options.metadata;
            if (!meta.copyright.empty()) command.setTag("XMP-dc:Rights", meta.copyright);
            if (!meta.creator.empty()) command.setTag("XMP-dc:Creator", meta.creator);
            if (!meta.credit.empty()) command.setTag("XMP-photoshop:Credit", meta.credit);
            if (!meta.caption.empty()) command.setTag("XMP-dc:Description", meta.caption);
            for (const std::string& keyword : meta.keywords) {
                command.setTag("XMP-dc:Subject", keyword);
            }
            const std::string tz = MetadataChange::normalizeTimeZoneOffset(meta.timeZoneOffset);
            if (!tz.empty()) {
                command.setTag("XMP-exif:OffsetTimeOriginal", tz);
                command.setTag("XMP-exif:OffsetTimeDigitized", tz);
            }
            if (!isVideo && meta.hasValidOrientation()) {
                command.add("-XMP-tiff:Orientation#=" + std::to_string(meta.exifOrientation));
            }
        }

        if (geotagging) {
            GeoTagRecipe::Options geo;
            geo.trackFile = options.geoTrackFile;
            geo.quickTimeUtc = options.quickTimeUtc;
            geo.maxInterpolationSecs = options.geoMaxInterpolationSecs;
            geo.maxExtrapolationSecs = options.geoMaxExtrapolationSecs;
            GeoTagRecipe::appendTo(command, false, options.geoPosition, geo);
        }

        command.addFile(!existingSidecar.empty() ? existingSidecar : file.path);
        return command;
    }

    if (options.destinationDirectory.empty()) {
        command.add(options.overwriteInPlace ? "-overwrite_original_in_place"
                                             : "-overwrite_original");
    } else {
        std::string destination = ege::toNativeSeparators(options.destinationDirectory);
#if defined(_WIN32)
        constexpr char kSep = '\\';
#else
        constexpr char kSep = '/';
#endif
        if (!destination.empty() && destination.back() != kSep) destination.push_back(kSep);
        command.option("-o", destination);
    }

    if (!options.copyTagsFromFile.empty()) {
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

    // Deletions FIRST (CONTRIBUTING.md invariant #8).
    if (stripping) {
        if (options.privacy.stripAll) {
            command.add("-all=");
        }
        if (options.privacy.stripCameraIdentity) {
            for (const std::string& tag : cameraIdentityTags(isVideo)) {
                command.setTag(tag, "");
            }
        }
        if (options.privacy.stripGps) {
            command.add(gpsRemovalArguments(isVideo));
        }
    }

    ege::DateTime effective = when;
    if (!effective.isValid() && options.privacy.stripAll && options.privacy.keepDates) {
        effective = file.captureTime;
    }
    const std::string effectiveValue =
        effective.isValid() ? formatDateTime(effective) : std::string{};

    if (effective.isValid()) {
        const auto tags = isVideo ? videoDateTags() : photoDateTags();
        for (const std::string& tag : tags) {
            command.setTag(tag, effectiveValue);
        }
    }

    if (when.isValid()) {
        if (options.setFileModified) command.setTag("FileModifyDate", value);
        if (options.setFileCreated) command.setTag("FileCreateDate", value);
    }

    if (describing) {
        const MetadataChange& meta = options.metadata;
        const auto writeAll = [&](const std::vector<std::string>& tags, const std::string& text) {
            if (text.empty()) return;
            for (const std::string& tag : tags) command.setTag(tag, text);
        };
        writeAll(copyrightTags(isVideo), meta.copyright);
        writeAll(creatorTags(isVideo), meta.creator);
        writeAll(creditTags(isVideo), meta.credit);
        writeAll(captionTags(isVideo), meta.caption);

        if (!meta.keywords.empty()) {
            for (const std::string& tag : keywordTags(isVideo)) {
                for (const std::string& keyword : meta.keywords) {
                    command.setTag(tag, keyword);
                }
            }
        }
        const std::string tz = MetadataChange::normalizeTimeZoneOffset(meta.timeZoneOffset);
        if (!tz.empty()) {
            writeAll(timeZoneOffsetTags(isVideo), tz);
        }
        if (!isVideo && meta.hasValidOrientation()) {
            command.add("-Orientation#=" + std::to_string(meta.exifOrientation));
        }
    }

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
        GeoTagRecipe::appendTo(command, isVideo, options.geoPosition, geo);
    }

    command.addFile(file.path);
    return command;
}
