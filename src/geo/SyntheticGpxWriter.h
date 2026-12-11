#pragma once

#include <string>
#include <vector>

#include "geo/GeoLibExport.h"
#include "geo/GeoPoint.h"

// Turns a set of timed positions (typically the files in a batch that already
// carry GPS) into a temporary GPX 1.1 file that ExifTool's -geotag can read.
class GEOLIB_EXPORT SyntheticGpxWriter {
public:
    static std::string build(const std::vector<GeoPoint>& anchors);

    // Writes build() to a temporary file and returns its path. Caller removes it.
    static std::string writeTemporary(const std::vector<GeoPoint>& anchors,
                                      std::string* error = nullptr);

    static int usableAnchorCount(const std::vector<GeoPoint>& anchors);
};
