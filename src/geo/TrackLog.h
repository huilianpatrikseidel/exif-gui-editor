#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "geo/GeoLibExport.h"
#include "geo/GeoPoint.h"

// Reads a GPS track log into a sorted list of timed positions.
//
// Only GPX is parsed here; ExifTool's -geotag understands a dozen more formats
// (KML, NMEA, TCX, Google Takeout JSON, ...), and those still work when
// writing - they just cannot be previewed in the grid beforehand.
class GEOLIB_EXPORT TrackLog {
public:
    static std::vector<GeoPoint> load(const std::string& path, std::string* error = nullptr);
    static std::vector<GeoPoint> parseGpx(std::string_view xml, std::string* error = nullptr);

    // True for formats load() can parse locally.
    static bool canPreview(const std::string& path);
};
