#pragma once
#include <QString>
#include <QStringList>
#include "GeoLibExport.h"
#include "exiftool/ExifToolCommand.h"
#include "geo/GeoPoint.h"

// Turns "this file was here" into ExifTool arguments.
//
// Takes a path and a flag rather than a MediaFile: GeoLib sits *below* CoreLib
// so that MediaFile can carry a GeoPoint without the two libraries depending on
// each other. See CLAUDE.md.
//
// The invariant about video atoms lives here.
class GEOLIB_EXPORT GeoTagRecipe {
public:
    struct Options {
        // Passed to -geotag. May be a real track log or one SyntheticGpxWriter
        // produced from neighbouring files - ExifTool cannot tell the difference,
        // which is the point.
        QString trackFile;

        bool quickTimeUtc = true;
        int maxInterpolationSecs = 1800;
        int maxExtrapolationSecs = 1800;

        bool overwriteInPlace = false;
        QString destinationDirectory;
    };

    // `resolved` is the position computed for the preview. It is required for
    // video - see videoGpsTags() - and unused for photos, where -geotag does the
    // whole job. An invalid position on a video means only the tags -geotag
    // writes by itself will be set, and the UI has to say so.
    static ExifToolCommand forFile(const QString& path, bool isVideo,
                                   const GeoPoint& resolved, const Options& options);

    // Adds only the geo arguments to a command someone else is building, so a
    // file that is also being re-dated or renamed is rewritten once rather than
    // once per kind of change. Returns false when there is nothing to add.
    static bool appendTo(ExifToolCommand& command, bool isVideo,
                         const GeoPoint& resolved, const Options& options);

    // The QuickTime atoms written explicitly, on top of what -geotag does.
    //
    // -geotag alone lands in ItemList (moov/udta/meta/ilst/©xyz), while the
    // cameras in the target library write UserData (moov/udta/©xyz). Different
    // places. Since the requirement is that Google Photos, Samsung Gallery and
    // Windows Photos all read the result, every one is written.
    //
    // `includeItemList` is for the paths where **no -geotag runs at all** - a
    // position interpolated from neighbours, or dropped on the map - because
    // then nothing else writes ItemList and the file would carry two atoms of
    // the three. With a track it stays off, so -geotag's own value survives:
    // that one carries altitude, and a plain assignment cannot (see
    // formatCoordinates).
    static QStringList videoGpsTags(bool includeItemList = false);

    // ExifTool's ISO-6709 conversion takes "lat lon" or "lat lon alt" in decimal
    // degrees; it does the formatting, we never build the string by hand.
    static QString formatCoordinates(const GeoPoint& point);
};
