#include "ui/PresetController.h"

#include <algorithm>

#include "common/I18n.h"
#include "common/Utf8.h"
#include "ui/FileGridModel.h"

namespace ege {

std::vector<RenamePreset> PresetController::factoryRenamePresets() const {
    return {
        {tr("AppController", "Date & Time - Original Name"), "%Y-%m-%d %H-%M-%S - %f%-c.%e"},
        {tr("AppController", "Date & Time (YYYY-MM-DD_HH-mm-ss)"), "%Y-%m-%d_%H-%M-%S%-c.%e"},
        {tr("AppController", "Compact Date (YYYYMMDD_HHMMSS)"), "%Y%m%d_%H%M%S_%f%-c.%e"},
        {tr("AppController", "Date Only (YYYY-MM-DD)"), "%Y-%m-%d_%f%-c.%e"},
        {tr("AppController", "Original Name - Date & Time"), "%f_%Y-%m-%d_%H-%M-%S%-c.%e"},
        {tr("AppController", "Sequence - Original Name (001)"), "%03n - %f%-c.%e"},
    };
}

std::vector<RenamePreset> PresetController::userRenamePresets() const {
    return AppSettings::instance().userRenamePresets();
}

void PresetController::addUserRenamePreset(const std::string& name, const std::string& mask) {
    const std::string n = trim(name);
    const std::string m = trim(mask);
    if (n.empty() || m.empty()) return;
    auto list = AppSettings::instance().userRenamePresets();
    list.push_back({n, m});
    AppSettings::instance().setUserRenamePresets(list);
    onUserRenamePresetsChanged.emit();
}

void PresetController::updateUserRenamePreset(int index, const std::string& name, const std::string& mask) {
    auto list = AppSettings::instance().userRenamePresets();
    if (index < 0 || static_cast<size_t>(index) >= list.size()) return;
    const std::string n = trim(name);
    const std::string m = trim(mask);
    if (n.empty() || m.empty()) return;
    list[static_cast<size_t>(index)] = {n, m};
    AppSettings::instance().setUserRenamePresets(list);
    onUserRenamePresetsChanged.emit();
}

void PresetController::deleteUserRenamePreset(int index) {
    auto list = AppSettings::instance().userRenamePresets();
    if (index < 0 || static_cast<size_t>(index) >= list.size()) return;
    list.erase(list.begin() + index);
    AppSettings::instance().setUserRenamePresets(list);
    onUserRenamePresetsChanged.emit();
}

std::vector<WorkflowPreset> PresetController::userWorkflowPresets() const {
    return AppSettings::instance().userWorkflowPresets();
}

void PresetController::saveWorkflowPreset(const std::string& name,
                                          bool includeRename,
                                          const std::string& renameMask,
                                          bool includeMetadata,
                                          const MetadataChange& metadata,
                                          bool includePrivacy,
                                          const PrivacyChange& privacy,
                                          bool includeWatermark,
                                          const WatermarkRenderer::Options& watermark) {
    const std::string trimmed = trim(name);
    if (trimmed.empty()) return;
    WorkflowPreset wp;
    wp.name = trimmed;
    if (includeRename) {
        wp.applyRename = true;
        wp.renameMask = renameMask;
    }
    if (includeMetadata) {
        wp.applyMetadata = true;
        wp.metadata = metadata;
    }
    if (includePrivacy) {
        wp.applyPrivacy = true;
        wp.privacy = privacy;
    }
    if (includeWatermark) {
        wp.applyWatermark = true;
        wp.watermarkEnabled = watermark.enabled;
        wp.watermarkText = watermark.text;
        wp.watermarkPosition = static_cast<int>(watermark.position);
        wp.watermarkSizePercent = watermark.sizePercent;
        wp.watermarkOpacity = watermark.opacity;
        wp.watermarkDropShadow = watermark.dropShadow;
    }

    auto list = AppSettings::instance().userWorkflowPresets();
    auto it = std::find_if(list.begin(), list.end(), [&](const WorkflowPreset& existing) {
        return existing.name == wp.name;
    });
    if (it != list.end()) *it = std::move(wp);
    else list.push_back(std::move(wp));
    AppSettings::instance().setUserWorkflowPresets(list);
    onUserWorkflowPresetsChanged.emit();
}

void PresetController::deleteWorkflowPreset(int index) {
    auto list = AppSettings::instance().userWorkflowPresets();
    if (index < 0 || static_cast<size_t>(index) >= list.size()) return;
    list.erase(list.begin() + index);
    AppSettings::instance().setUserWorkflowPresets(list);
    onUserWorkflowPresetsChanged.emit();
}

bool PresetController::applyWorkflowPreset(int index,
                                           FileGridModel* model,
                                           const std::vector<uint64_t>& targets,
                                           WatermarkRenderer::Options& draftWatermark,
                                           const RecordFn& recordEdit) {
    const auto list = AppSettings::instance().userWorkflowPresets();
    if (index < 0 || static_cast<size_t>(index) >= list.size() || !model) return false;
    const WorkflowPreset wp = list[static_cast<size_t>(index)];

    recordEdit(
        arg1(tr("History", "Apply preset: %1"), wp.name),
        [model, wp, targets, &draftWatermark]() {
            if (wp.applyRename) {
                model->setRenameMaskForTargets(wp.renameMask, targets);
            }
            if (wp.applyMetadata) {
                model->setMetadataChangeForTargets(wp.metadata, targets);
            }
            if (wp.applyPrivacy) {
                model->setPrivacyChangeForTargets(wp.privacy, targets);
            }
            if (wp.applyWatermark) {
                WatermarkRenderer::Options wm = draftWatermark;
                wm.enabled = wp.watermarkEnabled;
                wm.text = wp.watermarkText;
                wm.position = static_cast<WatermarkRenderer::Position>(std::clamp(wp.watermarkPosition, 0, 8));
                wm.sizePercent = wp.watermarkSizePercent;
                wm.opacity = wp.watermarkOpacity;
                wm.dropShadow = wp.watermarkDropShadow;
                draftWatermark = wm;
                model->setWatermarkOptionsForTargets(wm, targets);
            }
        });
    return true;
}

}  // namespace ege
