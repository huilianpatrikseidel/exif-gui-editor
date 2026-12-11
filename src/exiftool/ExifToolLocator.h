#pragma once

#include <string>

#include "exiftool/ExifToolLibExport.h"

// Finds a usable ExifTool executable.
//
// Search order:
//   1. An explicit path from Settings (if set).
//   2. The copy bundled beside the application in exiftool/.
//   3. Whatever is on PATH.
//
// Each candidate is probed with `-ver` and checked against the minimum version
// that guarantees 64-bit QuickTime support and UTF-8 filename handling.
class EXIFTOOLLIB_EXPORT ExifToolLocator {
public:
    struct Result {
        std::string executable;
        std::string version;
        std::string error;

        [[nodiscard]] bool ok() const { return !executable.empty() && error.empty(); }
    };

    static Result locate(const std::string& configuredOverride = {});

    // Exposed so Settings can validate a user-chosen path directly.
    static std::string queryVersion(const std::string& executable, std::string* error = nullptr);

    // Where a bundled copy would live relative to the current executable.
    static std::string bundledPath();

    static double minimumVersion();
};
