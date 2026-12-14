#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "core/CoreLibExport.h"
#include "core/MediaFile.h"

class CORELIB_EXPORT PreflightCheck {
public:
    enum class Verdict {
        Ok,
        Missing,
        UnsupportedFormat,
        FragmentedContainer,
        OffsetPromotionNeeded,
    };

    struct Result {
        Verdict verdict = Verdict::Ok;
        std::string explanation;

        [[nodiscard]] bool ok() const { return verdict == Verdict::Ok; }
    };

    struct SpaceCheck {
        bool ok = true;
        int64_t required = 0;
        int64_t available = 0;
        std::string explanation;
    };

    static Result inspect(const MediaFile& file);
    static SpaceCheck checkSpace(const std::vector<MediaFile>& files,
                                 const std::string& destinationDirectory = {},
                                 bool includeBackups = false);
    static std::string describe(Verdict verdict);
};
