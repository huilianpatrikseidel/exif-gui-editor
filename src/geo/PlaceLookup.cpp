#include "geo/PlaceLookup.h"

#include "common/Utf8.h"
#include "exiftool/ExifToolCommand.h"
#include "exiftool/ExifToolSession.h"

namespace {

// ExifTool prints a bare "-" (from -f) for every tag it could not fill.
std::string valueOrEmpty(const std::string& field) {
    return (field == "-") ? std::string{} : field;
}

}  // namespace

PlaceLookup::PlaceLookup(ExifToolSession* session) : m_session(session) {}

void PlaceLookup::setMaxDistanceKm(int km) {
    if (km == m_maxDistanceKm) return;
    m_maxDistanceKm = km;
    m_cache.clear();
}

std::string PlaceLookup::printFormat() {
    return "$GeolocationCity|$GeolocationRegion|$GeolocationSubregion|"
           "$GeolocationCountryCode|$GeolocationCountry|$GeolocationTimeZone|"
           "$GeolocationDistance";
}

std::string PlaceLookup::cacheKey(const GeoPoint& point) {
    return ege::formatDouble(point.latitude, 2) + "," + ege::formatDouble(point.longitude, 2);
}

GeoPlace PlaceLookup::parseLine(const std::string& line) {
    GeoPlace place;
    const auto fields = ege::split(ege::trim(line), '|', false);
    if (fields.size() < 7) return place;

    place.city = valueOrEmpty(fields[0]);
    place.region = valueOrEmpty(fields[1]);
    place.subregion = valueOrEmpty(fields[2]);
    place.countryCode = valueOrEmpty(fields[3]);
    place.country = valueOrEmpty(fields[4]);
    place.timeZone = valueOrEmpty(fields[5]);

    const std::string distance = valueOrEmpty(fields[6]);
    if (!distance.empty()) {
        const auto parts = ege::split(distance, ' ', true);
        if (!parts.empty()) {
            bool ok = false;
            const double value = ege::parseDouble(parts[0], &ok);
            if (ok) {
                const std::string unit = (parts.size() >= 2) ? ege::toLowerAscii(ege::trim(parts[1])) : "";
                if (unit == "km" || unit.empty()) {
                    place.distanceKm = value;
                } else if (unit.starts_with("mi")) {
                    place.distanceKm = value * 1.609344;
                }
            }
        }
    }

    return place;
}

GeoPlace PlaceLookup::resolve(const GeoPoint& point) {
    if (!point.isValid() || !m_session) return {};

    const std::string key = cacheKey(point);
    if (const auto it = m_cache.find(key); it != m_cache.end()) {
        return it->second;
    }

    ExifToolCommand command;
    // Always pass GeolocMaxDist explicitly (CONTRIBUTING.md invariant #6).
    command.api("geolocation", key)
        .api("GeolocMaxDist", std::to_string(m_maxDistanceKm))
        .option("-p", printFormat())
        .add("-f");

    const ExifToolResult result = m_session->run(command);

    GeoPlace place;
    // Deliberately gated on !transportError, NOT result.ok (CONTRIBUTING.md invariant #6).
    if (!result.transportError.empty()) return place;

    place = parseLine(result.stdOut);
    m_cache.emplace(key, place);
    return place;
}

std::unordered_map<std::string, GeoPlace> PlaceLookup::resolveAll(
    const std::vector<GeoPoint>& points) {
    std::unordered_map<std::string, GeoPlace> byKey;
    for (const GeoPoint& point : points) {
        if (!point.isValid()) continue;
        const std::string key = cacheKey(point);
        if (byKey.contains(key)) continue;
        byKey.emplace(key, resolve(point));
    }
    return byKey;
}

void PlaceLookup::clearCache() {
    m_cache.clear();
}
