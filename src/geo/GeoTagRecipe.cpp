#include "geo/GeoTagRecipe.h"

#include "common/Utf8.h"

std::vector<std::string> GeoTagRecipe::videoGpsTags(bool includeItemList) {
    std::vector<std::string> tags = {
        "UserData:GPSCoordinates",
        "Keys:GPSCoordinates",
    };
    if (includeItemList) tags.push_back("ItemList:GPSCoordinates");
    return tags;
}

std::string GeoTagRecipe::formatCoordinates(const GeoPoint& point) {
    if (!point.isValid()) return {};
    // Latitude and longitude only (2 values, NEVER altitude — CONTRIBUTING.md invariant #3).
    return ege::formatDouble(point.latitude, 9) + " " +
           ege::formatDouble(point.longitude, 9);
}

ExifToolCommand GeoTagRecipe::forFile(const std::string& path, bool isVideo,
                                      const GeoPoint& resolved,
                                      const Options& options) {
    ExifToolCommand command;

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

    if (!appendTo(command, isVideo, resolved, options)) return ExifToolCommand();

    command.addFile(path);
    return command;
}

bool GeoTagRecipe::appendTo(ExifToolCommand& command, bool isVideo,
                            const GeoPoint& resolved, const Options& options) {
    const bool hasTrack = !options.trackFile.empty();
    const bool hasPosition = resolved.isValid();
    if (!hasTrack && !hasPosition) return false;

    if (isVideo && options.quickTimeUtc) {
        command.api("QuickTimeUTC", "1");
    }

    if (hasTrack) {
        command.option("-geotag", options.trackFile);
        command.copyTag("Geotime",
                        isVideo ? "QuickTime:CreateDate" : "DateTimeOriginal");
        command.api("GeoMaxIntSecs", std::to_string(options.maxInterpolationSecs));
        command.api("GeoMaxExtSecs", std::to_string(options.maxExtrapolationSecs));
    }

    if (isVideo && hasPosition) {
        const std::string coordinates = formatCoordinates(resolved);
        for (const std::string& tag : videoGpsTags(!hasTrack)) {
            command.setTag(tag, coordinates);
        }
    }

    if (!isVideo && !hasTrack && hasPosition) {
        command.setTag("GPSLatitude", ege::formatDouble(resolved.latitude, 9));
        command.setTag("GPSLongitude", ege::formatDouble(resolved.longitude, 9));
        command.setTag("GPSLatitudeRef", resolved.latitude < 0 ? "S" : "N");
        command.setTag("GPSLongitudeRef", resolved.longitude < 0 ? "W" : "E");
        if (resolved.hasAltitude) {
            command.setTag("GPSAltitude", ege::formatDouble(resolved.altitude, 3));
            command.setTag("GPSAltitudeRef", resolved.altitude < 0 ? "1" : "0");
        }
    }

    return true;
}
