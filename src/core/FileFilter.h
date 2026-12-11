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

    Kinds kinds = Kinds::Everything;
    std::string camera;
    std::string nameContains;
    ege::Date from;  // inclusive; invalid means unbounded
    ege::Date to;    // inclusive; invalid means unbounded

    [[nodiscard]] bool isNoop() const {
        return kinds == Kinds::Everything && camera.empty() &&
               nameContains.empty() && !from.isValid() && !to.isValid();
    }

    [[nodiscard]] bool accepts(const MediaFile& file) const;
    static std::string cameraOf(const MediaFile& file);
};
