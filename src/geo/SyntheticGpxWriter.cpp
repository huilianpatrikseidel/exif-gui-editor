#include "geo/SyntheticGpxWriter.h"

#include "common/DateTime.h"
#include "common/I18n.h"
#include "common/PlatformPaths.h"
#include "common/Utf8.h"

#include <algorithm>
#include <fstream>
#include <sstream>

namespace {

bool usable(const GeoPoint& point) {
    return point.isValid() && point.timestamp.isValid();
}

std::string xmlEscape(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (char c : s) {
        switch (c) {
            case '&':  out += "&amp;"; break;
            case '<':  out += "&lt;"; break;
            case '>':  out += "&gt;"; break;
            case '"':  out += "&quot;"; break;
            case '\'': out += "&apos;"; break;
            default:   out.push_back(c); break;
        }
    }
    return out;
}

}  // namespace

int SyntheticGpxWriter::usableAnchorCount(const std::vector<GeoPoint>& anchors) {
    return static_cast<int>(std::count_if(anchors.begin(), anchors.end(), usable));
}

std::string SyntheticGpxWriter::build(const std::vector<GeoPoint>& anchors) {
    std::vector<GeoPoint> points;
    points.reserve(anchors.size());
    std::copy_if(anchors.begin(), anchors.end(), std::back_inserter(points), usable);
    if (points.empty()) return {};

    std::sort(points.begin(), points.end(),
              [](const GeoPoint& a, const GeoPoint& b) {
                  return a.timestamp < b.timestamp;
              });

    const std::string trackName = xmlEscape(
        ege::tr("SyntheticGpxWriter", "Derived from file positions"));

    std::ostringstream out;
    out << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
        << "<gpx xmlns=\"http://www.topografix.com/GPX/1/1\" version=\"1.1\" creator=\"EXIF GUI Editor\">\n"
        << "  <trk>\n"
        << "    <name>" << trackName << "</name>\n"
        << "    <trkseg>\n";

    for (const GeoPoint& point : points) {
        out << "      <trkpt lat=\"" << ege::formatDouble(point.latitude, 9)
            << "\" lon=\"" << ege::formatDouble(point.longitude, 9) << "\">\n";
        if (point.hasAltitude) {
            out << "        <ele>" << ege::formatDouble(point.altitude, 3) << "</ele>\n";
        }
        out << "        <time>" << point.timestamp.toIsoUtcString() << "</time>\n"
            << "      </trkpt>\n";
    }

    out << "    </trkseg>\n"
        << "  </trk>\n"
        << "</gpx>\n";
    return out.str();
}

std::string SyntheticGpxWriter::writeTemporary(const std::vector<GeoPoint>& anchors,
                                               std::string* error) {
    const std::string gpx = build(anchors);
    if (gpx.empty()) {
        if (error) {
            *error = ege::tr("SyntheticGpxWriter",
                             "none of the files carry a usable position");
        }
        return {};
    }

    const std::string path = ege::joinPath(
        ege::tempDir(),
        "ege-anchors-" + std::to_string(ege::DateTime::currentMSecsSinceEpoch()) + ".gpx");

    std::ofstream file(ege::pathFromUtf8(path), std::ios::binary | std::ios::trunc);
    if (!file.is_open()) {
        if (error) {
            *error = ege::tr("SyntheticGpxWriter",
                             "could not write the temporary track");
        }
        return {};
    }
    file.write(gpx.data(), static_cast<std::streamsize>(gpx.size()));
    file.close();
    if (!file.good()) {
        if (error) {
            *error = ege::tr("SyntheticGpxWriter",
                             "could not write the temporary track");
        }
        return {};
    }
    if (error) error->clear();
    return path;
}
