#include "GeoTagRecipe.h"

#include <QDir>

QStringList GeoTagRecipe::videoGpsTags(bool includeItemList) {
    QStringList tags = {
        // moov/udta/©xyz - what the Samsung camera in the target library writes,
        // so the safest bet for whatever reads these files afterwards.
        "UserData:GPSCoordinates",
        // com.apple.quicktime.location.ISO6709 - the Apple variant.
        "Keys:GPSCoordinates",
    };
    // moov/udta/meta/ilst/©xyz. Normally -geotag's job; measured writable by a
    // direct assignment too, which is what the trackless paths need.
    if (includeItemList) tags << "ItemList:GPSCoordinates";
    return tags;
}

QString GeoTagRecipe::formatCoordinates(const GeoPoint& point) {
    if (!point.isValid()) return {};

    // Latitude and longitude only, deliberately.
    //
    // The conversion behind these tags accepts exactly two values and rejects
    // three - measured: "-29.688 -53.808 116" answers
    // "Error converting value for UserData:GPSCoordinates (PrintConvInv)" and
    // writes nothing, at any number of decimal places. ExifTool does store an
    // altitude in this atom, but only through its own internal path when
    // -geotag writes it, not through the one a value assignment goes down.
    //
    // No altitude is lost in practice: a track that carries elevation still gets
    // it written by -geotag, and photos have GPSAltitude of their own.
    return QString("%1 %2")
        .arg(point.latitude, 0, 'f', 9)
        .arg(point.longitude, 0, 'f', 9);
}

ExifToolCommand GeoTagRecipe::forFile(const QString& path, bool isVideo,
                                      const GeoPoint& resolved,
                                      const Options& options) {
    ExifToolCommand command;

    if (options.destinationDirectory.isEmpty()) {
        command.add(options.overwriteInPlace ? "-overwrite_original_in_place"
                                             : "-overwrite_original");
    } else {
        QString destination = QDir::toNativeSeparators(options.destinationDirectory);
        if (!destination.endsWith(QDir::separator())) destination += QDir::separator();
        command.option("-o", destination);
    }

    if (!appendTo(command, isVideo, resolved, options)) return ExifToolCommand();

    command.addFile(path);
    return command;
}

bool GeoTagRecipe::appendTo(ExifToolCommand& command, bool isVideo,
                            const GeoPoint& resolved, const Options& options) {
    const bool hasTrack = !options.trackFile.isEmpty();
    const bool hasPosition = resolved.isValid();
    if (!hasTrack && !hasPosition) return false;

    // Harmless to repeat: the caller may already have set it for the dates, and
    // ExifTool takes the last value for a repeated -api option.
    if (isVideo && options.quickTimeUtc) {
        command.api("QuickTimeUTC", "1");
    }

    if (hasTrack) {
        command.option("-geotag", options.trackFile);
        // Which tag the track is matched against. For video that has to be the
        // QuickTime one, read the same way it is written.
        command.copyTag("Geotime",
                        isVideo ? "QuickTime:CreateDate" : "DateTimeOriginal");
        command.api("GeoMaxIntSecs", QString::number(options.maxInterpolationSecs));
        command.api("GeoMaxExtSecs", QString::number(options.maxExtrapolationSecs));
    }

    // The explicit half. -geotag reaches ItemList and XMP on its own but not
    // UserData or Keys, so those are written from the position already computed
    // for the preview - which also guarantees the two agree.
    //
    // With no track there is no -geotag run, so ItemList joins them or the file
    // ends up with two of the three atoms. That is the interpolate-from-
    // neighbours case and the map-pin case; both reach here with a position and
    // no track.
    if (isVideo && hasPosition) {
        const QString coordinates = formatCoordinates(resolved);
        for (const QString& tag : videoGpsTags(!hasTrack)) {
            command.setTag(tag, coordinates);
        }
    }

    // A photo with a position but no track: write the GPS tags directly rather
    // than inventing a one-point track for it.
    if (!isVideo && !hasTrack && hasPosition) {
        command.setTag("GPSLatitude", QString::number(resolved.latitude, 'f', 9));
        command.setTag("GPSLongitude", QString::number(resolved.longitude, 'f', 9));
        command.setTag("GPSLatitudeRef", resolved.latitude < 0 ? "S" : "N");
        command.setTag("GPSLongitudeRef", resolved.longitude < 0 ? "W" : "E");
        if (resolved.hasAltitude) {
            command.setTag("GPSAltitude", QString::number(resolved.altitude, 'f', 3));
            command.setTag("GPSAltitudeRef", resolved.altitude < 0 ? "1" : "0");
        }
    }

    return true;
}
