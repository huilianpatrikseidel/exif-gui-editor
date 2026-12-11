#pragma once

#include <string>
#include <vector>

#include "exiftool/ExifToolCommand.h"
#include "geo/GeoLibExport.h"
#include "geo/GeoPoint.h"

// Builds the ExifTool arguments that write a location into a photo or video.
//
// Invariant: Videos write 3 atoms (UserData:GPSCoordinates, Keys:GPSCoordinates,
// and ItemList:GPSCoordinates when no -geotag runs); formatCoordinates() emits
// 2 values (lat lon), NEVER altitude.
class GEOLIB_EXPORT GeoTagRecipe {
public:
    struct Options {
        std::string trackFile;
        bool quickTimeUtc = true;
        int maxInterpolationSecs = 1800;
        int maxExtrapolationSecs = 1800;

        // Used only by forFile() when building a standalone command.
        std::string destinationDirectory;
        bool overwriteInPlace = true;
    };

    static bool appendTo(ExifToolCommand& command, bool isVideo,
                         const GeoPoint& resolved, const Options& options);

    static ExifToolCommand forFile(const std::string& path, bool isVideo,
                                   const GeoPoint& resolved, const Options& options);

    static std::vector<std::string> videoGpsTags(bool includeItemList = false);
    static std::string formatCoordinates(const GeoPoint& point);
};
