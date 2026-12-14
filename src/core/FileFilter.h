#pragma once

#include <string>

#include "common/DateTime.h"
#include "core/CoreLibExport.h"
#include "core/MediaFile.h"

struct CORELIB_EXPORT FileFilter {
    enum class Kinds {
        Everything,
        PhotosOnly,
        VideosOnly,
    };

    enum class GpsFilter {
        Everything,
        WithGps,
        MissingGps,
    };

    Kinds kinds = Kinds::Everything;
    GpsFilter gps = GpsFilter::Everything;
    std::string camera;
    std::string nameContains;
    ege::Date from;  // inclusive; invalid means unbounded
    ege::Date to;    // inclusive; invalid means unbounded

    [[nodiscard]] bool isNoop() const {
        return kinds == Kinds::Everything && gps == GpsFilter::Everything &&
               camera.empty() && nameContains.empty() && !from.isValid() && !to.isValid();
    }

    [[nodiscard]] bool accepts(const MediaFile& file) const;
    static std::string cameraOf(const MediaFile& file);
};

struct CORELIB_EXPORT FileSortOrder {
    enum class Field {
        Path,
        CaptureDate,
        Name,
        Size,
        HasGps,
    };

    Field field = Field::Path;
    bool ascending = true;

    [[nodiscard]] bool operator==(const FileSortOrder& o) const noexcept {
        return field == o.field && ascending == o.ascending;
    }
    [[nodiscard]] bool operator!=(const FileSortOrder& o) const noexcept { return !(*this == o); }
};
