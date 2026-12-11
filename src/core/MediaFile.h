#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "common/DateTime.h"
#include "core/CoreLibExport.h"
#include "geo/GeoPoint.h"

struct CORELIB_EXPORT MediaFile {
    enum class Kind {
        Unknown,
        Photo,
        Video,
        ReadOnly,  // MKV, WebM, AVI, etc. — ExifTool reads them but cannot write them
    };

    std::string path;
    int64_t sizeBytes = 0;
    Kind kind = Kind::Unknown;

    ege::DateTime captureTime;
    std::string captureTimeSource;  // tag name it came from, e.g. "DateTimeOriginal"
    GeoPoint position;
    std::string cameraMake;
    std::string cameraModel;

    // Technical EXIF / media details for inspector
    int imageWidth = 0;
    int imageHeight = 0;
    std::string lensModel;
    std::string focalLength;
    std::string aperture;
    std::string exposureTime;
    std::string iso;

    // Descriptive fields read from the file or sidecar
    std::string copyright;
    std::string creator;
    std::string credit;
    std::string caption;
    std::vector<std::string> keywords;

    // Non-destructive XMP sidecar association
    bool hasSidecar = false;
    std::string sidecarPath;

    bool metadataLoaded = false;
    std::string error;

    bool preflightChecked = false;
    std::string preflightProblem;

    [[nodiscard]] bool isWritable() const {
        return kind == Kind::Photo || kind == Kind::Video;
    }

    [[nodiscard]] std::string fileName() const;

    static Kind kindForPath(const std::string& path);
    static std::vector<std::string> photoExtensions();
    static std::vector<std::string> videoExtensions();
    static std::vector<std::string> readOnlyExtensions();
    static std::vector<std::string> allExtensions();
};
