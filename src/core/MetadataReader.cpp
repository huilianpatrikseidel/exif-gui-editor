#include "core/MetadataReader.h"

#include "common/I18n.h"
#include "common/Utf8.h"
#include "core/AppSettings.h"
#include "exiftool/ExifToolCommand.h"
#include "exiftool/ExifToolSession.h"
#include "geo/PlaceLookup.h"

#include <algorithm>
#include <nlohmann/json.hpp>

namespace {

const std::vector<std::string>& photoPriority() {
    static const std::vector<std::string> list = {
        "SubSecDateTimeOriginal",
        "ExifIFD:DateTimeOriginal",
        "DateTimeOriginal",
        "ExifIFD:CreateDate",
        "CreateDate",
        "XMP-exif:DateTimeOriginal",
        "XMP-xmp:CreateDate",
        "IPTC:DateCreated",
        "System:FileModifyDate",
    };
    return list;
}

const std::vector<std::string>& videoPriority() {
    static const std::vector<std::string> list = {
        "QuickTime:CreateDate",
        "Keys:CreationDate",
        "UserData:DateTimeOriginal",
        "XMP-xmp:CreateDate",
        "XMP-exif:DateTimeOriginal",
        "System:FileModifyDate",
    };
    return list;
}

std::unordered_map<std::string, std::string> flatten(const nlohmann::json& object) {
    std::unordered_map<std::string, std::string> tags;
    if (!object.is_object()) return tags;

    for (auto it = object.begin(); it != object.end(); ++it) {
        const auto& value = it.value();
        std::string text;
        if (value.is_string()) {
            text = value.get<std::string>();
        } else if (value.is_array()) {
            std::vector<std::string> items;
            for (const auto& item : value) {
                if (item.is_string()) items.push_back(item.get<std::string>());
                else if (item.is_number()) items.push_back(item.dump());
            }
            text = ege::join(items, ", ");
        } else if (value.is_number_integer()) {
            text = std::to_string(value.get<int64_t>());
        } else if (value.is_number_float()) {
            text = ege::formatDouble(value.get<double>(), 9);
        } else if (value.is_boolean()) {
            text = value.get<bool>() ? "true" : "false";
        }
        tags[it.key()] = text;

        const size_t colon = it.key().find(':');
        if (colon != std::string::npos && colon > 0) {
            const std::string bare = it.key().substr(colon + 1);
            if (!tags.contains(bare)) tags[bare] = text;
        }
    }
    return tags;
}

double numberOf(const std::unordered_map<std::string, std::string>& tags,
                const std::vector<std::string>& keys, bool* found) {
    for (const std::string& key : keys) {
        const auto it = tags.find(key);
        if (it == tags.end()) continue;
        bool ok = false;
        const double value = ege::parseDouble(it->second, &ok);
        if (ok) {
            *found = true;
            return value;
        }
    }
    *found = false;
    return 0.0;
}

bool readNDigits(std::string_view s, size_t pos, size_t n, int& out) {
    if (pos + n > s.size()) return false;
    int v = 0;
    for (size_t i = 0; i < n; ++i) {
        const char c = s[pos + i];
        if (c < '0' || c > '9') return false;
        v = v * 10 + (c - '0');
    }
    out = v;
    return true;
}

}  // namespace

void MediaMetadata::applyTo(MediaFile& file) const {
    file.captureTime = captureTime;
    file.captureTimeSource = captureTimeSource;
    file.position = position;
    file.cameraMake = cameraMake;
    file.cameraModel = cameraModel;
    file.imageWidth = imageWidth;
    file.imageHeight = imageHeight;
    file.lensModel = lensModel;
    file.focalLength = focalLength;
    file.aperture = aperture;
    file.exposureTime = exposureTime;
    file.iso = iso;
    file.copyright = copyright;
    file.creator = creator;
    file.credit = credit;
    file.caption = caption;
    file.keywords = keywords;
    if (hasSidecar && !sidecarPath.empty()) {
        file.hasSidecar = true;
        file.sidecarPath = sidecarPath;
    }
    file.error = error;
    file.metadataLoaded = true;
}

MetadataReader::MetadataReader() = default;

MetadataReader::~MetadataReader() {
    stop();
}

