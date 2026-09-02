#include "GeoPlace.h"

#include <QCoreApplication>
#include <QStringList>

bool GeoPlace::isValid() const {
    return !city.isEmpty() || !region.isEmpty() || !country.isEmpty();
}

QString GeoPlace::shortName() const {
    // The most specific name available, not a joined list: the tile has one
    // line, and eliding "Santa Maria, Rio Grande do..." loses the only part
    // that identifies the photo.
    QString name = city;
    if (name.isEmpty()) name = region;
    if (name.isEmpty()) name = country;
    if (name.isEmpty()) return {};

    if (distanceKm >= nearThresholdKm) {
        return QCoreApplication::translate("GeoPlace", "near %1").arg(name);
    }
    return name;
}

QString GeoPlace::displayName() const {
    // Subregion is skipped: it repeats the city more often than not
    // ("Santa Maria / Santa Maria"), and the tooltip is already dense.
    QStringList parts;
    for (const QString& part : {city, region, country}) {
        if (!part.isEmpty() && !parts.contains(part)) parts << part;
    }
    return parts.join(", ");
}
