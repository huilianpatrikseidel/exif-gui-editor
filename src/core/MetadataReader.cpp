#include "MetadataReader.h"

#include <QDir>
#include <QJsonObject>
#include <QJsonValue>
#include <QRegularExpression>
#include <QTimeZone>

#include "core/AppSettings.h"
#include "exiftool/ExifToolCommand.h"
#include "exiftool/ExifToolSession.h"
#include "geo/PlaceLookup.h"

namespace {

// Priority orders for "when was this taken".
//
// Photos put the camera's own DateTimeOriginal first. Videos cannot: an MP4 has
// no such tag, and mvhd's CreateDate is the closest equivalent. FileModifyDate
// is last in both and is not really metadata - it is the answer when there is
// none, and the grid says so.
const QStringList& photoPriority() {
    static const QStringList list = {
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

const QStringList& videoPriority() {
    static const QStringList list = {
        "QuickTime:CreateDate",
        "Keys:CreationDate",
        "UserData:DateTimeOriginal",
        "XMP-xmp:CreateDate",
        "XMP-exif:DateTimeOriginal",
        "System:FileModifyDate",
    };
    return list;
}

// Flattens ExifTool's -G1 JSON into a lookup that accepts either the qualified
// name ("QuickTime:CreateDate") or the bare one ("CreateDate"). Qualified keys
// are what the priority lists use where the group matters; the bare fallback
// keeps things working when ExifTool reports a tag under a group we did not
// anticipate.
QHash<QString, QString> flatten(const QJsonObject& object) {
    QHash<QString, QString> tags;
    for (auto it = object.constBegin(); it != object.constEnd(); ++it) {
        const QJsonValue value = it.value();
        const QString text = value.isString() ? value.toString()
                                              : QString::number(value.toDouble());
        tags.insert(it.key(), text);

        const int colon = it.key().indexOf(':');
        if (colon > 0) {
            const QString bare = it.key().mid(colon + 1);
            if (!tags.contains(bare)) tags.insert(bare, text);
        }
    }
    return tags;
}

double numberOf(const QHash<QString, QString>& tags, const QStringList& keys, bool* found) {
    for (const QString& key : keys) {
        const auto it = tags.constFind(key);
        if (it == tags.constEnd()) continue;
        bool ok = false;
        const double value = it->toDouble(&ok);
        if (ok) {
            *found = true;
            return value;
        }
    }
    *found = false;
    return 0.0;
}

}  // namespace

void MediaMetadata::applyTo(MediaFile& file) const {
    file.captureTime = captureTime;
    file.captureTimeSource = captureTimeSource;
    file.position = position;
    file.cameraMake = cameraMake;
    file.cameraModel = cameraModel;
    file.error = error;
    file.metadataLoaded = true;
}

MetadataReader::MetadataReader(QObject* parent) : QObject(parent) {}

MetadataReader::~MetadataReader() {
    stop();
    delete m_placeLookup;
}

PlaceLookup* MetadataReader::placeLookup() {
    if (!m_placeLookup && m_session) m_placeLookup = new PlaceLookup(m_session);
    return m_placeLookup;
}

QHash<QString, GeoPlace> MetadataReader::resolvePlaces(const QList<GeoPoint>& points) {
    if (!isRunning() || points.isEmpty()) return {};
    if (!AppSettings::instance().showPlaceNames()) return {};
    PlaceLookup* lookup = placeLookup();
    return lookup ? lookup->resolveAll(points) : QHash<QString, GeoPlace>();
}

int MetadataReader::batchSize() {
    return 200;
}

bool MetadataReader::start(const QString& exifToolPath, QString* error) {
    if (!m_session) m_session = new ExifToolSession(this);
    return m_session->start(exifToolPath, error);
}

bool MetadataReader::isRunning() const {
    return m_session && m_session->isRunning();
}

void MetadataReader::stop() {
    if (m_session) m_session->stop();
}

QStringList MetadataReader::tagsToRequest() {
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
        // The '#' suffix asks for the numeric value of that tag only, leaving
        // the dates in their readable form. Composite:GPSLatitude is the signed
        // one - GPS:GPSLatitude is unsigned with the hemisphere in a separate
        // reference tag.
        "Composite:GPSLatitude#",
        "Composite:GPSLongitude#",
        "Composite:GPSAltitude#",
        "QuickTime:GPSCoordinates",
    };
}

QDateTime MetadataReader::parseDateTime(const QString& value) {
    static const QRegularExpression pattern(
        R"(^\s*(\d{4}):(\d{2}):(\d{2})[ T](\d{2}):(\d{2}):(\d{2})(?:\.\d+)?)"
        R"((Z|[+-]\d{2}:?\d{2})?\s*$)");

    const QRegularExpressionMatch match = pattern.match(value);
    if (!match.hasMatch()) return {};

    const QDate date(match.captured(1).toInt(), match.captured(2).toInt(),
                     match.captured(3).toInt());
    const QTime time(match.captured(4).toInt(), match.captured(5).toInt(),
                     match.captured(6).toInt());
    // Cameras and muxers leave "0000:00:00 00:00:00" behind constantly. Without
    // this it parses into a date around year zero and sorts to the top of the
    // grid as though it were real.
    if (!date.isValid() || !time.isValid()) return {};

    const QString zone = match.captured(7);
    if (zone.isEmpty()) return QDateTime(date, time);
    if (zone == "Z") return QDateTime(date, time, QTimeZone::UTC);

    QString normalised = zone;
    normalised.remove(':');
    const int sign = normalised.startsWith('-') ? -1 : 1;
    const int hours = QStringView{normalised}.mid(1, 2).toInt();
    const int minutes = QStringView{normalised}.mid(3, 2).toInt();
    return QDateTime(date, time, QTimeZone::fromSecondsAheadOfUtc(
                                     sign * (hours * 3600 + minutes * 60)));
}

QDateTime MetadataReader::pickCaptureTime(const QHash<QString, QString>& tags,
                                          MediaFile::Kind kind, QString* sourceTag) {
    const QStringList& order =
        (kind == MediaFile::Kind::Video) ? videoPriority() : photoPriority();

    for (const QString& key : order) {
        const auto it = tags.constFind(key);
        if (it == tags.constEnd()) continue;

        const QDateTime parsed = parseDateTime(*it);
        if (!parsed.isValid()) continue;  // "0000:00:00", "2025", and friends

        if (sourceTag) *sourceTag = key;
        return parsed;
    }

    if (sourceTag) sourceTag->clear();
    return {};
}

QHash<QString, MediaMetadata> MetadataReader::read(const QStringList& paths) {
    QHash<QString, MediaMetadata> results;
    if (paths.isEmpty()) return results;

    if (!isRunning()) {
        MediaMetadata failure;
        failure.error = tr("ExifTool is not running.");
        for (const QString& path : paths) results.insert(path, failure);
        return results;
    }

    // No -fast/-fast2 here. They speed photos up meaningfully, but for an MP4
    // whose moov sits after the mdat they can stop before the dates are read,
    // and a grid that silently shows no date is worse than a slower scan.
    ExifToolCommand command;
    command.json().tags(tagsToRequest()).add("-G1").addFiles(paths);

    // Videos must be read the same way they will be written, or the grid shows
    // a time three hours away from the one the user is about to type.
    if (AppSettings::instance().quickTimeUtc()) {
        command.api("QuickTimeUTC", "1");
    }

    // ExifTool echoes SourceFile with forward slashes regardless of what it was
    // given, so results have to be matched back through a normalised key or
    // every Windows path looks unmatched and gets a bogus "no metadata" entry.
    QHash<QString, QString> byNormalised;
    for (const QString& path : paths) {
        byNormalised.insert(QDir::fromNativeSeparators(path), path);
    }

    const ExifToolResult result = m_session->run(command);

    if (!result.transportError.isEmpty()) {
        MediaMetadata failure;
        failure.error = result.transportError;
        for (const QString& path : paths) results.insert(path, failure);
        return results;
    }

    for (const QJsonValue& entry : result.json) {
        const QJsonObject object = entry.toObject();
        const QString source = object.value("SourceFile").toString();
        if (source.isEmpty()) continue;
        const QString originalPath =
            byNormalised.value(QDir::fromNativeSeparators(source), source);

        const QHash<QString, QString> tags = flatten(object);
        const MediaFile::Kind kind = MediaFile::kindForPath(originalPath);

        MediaMetadata metadata;
        metadata.captureTime = pickCaptureTime(tags, kind, &metadata.captureTimeSource);
        metadata.cameraMake = tags.value("Make");
        metadata.cameraModel = tags.value("Model");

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
            // Video keeps its position in QuickTime GPSCoordinates as an
            // ISO-6709 derived "lat lon alt" triple rather than in GPS tags.
            const QStringList parts =
                tags.value("QuickTime:GPSCoordinates").split(' ', Qt::SkipEmptyParts);
            if (parts.size() >= 2) {
                bool latitudeOk = false;
                bool longitudeOk = false;
                const double lat = parts.at(0).toDouble(&latitudeOk);
                const double lon = parts.at(1).toDouble(&longitudeOk);
                if (latitudeOk && longitudeOk) {
                    metadata.position.latitude = lat;
                    metadata.position.longitude = lon;
                    if (parts.size() >= 3) {
                        bool altitudeOk = false;
                        const double alt = parts.at(2).toDouble(&altitudeOk);
                        metadata.position.altitude = alt;
                        metadata.position.hasAltitude = altitudeOk;
                    }
                }
            }
        }

        results.insert(originalPath, metadata);
    }

    // Anything ExifTool did not report on at all still needs an entry, or the
    // grid would show it as perpetually loading.
    for (const QString& path : paths) {
        if (results.contains(path)) continue;
        MediaMetadata missing;
        missing.error = result.warnings.isEmpty()
                            ? tr("ExifTool returned no metadata for this file.")
                            : result.warnings.first();
        results.insert(path, missing);
    }

    return results;
}
