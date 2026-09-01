#include "SyntheticGpxWriter.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QXmlStreamWriter>

#include <algorithm>

namespace {

bool usable(const GeoPoint& point) {
    return point.isValid() && point.timestamp.isValid();
}

}  // namespace

int SyntheticGpxWriter::usableAnchorCount(const QList<GeoPoint>& anchors) {
    return int(std::count_if(anchors.begin(), anchors.end(), usable));
}

QByteArray SyntheticGpxWriter::build(const QList<GeoPoint>& anchors) {
    QList<GeoPoint> points;
    points.reserve(anchors.size());
    std::copy_if(anchors.begin(), anchors.end(), std::back_inserter(points), usable);
    if (points.isEmpty()) return {};

    std::sort(points.begin(), points.end(),
              [](const GeoPoint& a, const GeoPoint& b) {
                  return a.timestamp < b.timestamp;
              });

    QByteArray output;
    QXmlStreamWriter xml(&output);
    xml.setAutoFormatting(true);
    xml.writeStartDocument();

    xml.writeStartElement("gpx");
    xml.writeAttribute("version", "1.1");
    xml.writeAttribute("creator", "EXIF GUI Editor");
    xml.writeDefaultNamespace("http://www.topografix.com/GPX/1/1");

    xml.writeStartElement("trk");
    xml.writeTextElement("name", QCoreApplication::translate(
                                     "SyntheticGpxWriter", "Derived from file positions"));
    xml.writeStartElement("trkseg");

    for (const GeoPoint& point : points) {
        xml.writeStartElement("trkpt");
        // Nine decimals is far past GPS precision and costs nothing; rounding
        // here would move a position by metres for no reason.
        xml.writeAttribute("lat", QString::number(point.latitude, 'f', 9));
        xml.writeAttribute("lon", QString::number(point.longitude, 'f', 9));
        if (point.hasAltitude) {
            xml.writeTextElement("ele", QString::number(point.altitude, 'f', 3));
        }
        // UTC with a Z suffix: GPX says so, and it removes any question about
        // whose timezone a track is in.
        xml.writeTextElement("time",
                             point.timestamp.toUTC().toString(Qt::ISODate));
        xml.writeEndElement();
    }

    xml.writeEndElement();  // trkseg
    xml.writeEndElement();  // trk
    xml.writeEndElement();  // gpx
    xml.writeEndDocument();
    return output;
}

QString SyntheticGpxWriter::writeTemporary(const QList<GeoPoint>& anchors,
                                           QString* error) {
    const QByteArray gpx = build(anchors);
    if (gpx.isEmpty()) {
        if (error) {
            *error = QCoreApplication::translate(
                "SyntheticGpxWriter", "none of the files carry a usable position");
        }
        return {};
    }

    // A named temporary rather than QTemporaryFile: ExifTool opens the path
    // itself, and on Windows a QTemporaryFile still holding the handle is a
    // sharing violation waiting to happen.
    const QString path =
        QDir::temp().filePath(QString("ege-anchors-%1.gpx")
                                  .arg(QDateTime::currentMSecsSinceEpoch()));
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        if (error) {
            *error = QCoreApplication::translate("SyntheticGpxWriter",
                                                 "could not write the temporary track");
        }
        return {};
    }
    file.write(gpx);
    file.close();
    if (error) error->clear();
    return path;
}
