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

    enum class EditStatusFilter {
        Everything,
        ModifiedOnly,
        UnchangedOnly,
    };

    Kinds kinds = Kinds::Everything;
    GpsFilter gps = GpsFilter::Everything;
    EditStatusFilter editStatus = EditStatusFilter::Everything;
    std::string camera;
    std::string nameContains;
    ege::Date from;  // inclusive; invalid means unbounded
    ege::Date to;    // inclusive; invalid means unbounded
    // Reserved meta-filter slots for upcoming v1.x releases (stars, color labels).
    int minRating = 0;
    std::string colorLabel;

    [[nodiscard]] bool isNoop() const {
        return kinds == Kinds::Everything && gps == GpsFilter::Everything &&
               editStatus == EditStatusFilter::Everything &&
               camera.empty() && nameContains.empty() && !from.isValid() && !to.isValid() &&
               minRating <= 0 && colorLabel.empty();
    }

    [[nodiscard]] int activeFilterCount() const noexcept {
        int count = 0;
        if (kinds != Kinds::Everything) ++count;
        if (gps != GpsFilter::Everything) ++count;
        if (editStatus != EditStatusFilter::Everything) ++count;
        if (!camera.empty()) ++count;
        if (!nameContains.empty()) ++count;
        if (from.isValid() || to.isValid()) ++count;
        if (minRating > 0) ++count;
        if (!colorLabel.empty()) ++count;
        return count;
    }

    /// Evaluates persistent/content attribute filters only (used by Export/BatchPlanBuilder).
    [[nodiscard]] bool acceptsAttributes(const MediaFile& file) const;

    /// Evaluates all meta-filter criteria, including pending edit triage status.
    [[nodiscard]] bool accepts(const MediaFile& file, bool rowWillChange = false) const;

    static std::string cameraOf(const MediaFile& file);
};

struct FileSortOrder {
    enum class Field {
        Path,
        CaptureDate,
        Name,
        Size,
        HasGps,
        Custom,
    };

    Field field = Field::Path;
    bool ascending = true;

    [[nodiscard]] bool operator==(const FileSortOrder& o) const noexcept {
        return field == o.field && ascending == o.ascending;
    }
    [[nodiscard]] bool operator!=(const FileSortOrder& o) const noexcept { return !(*this == o); }
};