PlaceLookup* MetadataReader::placeLookup() {
    if (!m_placeLookup && m_session) {
        m_placeLookup = std::make_unique<PlaceLookup>(m_session.get());
    }
    return m_placeLookup.get();
}

std::unordered_map<std::string, GeoPlace> MetadataReader::resolvePlaces(
    const std::vector<GeoPoint>& points) {
    if (!isRunning() || points.empty()) return {};
    if (!AppSettings::instance().showPlaceNames()) return {};
    PlaceLookup* lookup = placeLookup();
    return lookup ? lookup->resolveAll(points) : std::unordered_map<std::string, GeoPlace>{};
}

int MetadataReader::batchSize() {
    return 200;
}

bool MetadataReader::start(const std::string& exifToolPath, std::string* error) {
    if (!m_session) m_session = std::make_unique<ExifToolSession>();
    return m_session->start(exifToolPath, error);
}

bool MetadataReader::isRunning() const {
    return m_session && m_session->isRunning();
}

void MetadataReader::stop() {
    if (m_session) m_session->stop();
}

std::vector<std::string> MetadataReader::tagsToRequest() {
    return {
        "SubSecDateTimeOriginal",
        "DateTimeOriginal",
        "CreateDate",
        "XMP:DateTimeOriginal",
        "XMP:CreateDate",
        "QuickTime:CreateDate",
        "Keys:CreationDate",
        "UserData:DateTimeOriginal",
        "IPTC:DateCreated",
        "FileModifyDate",
        "Make",
        "Model",
        "ImageWidth",
        "ImageHeight",
        "ExifImageWidth",
        "ExifImageHeight",
        "LensModel",
        "LensID",
        "Lens",
        "FocalLength",
        "FNumber",
        "Aperture",
        "ExposureTime",
        "ShutterSpeed",
        "ISO",
        "Composite:GPSLatitude#",
        "Composite:GPSLongitude#",
        "Composite:GPSAltitude#",
        "GPSLatitude#",
        "GPSLongitude#",
        "GPSAltitude#",
        "QuickTime:GPSCoordinates",
        "Description",
        "ImageDescription",
        "Caption-Abstract",
        "Copyright",
        "Rights",
        "Artist",
        "Creator",
        "Credit",
        "Keywords",
        "Subject",
    };
}

ege::DateTime MetadataReader::parseDateTime(const std::string& value) {
    const std::string t = ege::trim(value);
    // Minimum: "YYYY:MM:DD HH:MM:SS" (19 chars)
    if (t.size() < 19) return {};
    if (t[4] != ':' || t[7] != ':' || (t[10] != ' ' && t[10] != 'T') ||
        t[13] != ':' || t[16] != ':') {
        return {};
    }
    int y = 0, mo = 0, d = 0, h = 0, mi = 0, sec = 0;
    if (!readNDigits(t, 0, 4, y) || !readNDigits(t, 5, 2, mo) || !readNDigits(t, 8, 2, d) ||
        !readNDigits(t, 11, 2, h) || !readNDigits(t, 14, 2, mi) || !readNDigits(t, 17, 2, sec)) {
        return {};
    }
    const ege::Date date(y, mo, d);
    const ege::Time time(h, mi, sec);
    if (!date.isValid() || !time.isValid()) return {};

    size_t pos = 19;
    if (pos < t.size() && t[pos] == '.') {
        ++pos;
        size_t fracCount = 0;
        while (pos < t.size() && t[pos] >= '0' && t[pos] <= '9') {
            ++pos;
            ++fracCount;
        }
        if (fracCount == 0) return {};
    }

    if (pos >= t.size()) {
        return ege::DateTime(date, time, ege::TimeSpec::Local);
    }
    if (t[pos] == 'Z') {
        return (pos + 1 == t.size())
            ? ege::DateTime(date, time, ege::TimeSpec::Utc)
            : ege::DateTime{};
    }
    if (t[pos] == '+' || t[pos] == '-') {
        const int sign = (t[pos] == '-') ? -1 : 1;
        ++pos;
        int zh = 0, zm = 0;
        if (!readNDigits(t, pos, 2, zh)) return {};
        pos += 2;
        if (pos < t.size() && t[pos] == ':') ++pos;
        if (!readNDigits(t, pos, 2, zm)) return {};
        pos += 2;
        if (pos != t.size() || zh > 23 || zm > 59) return {};
        return ege::DateTime(date, time, ege::TimeSpec::OffsetFromUtc,
                             sign * (zh * 3600 + zm * 60));
    }
    return {};
}

