#pragma once

#include <functional>
#include <string>
#include <vector>

#include <guik/guik.hpp>

class AppController;

namespace ege {

/// Batch rename pattern & preset section.
class RenameOptionsSection {
public:
    RenameOptionsSection(guik::ApplicationContext& app,
                         guik::Widget* host,
                         AppController& controller,
                         std::function<void()> onRequestManagePresets);

    void refreshTexts();
    void syncFromController();

private:
    void rebuildPresetDropdown();

    AppController& m_ctrl;
    std::function<void()> m_onRequestManagePresets;

    guik::CollapsibleSection* m_secRename = nullptr;
    guik::DropdownList* m_presetDrop = nullptr;
    guik::Button* m_managePresetsBtn = nullptr;
    guik::Textbox* m_renameMaskBox = nullptr;
    guik::Label* m_renameErrLbl = nullptr;
    guik::Label* m_renameTokensLbl = nullptr;
    std::vector<std::string> m_presetMasks;
    bool m_syncing = false;
};

}  // namespace ege
