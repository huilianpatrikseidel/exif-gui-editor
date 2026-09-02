#pragma once
#include <QHash>
#include <QObject>
#include "CoreLibExport.h"
#include "core/MediaFile.h"
#include "geo/GeoPlace.h"

class ExifToolSession;
class PlaceLookup;

struct CORELIB_EXPORT MediaMetadata {
    QDateTime captureTime;
    QString captureTimeSource;  // e.g. "QuickTime:CreateDate"
    GeoPoint position;
    QString cameraMake;
    QString cameraModel;
    QString error;

    void applyTo(MediaFile& file) const;
};

// Reads metadata for batches of files through a persistent ExifTool session.
//
// read() blocks for as long as ExifTool takes, so it belongs on a worker
// thread. Files are sent in batches rather than one at a time: one ExifTool
// command handles a few hundred paths, and the per-command overhead dominates
// otherwise.
class CORELIB_EXPORT MetadataReader : public QObject {
    Q_OBJECT
public:
    explicit MetadataReader(QObject* parent = nullptr);
    ~MetadataReader() override;

    bool start(const QString& exifToolPath, QString* error = nullptr);
    bool isRunning() const;
    void stop();

    // Keyed by the path as given, so callers can match results to their input
    // without re-normalising.
    QHash<QString, MediaMetadata> read(const QStringList& paths);

    // Place names for positions the app worked out itself - interpolated from
    // neighbours, or read off a track log - which by definition are not in any
    // file for read() to have found. Keyed by PlaceLookup::cacheKey.
    //
    // Shares read()'s cache, so a planned position in a town already on screen
    // costs nothing.
    QHash<QString, GeoPlace> resolvePlaces(const QList<GeoPoint>& points);

    static int batchSize();

    // --- exposed for tests ----------------------------------------------------

    // Parses ExifTool's date format, with or without sub-seconds and timezone.
    // Returns an invalid QDateTime for anything unusable - including the
    // all-zero "0000:00:00 00:00:00" that cameras leave behind, which would
    // otherwise become a real date somewhere around year zero.
    static QDateTime parseDateTime(const QString& value);

    // Picks the capture time from an already-read tag set. Split out because
    // the priority order is the part worth testing, and it needs no ExifTool.
    static QDateTime pickCaptureTime(const QHash<QString, QString>& tags,
                                     MediaFile::Kind kind, QString* sourceTag);

    static QStringList tagsToRequest();

private:
    // Built on first use, because it needs the session to already be running.
    PlaceLookup* placeLookup();

    ExifToolSession* m_session = nullptr;
    PlaceLookup* m_placeLookup = nullptr;
};
