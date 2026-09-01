#include "TrackLog.h"

#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QXmlStreamReader>

#include <algorithm>

namespace {

QString tr(const char* text) {
    return QCoreApplication::translate("TrackLog", text);
}

}  // namespace

bool TrackLog::canPreview(const QString& path) {
    return QFileInfo(path).suffix().compare("gpx", Qt::CaseInsensitive) == 0;
}

QList<GeoPoint> TrackLog::load(const QString& path, QString* error) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        if (error) *error = tr("could not open the track file");
        return {};
    }
    if (!canPreview(path)) {
        // Not a failure: ExifTool will still geotag from it. The grid simply
        // cannot preview the result.
        if (error) *error = tr("only GPX can be previewed; the write still works");
        return {};
    }
    return parseGpx(file.readAll(), error);
}

QList<GeoPoint> TrackLog::parseGpx(const QByteArray& xml, QString* error) {
    QList<GeoPoint> points;
    QXmlStreamReader reader(xml);

    // Both <trkpt> (track) and <wpt> (waypoint) carry lat/lon and a <time>;
    // a log exported as waypoints is still a log.
    while (!reader.atEnd()) {
        if (reader.readNext() != QXmlStreamReader::StartElement) continue;

        const QStringView name = reader.name();
        if (name != u"trkpt" && name != u"wpt" && name != u"rtept") continue;

        GeoPoint point;
        bool latOk = false;
        bool lonOk = false;
        point.latitude = reader.attributes().value("lat").toDouble(&latOk);
        point.longitude = reader.attributes().value("lon").toDouble(&lonOk);

        // Read the children of this point until it closes.
        const QString element = name.toString();
        while (!reader.atEnd()) {
            const auto token = reader.readNext();
            if (token == QXmlStreamReader::EndElement && reader.name() == element) break;
            if (token != QXmlStreamReader::StartElement) continue;

            if (reader.name() == u"time") {
                point.timestamp = QDateTime::fromString(reader.readElementText(),
                                                        Qt::ISODateWithMs);
            } else if (reader.name() == u"ele") {
                bool ok = false;
                const double elevation = reader.readElementText().toDouble(&ok);
                if (ok) {
                    point.altitude = elevation;
                    point.hasAltitude = true;
                }
            }
        }

        // A point with no time cannot be matched to a photo, and one that fails
        // GeoPoint's own sanity check is not a fix.
        if (latOk && lonOk && point.isValid() && point.timestamp.isValid()) {
            points.append(point);
        }
    }

    if (reader.hasError()) {
        if (error) *error = tr("the track file is not valid XML");
        return {};
    }
    if (points.isEmpty()) {
        if (error) *error = tr("the track file has no timestamped points");
        return {};
    }

    // Sorted here so every caller can assume it; a log with points out of order
    // is unusual but not invalid.
    std::sort(points.begin(), points.end(),
              [](const GeoPoint& a, const GeoPoint& b) {
                  return a.timestamp < b.timestamp;
              });
    if (error) error->clear();
    return points;
}
