#include "ui/views/DialogsView.h"

#include "common/I18n.h"
#include "common/Utf8.h"
#include "core/AppSettings.h"
#include "core/RenameMask.h"
#include "ui/AppController.h"

#include <algorithm>

namespace ege {

DialogsView::DialogsView(guik::ApplicationContext& app, guik::Window* win,
                         guik::Widget* overlayRoot, AppController& controller,
                         std::function<void()> onCheckUpdates)
    : m_app(app), m_win(win), m_ctrl(controller), m_onCheckUpdates(std::move(onCheckUpdates)) {
    // --- 1. Settings Dialog --------------------------------------------------
    m_settingsDlg = overlayRoot->emplaceChild<guik::Dialog>("", &app);
    m_settingsDlg->setDialogWidth(560.0f);
    {
        auto* b = m_settingsDlg->bodyHost();
        b->style().direction = guik::FlexDirection::Column;
        b->style().gap = 6.0f;

        m_appearance = b->emplaceChild<guik::AppearanceSettingsSection>(&app);
        m_appearance->style().flex_shrink = 0.0f;
        m_appearance->onThemeModeChanged.connect([this](std::string_view mode) {
            if (!m_syncing) m_ctrl.setTheme(std::string(mode));
        });
        m_appearance->onAppearanceChanged.connect([this]() {
            if (m_syncing) return;
            AppSettings::instance().setAppearanceJson(m_app.theme().toJson());
            if (m_win) m_win->requestRepaint();
        });

        m_langLbl = b->emplaceChild<guik::Label>("", &app);
        m_langLbl->setRole(guik::TextRole::FieldLabel);
        m_langDrop = b->emplaceChild<guik::DropdownList>(&app);
        m_langDrop->style().height = 32.0f;
        m_langDrop->onSelectionChanged.connect([this](size_t idx, std::string_view) {
            if (m_syncing) return;
            static constexpr const char* kLangs[3] = {"system", "en", "pt_BR"};
            m_ctrl.setLanguage(kLangs[idx % 3]);
        });

        m_qtUtcChk = b->emplaceChild<guik::Checkbox>("", &app);
        m_qtUtcChk->onValueChanged.connect([this](guik::CheckState st) {
            if (!m_syncing) m_ctrl.setQuickTimeUtc(st == guik::CheckState::Checked);
        });

        auto* updRow = b->emplaceChild<guik::Widget>(&app);
        updRow->style().direction = guik::FlexDirection::Row;
        updRow->style().align_items = guik::AlignItems::Center;
        updRow->style().gap = 8.0f;
        m_autoUpdateChk = updRow->emplaceChild<guik::Checkbox>("", &app);
        m_autoUpdateChk->style().flex_grow = 1.0f;
        m_autoUpdateChk->onValueChanged.connect([this](guik::CheckState st) {
            if (!m_syncing) AppSettings::instance().setAutoCheckUpdates(st == guik::CheckState::Checked);
        });
        m_checkUpdateBtn = updRow->emplaceChild<guik::Button>("", guik::ButtonVariant::Secondary, &app);
        m_checkUpdateBtn->onClick.connect([this]() {
            if (m_settingsDlg) m_settingsDlg->close();
            if (m_onCheckUpdates) m_onCheckUpdates();
        });

        m_exifLbl = b->emplaceChild<guik::Label>("", &app);
        m_exifLbl->setRole(guik::TextRole::FieldLabel);
        auto* exRow = b->emplaceChild<guik::Widget>(&app);
        exRow->style().direction = guik::FlexDirection::Row;
        exRow->style().height = 34.0f;
        exRow->style().gap = 6.0f;
        m_exifPicker = exRow->emplaceChild<guik::PathPicker>("", &app);
        m_exifPicker->style().flex_grow = 1.0f;
        m_exifPicker->onBrowseRequested.connect([this]() {
            std::vector<guik::FileDialogFilter> filters{{"All files", "*"}};
#if defined(_WIN32)
            filters.insert(filters.begin(), {"Executables", "exe"});
#endif
            guik::FileDialogs::openFiles(
                m_app, m_win, filters, false, {},
                [this](std::vector<std::string> files) {
                    if (!files.empty()) {
                        m_ctrl.setExifToolPath(files.front());
                        m_exifPicker->setPath(files.front(), false);
                    }
                });
        });
        auto* exClear = exRow->emplaceChild<guik::Button>("", guik::ButtonVariant::Ghost, &app);
        exClear->setIconOnly("close");
        exClear->style().width = 32.0f;
        exClear->onClick.connect([this]() {
            m_ctrl.setExifToolPath({});
            m_exifPicker->setPath({}, false);
        });

        m_versionLbl = b->emplaceChild<guik::Label>("", &app);
        m_versionLbl->setRole(guik::TextRole::MonoValue);
        m_versionLbl->setMuted(true);

        m_settingsDlg->onConfirmed.connect([this](bool) { m_settingsDlg->close(); });
    }

    // --- 2. Rename Preset Manager Dialog -------------------------------------
    m_presetDlg = overlayRoot->emplaceChild<guik::Dialog>("", &app);
    m_presetDlg->setDialogSize(480.0f, 344.0f);
    {
        auto* b = m_presetDlg->bodyHost();
        b->style().direction = guik::FlexDirection::Column;
        b->style().gap = 8.0f;

        m_presetList = b->emplaceChild<guik::Listbox>(&app);
        m_presetList->style().height = 112.0f;
        m_presetList->onSelectionChanged.connect([this](size_t idx) {
            const auto list = m_ctrl.userRenamePresets();
            const bool valid = (idx < list.size());
            if (m_presetDelBtn) m_presetDelBtn->setEnabled(valid);
            if (valid) {
                m_presetNameBox->setText(list[idx].name, false);
                m_presetMaskBox->setText(list[idx].mask, false);
            }
        });

        m_presetNameBox = b->emplaceChild<guik::Textbox>("", &app);
        m_presetNameBox->setClearable(true);

        m_presetMaskBox = b->emplaceChild<guik::Textbox>("", &app);
        m_presetMaskBox->setMonospace(true);
        m_presetMaskBox->setClearable(true);
        m_presetMaskBox->onValueChanged.connect([this](std::string_view m) {
            const RenameMask check{std::string(m)};
            m_presetErrLbl->setText(check.error());
            m_presetErrLbl->setVisible(!check.isValid() && !m.empty());
        });

        m_presetErrLbl = b->emplaceChild<guik::Label>("", &app);
        m_presetErrLbl->setRole(guik::TextRole::Body);
        m_presetErrLbl->setVisible(false);

        auto* actRow = b->emplaceChild<guik::Widget>(&app);
        actRow->style().direction = guik::FlexDirection::Row;
        actRow->style().gap = 8.0f;
        m_presetAddBtn = actRow->emplaceChild<guik::Button>("", guik::ButtonVariant::Primary, &app);
        m_presetAddBtn->style().flex_grow = 1.0f;
        m_presetAddBtn->onClick.connect([this]() {
            const RenameMask check(m_presetMaskBox->text());
            if (!check.isValid()) {
                m_presetErrLbl->setText(check.error());
                m_presetErrLbl->setVisible(true);
                return;
            }
            m_ctrl.addUserRenamePreset(m_presetNameBox->text(), m_presetMaskBox->text());
            m_presetNameBox->setText({}, false);
            m_presetMaskBox->setText({}, false);
            rebuildPresetList();
        });
        m_presetDelBtn = actRow->emplaceChild<guik::Button>("", guik::ButtonVariant::Danger, &app);
        m_presetDelBtn->style().width = 110.0f;
        m_presetDelBtn->onClick.connect([this]() {
            const auto list = m_ctrl.userRenamePresets();
            const size_t idx = m_presetList->selectedIndex();
            if (idx < list.size()) {
                m_ctrl.deleteUserRenamePreset(static_cast<int>(idx));
                rebuildPresetList();
            }
        });

        m_presetDlg->onConfirmed.connect([this](bool) { m_presetDlg->close(); });
    }

    // --- 3. Export Confirm Dialog --------------------------------------------
    m_confirmDlg = overlayRoot->emplaceChild<guik::Dialog>("", &app);
    m_confirmDlg->setDialogSize(480.0f, 240.0f);
    m_confirmDlg->onConfirmed.connect([this](bool ok) {
        m_confirmDlg->close();
        if (ok) m_ctrl.startExport();
    });

    // --- 4. Export Progress Dialog -------------------------------------------
    m_progressDlg = overlayRoot->emplaceChild<guik::Dialog>("", &app);
    m_progressDlg->setDialogSize(480.0f, 210.0f);
    m_progressDlg->setCloseOnBackdrop(false);
    {
        auto* b = m_progressDlg->bodyHost();
        b->style().direction = guik::FlexDirection::Column;
        b->style().gap = 10.0f;

        m_progFileLbl = b->emplaceChild<guik::Label>("", &app);
        m_progFileLbl->setRole(guik::TextRole::FieldLabel);
        m_progFileLbl->style().height = 22.0f;

        m_progOverall = b->emplaceChild<guik::ProgressBar>(&app);
        m_progOverall->style().height = 24.0f;

        m_progSingle = b->emplaceChild<guik::ProgressBar>(&app);
        m_progSingle->style().height = 20.0f;
        m_progSingle->setVisible(false);

        m_progressDlg->onConfirmed.connect([this](bool ok) {
            if (!ok) m_ctrl.cancelExport();
        });
    }

    // --- 5. Alert / Result Dialog --------------------------------------------
    m_alertDlg = overlayRoot->emplaceChild<guik::Dialog>("", &app);
    m_alertDlg->setDialogSize(460.0f, 220.0f);
    m_alertDlg->onConfirmed.connect([this](bool) { m_alertDlg->close(); });

    // --- 6. Workflow Preset Manager Dialog -----------------------------------
    m_wfDlg = overlayRoot->emplaceChild<guik::Dialog>("", &app);
    m_wfDlg->setDialogSize(500.0f, 384.0f);
    {
        auto* b = m_wfDlg->bodyHost();
        b->style().direction = guik::FlexDirection::Column;
        b->style().gap = 8.0f;

        m_wfList = b->emplaceChild<guik::Listbox>(&app);
        m_wfList->style().height = 112.0f;
        m_wfList->onSelectionChanged.connect([this](size_t idx) {
            const auto list = m_ctrl.userWorkflowPresets();
            const bool valid = (idx < list.size());
            if (m_wfApplyBtn) m_wfApplyBtn->setEnabled(valid);
            if (m_wfDelBtn) m_wfDelBtn->setEnabled(valid);
            if (valid && m_wfNameBox) {
                m_wfNameBox->setText(list[idx].name, false);
            }
        });

        m_wfNameBox = b->emplaceChild<guik::Textbox>("", &app);
        m_wfNameBox->setClearable(true);

        auto* chkRow = b->emplaceChild<guik::Widget>(&app);
        chkRow->style().direction = guik::FlexDirection::Row;
        chkRow->style().gap = 10.0f;
        m_wfChkRename = chkRow->emplaceChild<guik::Checkbox>("", &app);
        m_wfChkRename->setCheckState(guik::CheckState::Checked, false);
        m_wfChkMeta = chkRow->emplaceChild<guik::Checkbox>("", &app);
        m_wfChkMeta->setCheckState(guik::CheckState::Checked, false);

        auto* chkRow2 = b->emplaceChild<guik::Widget>(&app);
        chkRow2->style().direction = guik::FlexDirection::Row;
        chkRow2->style().gap = 10.0f;
        m_wfChkPrivacy = chkRow2->emplaceChild<guik::Checkbox>("", &app);
        m_wfChkPrivacy->setCheckState(guik::CheckState::Checked, false);
        m_wfChkWatermark = chkRow2->emplaceChild<guik::Checkbox>("", &app);
        m_wfChkWatermark->setCheckState(guik::CheckState::Checked, false);

        auto* actRow = b->emplaceChild<guik::Widget>(&app);
        actRow->style().direction = guik::FlexDirection::Row;
        actRow->style().gap = 8.0f;
        m_wfSaveBtn = actRow->emplaceChild<guik::Button>("", guik::ButtonVariant::Primary, &app);
        m_wfSaveBtn->style().flex_grow = 1.0f;
        m_wfSaveBtn->onClick.connect([this]() {
            const std::string name = m_wfNameBox ? m_wfNameBox->text() : std::string{};
            if (name.empty()) return;
            const bool r = m_wfChkRename && m_wfChkRename->checkState() == guik::CheckState::Checked;
            const bool m = m_wfChkMeta && m_wfChkMeta->checkState() == guik::CheckState::Checked;
            const bool p = m_wfChkPrivacy && m_wfChkPrivacy->checkState() == guik::CheckState::Checked;
            const bool w = m_wfChkWatermark && m_wfChkWatermark->checkState() == guik::CheckState::Checked;
            if (!r && !m && !p && !w) return;
            m_ctrl.saveCurrentAsWorkflowPreset(name, r, m, p, w);
            m_wfNameBox->setText({}, false);
            rebuildWorkflowList();
        });
        m_wfApplyBtn = actRow->emplaceChild<guik::Button>("", guik::ButtonVariant::Secondary, &app);
        m_wfApplyBtn->style().width = 96.0f;
        m_wfApplyBtn->onClick.connect([this]() {
            const auto list = m_ctrl.userWorkflowPresets();
            const size_t idx = m_wfList->selectedIndex();
            if (idx < list.size()) {
                m_ctrl.applyWorkflowPreset(static_cast<int>(idx));
                m_wfDlg->close();
            }
        });
        m_wfDelBtn = actRow->emplaceChild<guik::Button>("", guik::ButtonVariant::Danger, &app);
        m_wfDelBtn->style().width = 96.0f;
        m_wfDelBtn->onClick.connect([this]() {
            const auto list = m_ctrl.userWorkflowPresets();
            const size_t idx = m_wfList->selectedIndex();
            if (idx < list.size()) {
                m_ctrl.deleteWorkflowPreset(static_cast<int>(idx));
                rebuildWorkflowList();
            }
        });

        m_wfDlg->onConfirmed.connect([this](bool) { m_wfDlg->close(); });
    }

    refreshTexts();
}

void DialogsView::openSettings() {
    m_syncing = true;
    m_appearance->setThemeMode(m_ctrl.theme(), false);
    m_appearance->syncFromTheme();

    const std::string la = m_ctrl.language();
    m_langDrop->setSelectedIndex(la == "en" ? 1 : (la == "pt_BR" ? 2 : 0), false);
    m_langDrop->setOpen(false, false);

    m_qtUtcChk->setCheckState(m_ctrl.quickTimeUtc() ? guik::CheckState::Checked : guik::CheckState::Unchecked, false);
    if (m_autoUpdateChk) {
        m_autoUpdateChk->setCheckState(AppSettings::instance().autoCheckUpdates()
            ? guik::CheckState::Checked : guik::CheckState::Unchecked, false);
    }
    m_exifPicker->setPath(m_ctrl.exifToolPath(), false);
    m_versionLbl->setText("EXIF GUI Editor v" + m_ctrl.appVersion() + "  •  " + m_ctrl.exifToolStatus());
    m_syncing = false;
    m_settingsDlg->open();
}

void DialogsView::openRenamePresets() {
    rebuildPresetList();
    m_presetDlg->open();
}

void DialogsView::openWorkflowPresets() {
    rebuildWorkflowList();
    if (m_wfChkRename) m_wfChkRename->setCheckState(!m_ctrl.renameMask().empty() ? guik::CheckState::Checked : guik::CheckState::Unchecked, false);
    if (m_wfChkMeta) m_wfChkMeta->setCheckState(!m_ctrl.metadataChange().isNoop() ? guik::CheckState::Checked : guik::CheckState::Unchecked, false);
    if (m_wfChkPrivacy) m_wfChkPrivacy->setCheckState(!m_ctrl.privacyChange().isNoop() ? guik::CheckState::Checked : guik::CheckState::Unchecked, false);
    if (m_wfChkWatermark) m_wfChkWatermark->setCheckState(m_ctrl.hasWatermarkEdits() ? guik::CheckState::Checked : guik::CheckState::Unchecked, false);
    m_wfDlg->open();
}

void DialogsView::rebuildWorkflowList() {
    const auto list = m_ctrl.userWorkflowPresets();
    std::vector<std::string> items;
    items.reserve(list.size());
    for (const auto& wp : list) {
        std::vector<std::string> parts;
        if (wp.applyRename) parts.push_back(tr("OptionsColumn", "Rename"));
        if (wp.applyMetadata) parts.push_back(tr("OptionsColumn", "Metadata"));
        if (wp.applyPrivacy) parts.push_back(tr("OptionsColumn", "Privacy"));
        if (wp.applyWatermark) parts.push_back(tr("WatermarkWorkspace", "Watermark"));
        items.push_back(wp.name + (parts.empty() ? std::string{} : "  (" + join(parts, " · ") + ")"));
    }
    m_wfList->setItems(std::move(items));
    const bool valid = !list.empty() && m_wfList->selectedIndex() < list.size();
    if (m_wfApplyBtn) m_wfApplyBtn->setEnabled(valid);
    if (m_wfDelBtn) m_wfDelBtn->setEnabled(valid);
}

void DialogsView::rebuildPresetList() {
    const auto list = m_ctrl.userRenamePresets();
    std::vector<std::string> items;
    items.reserve(list.size());
    for (const auto& p : list) {
        items.push_back(p.name + "  (" + p.mask + ")");
    }
    m_presetList->setItems(std::move(items));
    if (m_presetDelBtn) {
        m_presetDelBtn->setEnabled(!list.empty() && m_presetList->selectedIndex() < list.size());
    }
}

void DialogsView::openExportConfirm() {
    const std::string msg = m_ctrl.exportConfirmation();
    m_confirmDlg->setTitle(tr("Main", "Confirm export"));
    m_confirmDlg->setBodyText(msg);
    m_confirmDlg->setButtons(tr("OptionsColumn", "Export"), tr("SettingsDialog", "Cancel"));
    m_confirmDlg->setDialogWidth(480.0f);
    m_confirmDlg->open();
}

void DialogsView::syncExportProgress() {
    if (m_ctrl.exporting()) {
        if (!m_progressDlg->isOpen()) m_progressDlg->open();
        const int done = m_ctrl.exportDone();
        const int total = std::max(1, m_ctrl.exportTotal());
        m_progFileLbl->setText(m_ctrl.exportCurrentFile());
        m_progOverall->setLabel(std::to_string(done) + " / " + std::to_string(total));
        m_progOverall->setProgress(static_cast<float>(done) / static_cast<float>(total));

        const double frac = m_ctrl.exportFileFraction();
        m_progSingle->setVisible(frac >= 0.0);
        if (frac >= 0.0) {
            m_progSingle->setLabel(m_ctrl.exportFilePhase() == "backup"
                                       ? tr("Main", "Creating backup…")
                                       : tr("Main", "Rewriting large file…"));
            m_progSingle->setProgress(static_cast<float>(frac));
        }
    } else if (m_progressDlg->isOpen()) {
        m_progressDlg->close();
    }
}

void DialogsView::showAlert(const std::string& title, const std::string& message) {
    m_alertDlg->setTitle(title);
    m_alertDlg->setBodyText(message);
    m_alertDlg->setButtons("OK", {});
    m_alertDlg->setDialogWidth(460.0f);
    m_alertDlg->open();
}

void DialogsView::refreshTexts() {
    m_syncing = true;
    m_settingsDlg->setTitle(tr("SettingsDialog", "Settings"));
    m_settingsDlg->setButtons(tr("FilterBar", "Done"), {});
    m_appearance->refreshLabels(
        tr("SettingsDialog", "Theme"),
        tr("SettingsDialog", "UI Scale"),
        {tr("SettingsDialog", "Dark"), tr("SettingsDialog", "Light"), tr("SettingsDialog", "System")});
    m_langLbl->setText(tr("SettingsDialog", "Language"));
    m_langDrop->setOptions({
        tr("SettingsDialog", "System"),
        "English",
        "Português (BR)",
    });
    const std::string la = m_ctrl.language();
    m_langDrop->setSelectedIndex(la == "en" ? 1 : (la == "pt_BR" ? 2 : 0), false);
    m_qtUtcChk->setLabel(tr("SettingsDialog", "QuickTime timestamps in UTC (QuickTimeUTC=1)"));
    if (m_autoUpdateChk) m_autoUpdateChk->setLabel(tr("SettingsDialog", "Automatically check for updates"));
    if (m_checkUpdateBtn) m_checkUpdateBtn->setLabel(tr("MenuBar", "Check for updates…"));
    m_exifLbl->setText(tr("SettingsDialog", "Custom ExifTool executable (blank = bundled)"));
    m_exifPicker->setPlaceholder(tr("SettingsDialog", "Auto-detect bundled ExifTool"));
    m_exifPicker->setButtonLabel(tr("LocationSection", "Choose…"));

    m_presetDlg->setTitle(tr("RenameSection", "Manage rename presets"));
    m_presetDlg->setButtons(tr("FilterBar", "Done"), {});
    m_presetList->setEmptyMessage(tr("RenameSection", "No saved presets yet. Enter a name and pattern below to save one."));
    m_presetNameBox->setPlaceholder(tr("RenameSection", "Preset name"));
    m_presetMaskBox->setPlaceholder(m_ctrl.defaultRenameMask());
    m_presetAddBtn->setLabel(tr("RenameSection", "Save preset"));
    m_presetDelBtn->setLabel(tr("RenameSection", "Delete"));
    rebuildPresetList();

    m_wfDlg->setTitle(tr("WorkflowPresets", "Manage workflow presets"));
    m_wfDlg->setButtons(tr("FilterBar", "Done"), {});
    m_wfList->setEmptyMessage(tr("WorkflowPresets", "No workflow presets yet. Save your active settings below."));
    m_wfNameBox->setPlaceholder(tr("WorkflowPresets", "Workflow preset name"));
    m_wfChkRename->setLabel(tr("OptionsColumn", "Rename"));
    m_wfChkMeta->setLabel(tr("OptionsColumn", "Metadata"));
    m_wfChkPrivacy->setLabel(tr("OptionsColumn", "Privacy"));
    m_wfChkWatermark->setLabel(tr("WatermarkWorkspace", "Watermark"));
    m_wfSaveBtn->setLabel(tr("WorkflowPresets", "Save current"));
    m_wfApplyBtn->setLabel(tr("WorkflowPresets", "Apply"));
    m_wfDelBtn->setLabel(tr("RenameSection", "Delete"));
    rebuildWorkflowList();

    m_progressDlg->setTitle(tr("Main", "Exporting…"));
    m_progressDlg->setButtons({}, tr("SettingsDialog", "Cancel"));
    m_syncing = false;
}

}  // namespace ege
