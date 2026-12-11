#pragma once

#include <string>

#include <guik/guik.hpp>

class AppController;

namespace ege {

/// Houses all modal guik::Dialog overlays: Settings, Rename Presets, Export Confirm,
/// Export Progress (overall + large-file sub-bar), and Alert messages.
class DialogsView {
public:
    DialogsView(guik::ApplicationContext& app, guik::Window* win,
                guik::Widget* overlayRoot, AppController& controller);

    void openSettings();
    void openRenamePresets();
    void openExportConfirm();
    void syncExportProgress();
    void showAlert(const std::string& title, const std::string& message);
    void refreshTexts();

private:
    void rebuildPresetList();

    guik::ApplicationContext& m_app;
    guik::Window* m_win = nullptr;
    AppController& m_ctrl;

    // 1. Settings Dialog
    guik::Dialog* m_settingsDlg = nullptr;
    guik::Label* m_themeLbl = nullptr;
    guik::SegmentedButton* m_themeSeg = nullptr;
    guik::Label* m_langLbl = nullptr;
    guik::DropdownList* m_langDrop = nullptr;
    guik::Checkbox* m_qtUtcChk = nullptr;
    guik::Label* m_exifLbl = nullptr;
    guik::PathPicker* m_exifPicker = nullptr;
    guik::Label* m_versionLbl = nullptr;

    // 2. Rename Preset Manager Dialog
    guik::Dialog* m_presetDlg = nullptr;
    guik::Listbox* m_presetList = nullptr;
    guik::Textbox* m_presetNameBox = nullptr;
    guik::Textbox* m_presetMaskBox = nullptr;
    guik::Label* m_presetErrLbl = nullptr;
    guik::Button* m_presetAddBtn = nullptr;
    guik::Button* m_presetDelBtn = nullptr;

    // 3. Export Confirm Dialog
    guik::Dialog* m_confirmDlg = nullptr;

    // 4. Export Progress Dialog
    guik::Dialog* m_progressDlg = nullptr;
    guik::Label* m_progFileLbl = nullptr;
    guik::ProgressBar* m_progOverall = nullptr;
    guik::ProgressBar* m_progSingle = nullptr;

    // 5. Alert / Summary Dialog
    guik::Dialog* m_alertDlg = nullptr;

    bool m_syncing = false;
};

}  // namespace ege
