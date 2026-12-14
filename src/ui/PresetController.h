#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include <guik/core/signal.hpp>

#include "core/AppSettings.h"
#include "core/MetadataChange.h"
#include "core/PrivacyChange.h"
#include "imaging/WatermarkRenderer.h"
#include "ui/AppLibExport.h"

class FileGridModel;

namespace ege {

/// Manages factory/user rename presets and user workflow presets.
class APPLIB_EXPORT PresetController {
public:
    using RecordFn = std::function<void(std::string desc, std::function<void()> apply)>;

    [[nodiscard]] std::vector<RenamePreset> factoryRenamePresets() const;
    [[nodiscard]] std::vector<RenamePreset> userRenamePresets() const;
    void addUserRenamePreset(const std::string& name, const std::string& mask);
    void updateUserRenamePreset(int index, const std::string& name, const std::string& mask);
    void deleteUserRenamePreset(int index);

    [[nodiscard]] std::vector<WorkflowPreset> userWorkflowPresets() const;
    void saveWorkflowPreset(const std::string& name,
                            bool includeRename,
                            const std::string& renameMask,
                            bool includeMetadata,
                            const MetadataChange& metadata,
                            bool includePrivacy,
                            const PrivacyChange& privacy,
                            bool includeWatermark,
                            const WatermarkRenderer::Options& watermark);
    void deleteWorkflowPreset(int index);
    bool applyWorkflowPreset(int index,
                             FileGridModel* model,
                             const std::vector<uint64_t>& targets,
                             WatermarkRenderer::Options& draftWatermark,
                             const RecordFn& recordEdit);

    guik::Signal<> onUserRenamePresetsChanged;
    guik::Signal<> onUserWorkflowPresetsChanged;
};

}  // namespace ege