ege::DateTime MetadataReader::pickCaptureTime(
    const std::unordered_map<std::string, std::string>& tags,
    MediaFile::Kind kind,
    std::string* sourceTag) {
    const auto& order =
        (kind == MediaFile::Kind::Video) ? videoPriority() : photoPriority();

    for (const std::string& key : order) {
        const auto it = tags.find(key);
        if (it == tags.end()) continue;

        const ege::DateTime parsed = parseDateTime(it->second);
        if (!parsed.isValid()) continue;

        if (sourceTag) *sourceTag = key;
        return parsed;
    }

    if (sourceTag) sourceTag->clear();
    return {};
}

std::unordered_map<std::string, MediaMetadata> MetadataReader::read(
    const std::vector<std::string>& paths,
    const std::unordered_map<std::string, std::string>& sidecars) {
    std::unordered_map<std::string, MediaMetadata> results;
    if (paths.empty()) return results;

    if (!isRunning()) {
        MediaMetadata failure;
        failure.error = ege::tr("MetadataReader", "ExifTool is not running.");
        for (const std::string& path : paths) results[path] = failure;
        return results;
    }

    std::unordered_map<std::string, std::string> mediaToSidecar;
    std::vector<std::string> filesToRequest = paths;

    auto findSidecar = [&](const std::string& p) -> std::string {
        if (const auto it = sidecars.find(p); it != sidecars.end()) return it->second;
        const std::string norm = ege::cleanPath(p);
        if (const auto it = sidecars.find(norm); it != sidecars.end()) return it->second;
        for (const auto& [k, v] : sidecars) {
            if (ege::equalsIgnoreCase(k, p) || ege::equalsIgnoreCase(ege::cleanPath(k), norm)) {
                return v;
            }
        }
        return {};
    };

    for (const std::string& path : paths) {
        std::string sidecar = findSidecar(path);
        if (sidecar.empty()) {
            if (ege::fileExists(path + ".xmp")) {
                sidecar = path + ".xmp";
            } else {
                const std::string classic = ege::joinPath(
                    ege::parentDirOf(path),
                    ege::completeBaseNameOf(path) + ".xmp");
                if (ege::fileExists(classic)) {
                    sidecar = classic;
                }
            }
        }
        if (!sidecar.empty()) {
            mediaToSidecar[path] = sidecar;
            if (std::find(filesToRequest.begin(), filesToRequest.end(), sidecar) == filesToRequest.end()) {
                filesToRequest.push_back(sidecar);
            }
        }
    }

    ExifToolCommand command;
    command.json().tags(tagsToRequest()).add("-G1").addFiles(filesToRequest);
    if (AppSettings::instance().quickTimeUtc()) {
        command.api("QuickTimeUTC", "1");
    }

    std::unordered_map<std::string, std::string> byNormalised;
    for (const std::string& path : filesToRequest) {
        const std::string norm = ege::cleanPath(path);
        byNormalised[norm] = path;
        byNormalised[ege::toLowerUtf8(norm)] = path;
    }

    const ExifToolResult result = m_session->run(command);

    if (!result.transportError.empty()) {
        MediaMetadata failure;
        failure.error = result.transportError;
        for (const std::string& path : paths) results[path] = failure;
        return results;
    }

    std::unordered_map<std::string, nlohmann::json> jsonByPath;
    if (result.json.is_array()) {
        for (const auto& entry : result.json) {
            if (!entry.is_object()) continue;
            const std::string source = entry.value("SourceFile", std::string{});
            if (source.empty()) continue;
            const std::string normSource = ege::cleanPath(source);
            std::string originalPath;
            if (const auto it = byNormalised.find(normSource); it != byNormalised.end()) {
                originalPath = it->second;
            } else if (const auto it2 = byNormalised.find(ege::toLowerUtf8(normSource)); it2 != byNormalised.end()) {
                originalPath = it2->second;
            } else {
                originalPath = source;
            }
            jsonByPath[originalPath] = entry;
            jsonByPath[ege::toLowerUtf8(originalPath)] = entry;
            jsonByPath[normSource] = entry;
            jsonByPath[ege::toLowerUtf8(normSource)] = entry;
        }
    }

    auto getJsonForPath = [&](const std::string& p) -> const nlohmann::json* {
        if (const auto it = jsonByPath.find(p); it != jsonByPath.end()) return &it->second;
        if (const auto it = jsonByPath.find(ege::toLowerUtf8(p)); it != jsonByPath.end()) return &it->second;
        const std::string norm = ege::cleanPath(p);
        if (const auto it = jsonByPath.find(norm); it != jsonByPath.end()) return &it->second;
        if (const auto it = jsonByPath.find(ege::toLowerUtf8(norm)); it != jsonByPath.end()) return &it->second;
        return nullptr;
    };

    auto getTag = [](const std::unordered_map<std::string, std::string>& m, const std::string& k) -> std::string {
        const auto it = m.find(k);
        return (it != m.end()) ? it->second : std::string{};
    };

    for (const std::string& originalPath : paths) {
        const nlohmann::json* obj = getJsonForPath(originalPath);
        if (!obj) continue;

        const auto tags = flatten(*obj);
        const MediaFile::Kind kind = MediaFile::kindForPath(originalPath);

        MediaMetadata metadata;
        metadata.captureTime = pickCaptureTime(tags, kind, &metadata.captureTimeSource);
        metadata.cameraMake = getTag(tags, "Make");
        metadata.cameraModel = getTag(tags, "Model");

        bool hasW = false, hasH = false;
        const double wVal = numberOf(tags, {"ImageWidth", "ExifImageWidth"}, &hasW);
        const double hVal = numberOf(tags, {"ImageHeight", "ExifImageHeight"}, &hasH);
        if (hasW && wVal > 0.0) metadata.imageWidth = static_cast<int>(wVal);
        if (hasH && hVal > 0.0) metadata.imageHeight = static_cast<int>(hVal);

        if (tags.contains("LensModel")) metadata.lensModel = getTag(tags, "LensModel");
        else if (tags.contains("LensID")) metadata.lensModel = getTag(tags, "LensID");
        else if (tags.contains("Lens")) metadata.lensModel = getTag(tags, "Lens");

        if (tags.contains("FocalLength")) metadata.focalLength = getTag(tags, "FocalLength");
        if (tags.contains("FNumber")) metadata.aperture = getTag(tags, "FNumber");
        else if (tags.contains("Aperture")) metadata.aperture = getTag(tags, "Aperture");
        if (tags.contains("ExposureTime")) metadata.exposureTime = getTag(tags, "ExposureTime");
        else if (tags.contains("ShutterSpeed")) metadata.exposureTime = getTag(tags, "ShutterSpeed");
        if (tags.contains("ISO")) metadata.iso = getTag(tags, "ISO");

        if (tags.contains("ImageDescription")) metadata.caption = getTag(tags, "ImageDescription");
        else if (tags.contains("Description")) metadata.caption = getTag(tags, "Description");
        else if (tags.contains("Caption-Abstract")) metadata.caption = getTag(tags, "Caption-Abstract");

        if (tags.contains("Copyright")) metadata.copyright = getTag(tags, "Copyright");
        else if (tags.contains("Rights")) metadata.copyright = getTag(tags, "Rights");

        if (tags.contains("Artist")) metadata.creator = getTag(tags, "Artist");
        else if (tags.contains("Creator")) metadata.creator = getTag(tags, "Creator");

        if (tags.contains("Credit")) metadata.credit = getTag(tags, "Credit");

        if (tags.contains("Keywords")) {
            metadata.keywords = ege::splitStr(getTag(tags, "Keywords"), ", ", true);
        } else if (tags.contains("Subject")) {
            metadata.keywords = ege::splitStr(getTag(tags, "Subject"), ", ", true);
        }

        bool hasLatitude = false;
        bool hasLongitude = false;
        const double latitude =
            numberOf(tags, {"Composite:GPSLatitude", "GPSLatitude"}, &hasLatitude);
        const double longitude =
            numberOf(tags, {"Composite:GPSLongitude", "GPSLongitude"}, &hasLongitude);
        if (hasLatitude && hasLongitude) {
            metadata.position.latitude = latitude;
            metadata.position.longitude = longitude;
            bool hasAltitude = false;
            const double altitude =
                numberOf(tags, {"Composite:GPSAltitude", "GPSAltitude"}, &hasAltitude);
            metadata.position.altitude = altitude;
            metadata.position.hasAltitude = hasAltitude;
        } else {
            const auto parts = ege::split(getTag(tags, "QuickTime:GPSCoordinates"), ' ', true);
            if (parts.size() >= 2) {
                bool latOk = false, lonOk = false;
                const double lat = ege::parseDouble(parts[0], &latOk);
                const double lon = ege::parseDouble(parts[1], &lonOk);
                if (latOk && lonOk) {
                    metadata.position.latitude = lat;
                    metadata.position.longitude = lon;
                    if (parts.size() >= 3) {
                        bool altOk = false;
                        const double alt = ege::parseDouble(parts[2], &altOk);
                        metadata.position.altitude = alt;
                        metadata.position.hasAltitude = altOk;
                    }
                }
            }
        }

        // Apply MWG precedence from associated XMP sidecar if present
        if (const auto scIt = mediaToSidecar.find(originalPath); scIt != mediaToSidecar.end()) {
            const std::string& scPath = scIt->second;
            metadata.hasSidecar = true;
            metadata.sidecarPath = scPath;

            if (const nlohmann::json* scObjPtr = getJsonForPath(scPath)) {
                const auto scTags = flatten(*scObjPtr);

                std::string scSourceTag;
                const ege::DateTime scTime =
                    pickCaptureTime(scTags, MediaFile::Kind::Photo, &scSourceTag);
                if (scTime.isValid()) {
                    metadata.captureTime = scTime;
                    metadata.captureTimeSource = "XMP Sidecar (DateTimeOriginal)";
                }

                bool scHasLat = false, scHasLon = false;
                const double scLat = numberOf(
                    scTags, {"Composite:GPSLatitude", "GPSLatitude", "XMP:GPSLatitude"}, &scHasLat);
                const double scLon = numberOf(
                    scTags, {"Composite:GPSLongitude", "GPSLongitude", "XMP:GPSLongitude"}, &scHasLon);
                if (scHasLat && scHasLon) {
                    metadata.position.latitude = scLat;
                    metadata.position.longitude = scLon;
                    bool scHasAlt = false;
                    const double scAlt = numberOf(
                        scTags, {"Composite:GPSAltitude", "GPSAltitude", "XMP:GPSAltitude"}, &scHasAlt);
                    metadata.position.altitude = scAlt;
                    metadata.position.hasAltitude = scHasAlt;
                }

                const auto getFirstNonEmpty = [&](const std::vector<std::string>& keys) -> std::string {
                    for (const std::string& k : keys) {
                        const auto it = scTags.find(k);
                        if (it != scTags.end() && !ege::trim(it->second).empty()) {
                            return it->second;
                        }
                    }
                    return {};
                };

                if (const std::string v = getFirstNonEmpty({"Make"}); !v.empty()) metadata.cameraMake = v;
                if (const std::string v = getFirstNonEmpty({"Model"}); !v.empty()) metadata.cameraModel = v;
                if (const std::string v = getFirstNonEmpty({"Description", "ImageDescription", "Caption-Abstract"}); !v.empty()) metadata.caption = v;
                if (const std::string v = getFirstNonEmpty({"Rights", "Copyright"}); !v.empty()) metadata.copyright = v;
                if (const std::string v = getFirstNonEmpty({"Creator", "Artist"}); !v.empty()) metadata.creator = v;
                if (const std::string v = getFirstNonEmpty({"Credit"}); !v.empty()) metadata.credit = v;

                if (const std::string subj = getFirstNonEmpty({"Subject"}); !subj.empty()) {
                    metadata.keywords = ege::splitStr(subj, ", ", true);
                } else if (const std::string kw = getFirstNonEmpty({"Keywords"}); !kw.empty()) {
                    metadata.keywords = ege::splitStr(kw, ", ", true);
                }
            }
        }

        results[originalPath] = std::move(metadata);
    }

    for (const std::string& path : paths) {
        if (results.contains(path)) continue;
        MediaMetadata missing;
        missing.error = result.warnings.empty()
            ? ege::tr("MetadataReader", "ExifTool returned no metadata for this file.")
            : result.warnings.front();
        results[path] = std::move(missing);
    }

    return results;
}
