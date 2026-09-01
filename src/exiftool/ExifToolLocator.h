#pragma once
#include <QString>
#include "ExifToolLibExport.h"

// Finds the exiftool binary and reports its version.
//
// The whole reason this app exists is that EXIF Date Changer never passes
// -api LargeFileSupport=1, so the exact binary in use matters: shipping our own
// copy is what makes behaviour reproducible. An explicit user override still
// wins, because otherwise the setting could never take effect.
class EXIFTOOLLIB_EXPORT ExifToolLocator {
public:
    struct Result {
        QString executable;  // empty when nothing usable was found
        QString version;     // as reported by -ver, e.g. "13.59"
        QString error;       // why the search failed, when it did
        bool ok() const { return !executable.isEmpty(); }
    };

    // Search order: configured override -> bundled copy -> PATH.
    static Result locate(const QString& configuredOverride = QString());

    // ExifTool has supported 64-bit QuickTime atoms for far longer, but 13.0 is
    // the floor this project tests against.
    static double minimumVersion();

    // <app dir>/exiftool/exiftool[.exe] - where CMake installs the vendored copy.
    static QString bundledPath();

private:
    static QString queryVersion(const QString& executable, QString* error);
};
