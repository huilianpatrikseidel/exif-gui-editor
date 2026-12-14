#pragma once

#include <string>
#include <vector>

#include "common/DateTime.h"
#include "core/CoreLibExport.h"
#include "core/MediaFile.h"
#include "core/MetadataChange.h"
#include "core/PrivacyChange.h"
#include "exiftool/ExifToolCommand.h"
#include "geo/GeoPoint.h"

// Translates a planned change into the exact ExifTool command for one file.
//
// Invariants (CONTRIBUTING.md):
//   - Every tag list is empirically measured against ExifTool 13.59.
//   - Deletions (Privacy) ALWAYS come BEFORE writes (Metadata / Date).
//   - QuickTimeUTC=1 separates UTC QuickTime atoms from local UserData/XMP.
class CORELIB_EXPORT TagRecipe {
public:
    struct Options {
        bool quickTimeUtc = true;
        bool overwriteInPlace = true;
        std::string destinationDirectory;

        // Also stamp filesystem timestamps
        bool setFileModified = false;
        bool setFileCreated = false;

        bool preserveFileModified = false;
        bool createBackup = false;
        bool writeToSidecar = false;

        // Rename options (mask passed verbatim to -d)
        std::string renameMask;
        std::string renameSourceTag;

        // Location options
        std::string geoTrackFile;
        GeoPoint geoPosition;
        int geoMaxInterpolationSecs = 1800;
        int geoMaxExtrapolationSecs = 1800;

        // Descriptive metadata & privacy
        MetadataChange metadata;
        PrivacyChange privacy;

        // Copy all tags from an original source file (used after watermark baking)
        std::string copyTagsFromFile;
    };

    static ExifToolCommand forFile(const MediaFile& file, const ege::DateTime& when,
                                   const Options& options);

    static std::vector<std::string> photoDateTags();
    static std::vector<std::string> videoDateTags();
    static std::vector<std::string> copyrightTags(bool isVideo);
    static std::vector<std::string> creatorTags(bool isVideo);
    static std::vector<std::string> creditTags(bool isVideo);
    static std::vector<std::string> captionTags(bool isVideo);
    static std::vector<std::string> keywordTags(bool isVideo);
    static std::vector<std::string> timeZoneOffsetTags(bool isVideo);
    static std::vector<std::string> cameraIdentityTags(bool isVideo);
    static std::vector<std::string> gpsRemovalArguments(bool isVideo);

    static std::string formatDateTime(const ege::DateTime& when);
};
