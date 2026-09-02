#include "PlaceLookup.h"

#include "exiftool/ExifToolCommand.h"
#include "exiftool/ExifToolSession.h"

namespace {

// ExifTool prints a bare "-" (from -f) for every tag it could not fill.
QString valueOrEmpty(const QString& field) {
    return field == "-" ? QString() : field;
}

}  // namespace

PlaceLookup::PlaceLookup(ExifToolSession* session) : m_session(session) {}

void PlaceLookup::setMaxDistanceKm(int km) {
    if (km == m_maxDistanceKm) return;
    m_maxDistanceKm = km;
    // Cached answers were filtered by the old cap, so they no longer mean what
    // the new one says.
    m_cache.clear();
}

QString PlaceLookup::printFormat() {
    // '|' is the separator because it cannot occur in a place name, while ','
    // routinely does - "Washington, D.C." would split into two fields.
    return QStringLiteral(
        "$GeolocationCity|$GeolocationRegion|$GeolocationSubregion|"
        "$GeolocationCountryCode|$GeolocationCountry|$GeolocationTimeZone|"
        "$GeolocationDistance");
}

QString PlaceLookup::cacheKey(const GeoPoint& point) {
    // Two decimals is ~1.1 km of latitude. Cities are much coarser than that,
    // so this collapses a session in one town to a few keys without ever
    // snapping a coordinate into a neighbouring one.
    return QString("%1,%2")
        .arg(point.latitude, 0, 'f', 2)
        .arg(point.longitude, 0, 'f', 2);
}

GeoPlace PlaceLookup::parseLine(const QString& line) {
    GeoPlace place;
    const QStringList fields = line.trimmed().split('|');
    if (fields.size() < 7) return place;

    place.city = valueOrEmpty(fields.at(0));
    place.region = valueOrEmpty(fields.at(1));
    place.subregion = valueOrEmpty(fields.at(2));
    place.countryCode = valueOrEmpty(fields.at(3));
    place.country = valueOrEmpty(fields.at(4));
    place.timeZone = valueOrEmpty(fields.at(5));

    // "0.48 km" - a number and a unit. ExifTool reports kilometres; the unit is
    // checked rather than assumed, because a silently mistaken distance would
    // turn the "near" threshold into nonsense.
    const QString distance = valueOrEmpty(fields.at(6));
    if (!distance.isEmpty()) {
        bool ok = false;
        const double value = distance.section(' ', 0, 0).toDouble(&ok);
        if (ok) {
            const QString unit = distance.section(' ', 1, 1).trimmed().toLower();
            if (unit == "km" || unit.isEmpty()) {
                place.distanceKm = value;
            } else if (unit.startsWith("mi")) {
                place.distanceKm = value * 1.609344;
            }
        }
    }

    return place;
}

GeoPlace PlaceLookup::resolve(const GeoPoint& point) {
    if (!point.isValid() || !m_session) return {};

    const QString key = cacheKey(point);
    const auto cached = m_cache.constFind(key);
    if (cached != m_cache.constEnd()) return *cached;

    ExifToolCommand command;
    // `geolocation=LAT,LON` both enables the feature and supplies the position,
    // so there is no separate `Geolocation=1`. Passing both would be worse than
    // redundant: ExifTool option names are case-insensitive, so the second
    // -api would simply overwrite the first.
    command.api("geolocation", key)
        .api("GeolocMaxDist", QString::number(m_maxDistanceKm))
        .option("-p", printFormat())
        // -f prints a placeholder for missing tags. Without it a coordinate
        // with no match in range produces no line at all, which is
        // indistinguishable from the command having failed.
        .add("-f");

    const ExifToolResult result = m_session->run(command);

    GeoPlace place;
    // Deliberately not gated on result.ok. A coordinate with nothing in range
    // makes ExifTool warn "No suitable location in Geolocation database", which
    // is not marked [minor] and so counts as a severe warning - but it is the
    // correct answer to the question, not a failure. Only a transport error
    // means the reply cannot be trusted, and that one is not cached.
    if (!result.transportError.isEmpty()) return place;

    place = parseLine(result.stdOut);
    m_cache.insert(key, place);
    return place;
}

QHash<QString, GeoPlace> PlaceLookup::resolveAll(const QList<GeoPoint>& points) {
    QHash<QString, GeoPlace> byKey;
    for (const GeoPoint& point : points) {
        if (!point.isValid()) continue;
        const QString key = cacheKey(point);
        if (byKey.contains(key)) continue;
        byKey.insert(key, resolve(point));
    }
    return byKey;
}

void PlaceLookup::clearCache() {
    m_cache.clear();
}
