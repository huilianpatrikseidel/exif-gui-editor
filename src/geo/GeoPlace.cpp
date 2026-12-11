#include "geo/GeoPlace.h"

#include "common/I18n.h"
#include "common/Utf8.h"

#include <algorithm>
#include <vector>

bool GeoPlace::isValid() const {
    return !city.empty() || !region.empty() || !country.empty();
}

std::string GeoPlace::shortName() const {
    std::string name = city;
    if (name.empty()) name = region;
    if (name.empty()) name = country;
    if (name.empty()) return {};

    if (distanceKm >= nearThresholdKm) {
        return ege::arg1(ege::tr("GeoPlace", "near %1"), name);
    }
    return name;
}

std::string GeoPlace::displayName() const {
    std::vector<std::string> parts;
    for (const std::string* part : {&city, &region, &country}) {
        if (!part->empty() &&
            std::find(parts.begin(), parts.end(), *part) == parts.end()) {
            parts.push_back(*part);
        }
    }
    return ege::join(parts, ", ");
}
