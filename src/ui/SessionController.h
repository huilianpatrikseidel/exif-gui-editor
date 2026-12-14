#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "core/FileFilter.h"
#include "ui/AppLibExport.h"

class FileGridModel;

namespace ege {

/// Provides stateless session, status formatting, ExifTool probe, and attribute copy helpers.
class APPLIB_EXPORT SessionController {
public:
    struct ExifToolInfo {
        std::string status;
        std::string tooltip;
    };

    [[nodiscard]] static ExifToolInfo probeExifTool(const std::string& configuredPath);
    [[nodiscard]] static std::vector<std::string> normalizeInputPaths(
        const std::vector<std::string>& rawPaths);

    [[nodiscard]] static std::string summaryText(const FileGridModel& model);
    [[nodiscard]] static std::string statusText(const FileGridModel& model, size_t selectedCount);
    [[nodiscard]] static std::string filterStatus(const FileGridModel& model, const FileFilter& filter);

    static bool buildCopyAttributeTargets(const FileGridModel& model,
                                          uint64_t sourceId,
                                          const std::vector<uint64_t>& activeTargets,
                                          std::vector<uint64_t>& outTargets);

    static void applyCopyAttributes(
        FileGridModel& model,
        uint64_t sourceId,
        const std::vector<uint64_t>& targets,
        const std::function<uint64_t(const std::vector<uint64_t>&, bool)>& allocateDateGroup,
        bool copyDate,
        bool copyGps,
        bool copyMetadata);
};

}  // namespace ege
