#pragma once

#include <string>
#include <vector>

#include "core/BatchRunner.h"
#include "core/DatePlanner.h"
#include "core/FileFilter.h"
#include "core/MediaFile.h"
#include "core/TagRecipe.h"
#include "geo/GeoPoint.h"
#include "geo/GeoResolver.h"
#include "ui/AppLibExport.h"
#include "ui/FileEditState.h"

namespace ege {

/// Pure planning & batch construction service extracted from FileGridModel.
class APPLIB_EXPORT BatchPlanBuilder {
public:
    struct GeoPlanOutput {
        std::vector<GeoResolver::Result> results;
        std::vector<GeoPoint> routePoints;
        bool routeDashed = true;
        std::string trackError;
    };

    struct RenamePlanOutput {
        std::vector<std::string> newNames;
        std::vector<size_t> seqNumbers;
    };

    [[nodiscard]] static GeoPlanOutput computeGeo(
        const std::vector<MediaFile>& files,
        const std::vector<FileEditState>& edits,
        const std::vector<DatePlanner::Plan>& plans,
        const std::vector<size_t>& orderedRows,
        const FileFilter& filter);

    [[nodiscard]] static RenamePlanOutput computeRenamePlans(
        const std::vector<MediaFile>& files,
        const std::vector<FileEditState>& edits,
        const std::vector<DatePlanner::Plan>& plans,
        const std::vector<size_t>& orderedRows,
        const FileFilter& filter);

    [[nodiscard]] static bool rowWillChange(
        size_t row,
        const std::vector<MediaFile>& files,
        const std::vector<FileEditState>& edits,
        const std::vector<DatePlanner::Plan>& plans,
        const std::vector<GeoResolver::Result>& geoResults,
        const std::vector<std::string>& newNames,
        const FileFilter& filter);

    [[nodiscard]] static std::vector<BatchRunner::Item> buildBatch(
        const std::vector<MediaFile>& files,
        const std::vector<FileEditState>& edits,
        const std::vector<DatePlanner::Plan>& plans,
        const std::vector<GeoResolver::Result>& geoResults,
        const std::vector<std::string>& newNames,
        const std::vector<size_t>& orderedRows,
        const std::vector<size_t>& seqNumbers,
        const FileFilter& filter,
        const TagRecipe::Options& options);
};

}  // namespace ege
