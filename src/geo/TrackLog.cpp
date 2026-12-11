#include "geo/TrackLog.h"

#include "common/I18n.h"
#include "common/Utf8.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>
#include <unordered_map>

namespace {

std::string tr(const char* text) {
    return ege::tr("TrackLog", text);
}

std::string_view localTagName(std::string_view qname) {
    const size_t colon = qname.find(':');
    return (colon == std::string_view::npos) ? qname : qname.substr(colon + 1);
}

bool isNameChar(char c) {
    const auto u = static_cast<unsigned char>(c);
    return std::isalnum(u) || c == '_' || c == '-' || c == '.' || c == ':';
}

struct XmlParser {
    std::string_view src;
    size_t pos = 0;
    bool error = false;

    void skipWs() {
        while (pos < src.size() && std::isspace(static_cast<unsigned char>(src[pos]))) ++pos;
    }

    bool startsWith(std::string_view s) const {
        return src.substr(pos, s.size()) == s;
    }

    std::string_view readName() {
        const size_t start = pos;
        while (pos < src.size() && isNameChar(src[pos])) ++pos;
        return src.substr(start, pos - start);
    }

    bool parseAttributes(std::unordered_map<std::string, std::string>& attrs) {
        for (;;) {
            skipWs();
            if (pos >= src.size()) { error = true; return false; }
            if (src[pos] == '>' || src[pos] == '/') return true;
            const std::string_view key = readName();
            if (key.empty()) { error = true; return false; }
            skipWs();
            if (pos >= src.size() || src[pos] != '=') { error = true; return false; }
            ++pos;
            skipWs();
            if (pos >= src.size() || (src[pos] != '"' && src[pos] != '\'')) { error = true; return false; }
            const char quote = src[pos++];
            const size_t valStart = pos;
            while (pos < src.size() && src[pos] != quote) ++pos;
            if (pos >= src.size()) { error = true; return false; }
            attrs[std::string(localTagName(key))] = std::string(src.substr(valStart, pos - valStart));
            ++pos;  // consume closing quote
        }
    }
};

}  // namespace

bool TrackLog::canPreview(const std::string& path) {
    return ege::extensionLowerOf(path) == "gpx";
}

std::vector<GeoPoint> TrackLog::load(const std::string& path, std::string* error) {
    std::ifstream file(ege::pathFromUtf8(path), std::ios::binary);
    if (!file.is_open()) {
        if (error) *error = tr("could not open the track file");
        return {};
    }
    if (!canPreview(path)) {
        if (error) *error = tr("only GPX can be previewed; the write still works");
        return {};
    }
    std::ostringstream ss;
    ss << file.rdbuf();
    return parseGpx(ss.str(), error);
}

