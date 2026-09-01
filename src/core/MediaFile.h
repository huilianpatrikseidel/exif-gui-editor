#pragma once
#include <QDateTime>
#include <QString>
#include <QStringList>
#include "CoreLibExport.h"
#include "geo/GeoPoint.h"

// Everything the app knows about one file on disk.
//
// Populated in two stages: FileScanner fills what the filesystem knows
// (path, size, kind) immediately, and MetadataReader fills the rest later on a
// worker thread. The grid renders whatever is available, so a folder of ten
// thousand files appears at once and fills in as it is read.
struct CORELIB_EXPORT MediaFile {
    enum class Kind {
        Unknown,   // not a media file we recognise
        Photo,     // ExifTool reads and writes
        Video,     // ExifTool reads and writes: the MP4/MOV family
        ReadOnly,  // recognised, but ExifTool cannot write it - MKV, AVI, WMV
    };

    QString path;
    qint64 sizeBytes = 0;
    Kind kind = Kind::Unknown;

    // Filled by MetadataReader.
    QDateTime captureTime;      // best available "when was this taken"
    QString captureTimeSource;  // the tag it came from, shown in the grid
    GeoPoint position;
    QString cameraMake;
    QString cameraModel;

    bool metadataLoaded = false;
    QString error;  // a write that failed, surfaced as a badge

    // Why this file cannot be written at all, decided by PreflightCheck before
    // anything is touched. Empty means it can. Held as text rather than the
    // enum so the data type does not depend on the checker.
    QString preflightProblem;
    bool preflightChecked = false;

    QString fileName() const;

    // Whether a write can even be attempted. Pre-flight adds the harder checks
    // in phase 4; this is only the format question.
    bool isWritable() const { return kind == Kind::Photo || kind == Kind::Video; }

    static Kind kindForPath(const QString& path);

    // Lower-case extensions, no dot. Used by FileScanner and the file dialog.
    static QStringList photoExtensions();
    static QStringList videoExtensions();
    static QStringList readOnlyExtensions();
    static QStringList allExtensions();
};
