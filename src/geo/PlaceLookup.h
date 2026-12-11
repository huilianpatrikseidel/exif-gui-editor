#pragma once

#include <string>
#include <unordered_map>
#include <vector>

#include "geo/GeoLibExport.h"
#include "geo/GeoPlace.h"
#include "geo/GeoPoint.h"

class ExifToolSession;

// Reverse geocoding through ExifTool's built-in Geolocation database.
//
// Offline, zero network traffic, and already ships inside the vendored
// exiftool.exe.
class GEOLIB_EXPORT PlaceLookup {
public:
    explicit PlaceLookup(ExifToolSession* session);

    void setMaxDistanceKm(int km);
    [[nodiscard]] int maxDistanceKm() const { return m_maxDistanceKm; }

    // One coordinate. Cached by rounded position, so a thousand photos in the
    // same neighbourhood hit ExifTool once.
    GeoPlace resolve(const GeoPoint& point);

    // Batch lookup; returns a map keyed by cacheKey(point).
    std::unordered_map<std::string, GeoPlace> resolveAll(const std::vector<GeoPoint>& points);

    void clearCache();

    // Pure helpers, exposed for tests.
    static std::string cacheKey(const GeoPoint& point);
    static GeoPlace parseLine(const std::string& line);
    static std::string printFormat();

private:
    ExifToolSession* m_session = nullptr;
    int m_maxDistanceKm = 50;
    std::unordered_map<std::string, GeoPlace> m_cache;
};