std::vector<GeoPoint> TrackLog::parseGpx(std::string_view xml, std::string* error) {
    std::vector<GeoPoint> points;
    // Strip optional UTF-8 BOM
    if (xml.size() >= 3 &&
        static_cast<unsigned char>(xml[0]) == 0xEF &&
        static_cast<unsigned char>(xml[1]) == 0xBB &&
        static_cast<unsigned char>(xml[2]) == 0xBF) {
        xml.remove_prefix(3);
    }

    XmlParser p{xml, 0, false};
    std::vector<std::string> stack;
    bool sawRootElement = false;

    bool inPoint = false;
    std::string pointTag;
    GeoPoint currentPoint;
    bool latOk = false;
    bool lonOk = false;
    std::string captureChild;  // "time" or "ele"
    std::string childText;

    while (p.pos < p.src.size() && !p.error) {
        const size_t lt = p.src.find('<', p.pos);
        if (lt == std::string_view::npos) {
            const std::string_view trailing = p.src.substr(p.pos);
            if (!ege::trim(trailing).empty() && stack.empty()) {
                p.error = true;
            }
            break;
        }
        if (lt > p.pos) {
            const std::string_view text = p.src.substr(p.pos, lt - p.pos);
            if (!captureChild.empty()) {
                childText.append(text);
            } else if (stack.empty() && !ege::trim(text).empty()) {
                p.error = true;
                break;
            }
        }
        p.pos = lt;

        if (p.startsWith("<!--")) {
            const size_t end = p.src.find("-->", p.pos + 4);
            if (end == std::string_view::npos) { p.error = true; break; }
            p.pos = end + 3;
            continue;
        }
        if (p.startsWith("<?")) {
            const size_t end = p.src.find("?>", p.pos + 2);
            if (end == std::string_view::npos) { p.error = true; break; }
            p.pos = end + 2;
            continue;
        }
        if (p.startsWith("<![CDATA[")) {
            const size_t end = p.src.find("]]>", p.pos + 9);
            if (end == std::string_view::npos) { p.error = true; break; }
            if (!captureChild.empty()) {
                childText.append(p.src.substr(p.pos + 9, end - (p.pos + 9)));
            }
            p.pos = end + 3;
            continue;
        }
        if (p.startsWith("<!")) {
            // DOCTYPE etc.
            const size_t end = p.src.find('>', p.pos + 2);
            if (end == std::string_view::npos) { p.error = true; break; }
            p.pos = end + 1;
            continue;
        }
        if (p.startsWith("</")) {
            p.pos += 2;
            const std::string_view qname = p.readName();
            p.skipWs();
            if (qname.empty() || p.pos >= p.src.size() || p.src[p.pos] != '>') {
                p.error = true;
                break;
            }
            ++p.pos;
            const std::string tagName(qname);
            if (stack.empty() || stack.back() != tagName) {
                p.error = true;
                break;
            }
            stack.pop_back();

            const std::string_view lname = localTagName(tagName);
            if (inPoint && !captureChild.empty() && lname == captureChild) {
                if (captureChild == "time") {
                    currentPoint.timestamp = ege::DateTime::fromIsoString(childText);
                } else if (captureChild == "ele") {
                    bool ok = false;
                    const double elevation = ege::parseDouble(childText, &ok);
                    if (ok) {
                        currentPoint.altitude = elevation;
                        currentPoint.hasAltitude = true;
                    }
                }
                captureChild.clear();
                childText.clear();
            } else if (inPoint && tagName == pointTag) {
                if (latOk && lonOk && currentPoint.isValid() && currentPoint.timestamp.isValid()) {
                    points.push_back(currentPoint);
                }
                inPoint = false;
                pointTag.clear();
                captureChild.clear();
                childText.clear();
            }
            continue;
        }

        // Start element
        ++p.pos;
        const std::string_view qname = p.readName();
        if (qname.empty()) { p.error = true; break; }

        std::unordered_map<std::string, std::string> attrs;
        if (!p.parseAttributes(attrs)) break;

        bool selfClosing = false;
        if (p.pos < p.src.size() && p.src[p.pos] == '/') {
            selfClosing = true;
            ++p.pos;
        }
        if (p.pos >= p.src.size() || p.src[p.pos] != '>') {
            p.error = true;
            break;
        }
        ++p.pos;
        sawRootElement = true;

        const std::string tagName(qname);
        const std::string_view lname = localTagName(tagName);

        if (!selfClosing) {
            stack.push_back(tagName);
            if (!inPoint && (lname == "trkpt" || lname == "wpt" || lname == "rtept")) {
                inPoint = true;
                pointTag = tagName;
                currentPoint = GeoPoint{};
                latOk = false;
                lonOk = false;
                if (const auto it = attrs.find("lat"); it != attrs.end()) {
                    currentPoint.latitude = ege::parseDouble(it->second, &latOk);
                }
                if (const auto it = attrs.find("lon"); it != attrs.end()) {
                    currentPoint.longitude = ege::parseDouble(it->second, &lonOk);
                }
            } else if (inPoint && captureChild.empty() && (lname == "time" || lname == "ele")) {
                captureChild = std::string(lname);
                childText.clear();
            }
        }
    }

    if (p.error || !sawRootElement || !stack.empty()) {
        if (error) *error = tr("the track file is not valid XML");
        return {};
    }
    if (points.empty()) {
        if (error) *error = tr("the track file has no timestamped points");
        return {};
    }

    std::sort(points.begin(), points.end(),
              [](const GeoPoint& a, const GeoPoint& b) {
                  return a.timestamp < b.timestamp;
              });
    if (error) error->clear();
    return points;
}
