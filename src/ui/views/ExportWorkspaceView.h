#pragma once

#include <functional>
#include <vector>

#include <guik/guik.hpp>

#include "ui/FileGridModel.h"

class AppController;

namespace ege {

/// Workspace 4 ("4. Export"): Visual Before -> After review DataTable + dedicated Output inspector + Export CTA.
class ExportWorkspaceView {
public:
    ExportWorkspaceView(guik::ApplicationContext& app,
                        guik::Window* win,
                        guik::Widget* parent,
                        AppController& controller,
                        std::function<void()> onRequestExportConfirm);

    [[nodiscard]] guik::Widget* root() const noexcept { return m_root; }
    void syncSelection();
    void syncFromController();
    void refreshTexts();

private:
    guik::ApplicationContext& m_app;
    guik::Window* m_win = nullptr;
    AppController& m_ctrl;
    std::function<void()> m_onRequestExportConfirm;

    guik::Widget* m_root = nullptr;

    // Left: Review Header + Before -> After DataTable
    guik::Label* m_headerTitleLbl = nullptr;
    guik::Label* m_headerStatsLbl = nullptr;
    guik::DataTable* m_table = nullptr;

    // Right: Dedicated Output Inspector + Export Footer
    guik::Label* m_secTitleLbl = nullptr;
    guik::PathPicker* m_destPicker = nullptr;
    guik::Button* m_destClearBtn = nullptr;
    guik::Checkbox* m_chkRemoveOrig = nullptr;
    guik::Checkbox* m_chkBackup = nullptr;
    guik::Checkbox* m_chkPreserveMod = nullptr;
    guik::Checkbox* m_chkSidecar = nullptr;

    guik::Label* m_summaryLbl = nullptr;
    guik::Button* m_exportBtn = nullptr;

    bool m_syncing = false;
};

}  // namespace ege
