#pragma once

#include <functional>
#include <memory>

#include <guik/guik.hpp>

class AppController;

namespace ege {

class FileInspectorSection;
class DateOptionsSection;
class RenameOptionsSection;
class MetadataOptionsSection;
class PrivacyOptionsSection;

/// Workspace 1 ("1. Gallery") right inspector: Workflow presets + 5 modular sections + summary footer.
class OptionsColumnView {
public:
    OptionsColumnView(guik::ApplicationContext& app,
                      guik::Widget* parent,
                      AppController& controller,
                      std::function<void()> onRequestOpenExport,
                      std::function<void()> onRequestManagePresets,
                      std::function<void()> onRequestManageWorkflows = {});
    ~OptionsColumnView();

    void syncFromController();
    void refreshTexts();

private:
    void rebuildWorkflowDropdown();

    AppController& m_ctrl;
    std::function<void()> m_onRequestOpenExport;
    std::function<void()> m_onRequestManageWorkflows;

    guik::Container* m_root = nullptr;
    guik::ScrollView* m_scroll = nullptr;
    guik::DropdownList* m_wfPresetDrop = nullptr;
    guik::Button* m_wfManageBtn = nullptr;

    std::unique_ptr<FileInspectorSection> m_inspectorSec;
    std::unique_ptr<DateOptionsSection> m_dateSec;
    std::unique_ptr<RenameOptionsSection> m_renameSec;
    std::unique_ptr<MetadataOptionsSection> m_metadataSec;
    std::unique_ptr<PrivacyOptionsSection> m_privacySec;

    guik::Label* m_summaryLbl = nullptr;
    guik::Button* m_reviewExportBtn = nullptr;

    bool m_syncing = false;
};

}  // namespace ege
