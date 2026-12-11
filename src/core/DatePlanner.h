#pragma once

#include <string>
#include <vector>

#include "common/DateTime.h"
#include "core/CoreLibExport.h"
#include "core/DateChange.h"
#include "core/MediaFile.h"

class CORELIB_EXPORT DatePlanner {
public:
    struct Plan {
        std::string path;
        ege::DateTime currentTime;
        ege::DateTime newTime;
        bool willChange = false;
        std::string skipReason;
    };

    static std::vector<Plan> plan(const std::vector<MediaFile>& files,
                                  const DateChange& change);
};
