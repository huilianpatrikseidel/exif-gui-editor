#include "ui/views/DialogsView.h"

#include "common/I18n.h"
#include "core/RenameMask.h"
#include "ui/AppController.h"

namespace ege {

DialogsView::DialogsView(guik::ApplicationContext& app, guik::Window* win,
                         guik::Widget* overlayRoot, AppController& controller)
    : m_app(app), m_win(win), m_ctrl(controller) {
    // --- 1. Settings Dialog --------------------------------------------------
    m_settingsDlg = overlayRoot->emplaceChild<guik::Dialog>("", &app);
    m_settingsDlg->setDialogSize(540.0f, 412.0f);
    {
        auto* b = m_settingsDlg->bodyHost();
        b->style().direction = guik::FlexDirection::Column;
        b->style().gap = 8.0f;

        m_themeLbl = b->emplaceChild<guik::Label>("", &app);
        m_themeLbl->setFontSize(12.0f);
        m_themeLbl->setFontWeight(600);
        m_themeSeg = b->emplaceChild<guik::SegmentedButton>(&app);
        m_themeSeg->style().height = 30.0f;
        m_themeSeg->onSelectionChanged.connect([this](size_t idx) {
            if (m_syncing) return;
            static constexpr const char* kThemes[3] = {"dark", "light", "system"};
            m_ctrl.setTheme(kThemes[idx % 3]);
        });

        m_langLbl = b->emplaceChild<guik::Label>("", &app);
        m_langLbl->setFontSize(12.0f);
        m_langLbl->setFontWeight(600);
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

        m_exifLbl = b->emplaceChild<guik::Label>("", &app);
        m_exifLbl->setFontSize(12.0f);
        m_exifLbl->setFontWeight(600);
        auto* exRow = b->emplaceChild<guik::Widget>(&app);
        exRow->style().direction = guik::FlexDirection::Row;
        exRow->style().height = 34.0f;
        exRow->style().gap = 6.0f;
        m_exifPicker = exRow->emplaceChild<guik::PathPicker>("", &app);
        m_exifPicker->style().flex_grow = 1.0f;
        m_exifPicker->onBrowseRequested.connect([this]() {
            guik::FileDialogs::openFiles(
                m_app, m_win, {{"Executables", "exe"}, {"All files", "*"}}, false, {},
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
        m_versionLbl->setFontSize(11.5f);
        m_versionLbl->setFontFamily(guik::FontFamilyKind::DisplayMono);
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
        m_presetErrLbl->setFontSize(11.5f);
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
        m_progFileLbl->setFontSize(12.5f);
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

    refreshTexts();
}

void DialogsView::openSettings() {
    m_syncing = true;
    const std::string th = m_ctrl.theme();
    m_themeSeg->setSelectedIndex(th == "light" ? 1 : (th == "system" ? 2 : 0), false);

    const std::string la = m_ctrl.language();
    m_langDrop->setSelectedIndex(la == "en" ? 1 : (la == "pt_BR" ? 2 : 0), false);
    m_langDrop->setOpen(false, false);

    m_qtUtcChk->setCheckState(m_ctrl.quickTimeUtc() ? guik::CheckState::Checked : guik::CheckState::Unchecked, false);
    m_exifPicker->setPath(m_ctrl.exifToolPath(), false);
    m_versionLbl->setText("EXIF GUI Editor v" + m_ctrl.appVersion() + "  •  " + m_ctrl.exifToolStatus());
    m_syncing = false;
    m_settingsDlg->open();
}

void DialogsView::openRenamePresets() {
    rebuildPresetList();
    m_presetDlg->open();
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

namespace {

float computeDynamicModalHeight(const std::string& msg, float min_h = 148.0f) {
    int lines = 1;
    int col = 0;
    for (char c : msg) {
        if (c == '\n') {
            ++lines;
            col = 0;
        } else if (++col >= 56) {
            ++lines;
            col = 0;
        }
    }
    return std::clamp(114.0f + static_cast<float>(lines) * 20.0f, min_h, 280.0f);
}

}  // namespace

void DialogsView::openExportConfirm() {
    const std::string msg = m_ctrl.exportConfirmation();
    m_confirmDlg->setDialogSize(480.0f, computeDynamicModalHeight(msg, 168.0f));
    m_confirmDlg->setTitle(tr("Main", "Confirm export"));
    m_confirmDlg->setBodyText(msg);
    m_confirmDlg->setButtons(tr("OptionsColumn", "Export"), tr("SettingsDialog", "Cancel"));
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
            m_progSingle->setLabel(tr("Main", "Rewriting large file…"));
            m_progSingle->setProgress(static_cast<float>(frac));
        }
    } else if (m_progressDlg->isOpen()) {
        m_progressDlg->close();
    }
}

void DialogsView::showAlert(const std::string& title, const std::string& message) {
    m_alertDlg->setDialogSize(460.0f, computeDynamicModalHeight(message, 148.0f));
    m_alertDlg->setTitle(title);
    m_alertDlg->setBodyText(message);
    m_alertDlg->setButtons("OK", {});
    m_alertDlg->open();
}

void DialogsView::refreshTexts() {
    m_syncing = true;
    m_settingsDlg->setTitle(tr("SettingsDialog", "Settings"));
    m_settingsDlg->setButtons(tr("FilterBar", "Done"), {});
    m_themeLbl->setText(tr("SettingsDialog", "Theme"));
    m_themeSeg->setSegments({
        tr("SettingsDialog", "Dark"),
        tr("SettingsDialog", "Light"),
        tr("SettingsDialog", "System"),
    });
    m_langLbl->setText(tr("SettingsDialog", "Language"));
    m_langDrop->setOptions({
        tr("SettingsDialog", "System"),
        "English",
        "Português (BR)",
    });
    const std::string la = m_ctrl.language();
    m_langDrop->setSelectedIndex(la == "en" ? 1 : (la == "pt_BR" ? 2 : 0), false);
    m_qtUtcChk->setLabel(tr("SettingsDialog", "QuickTime timestamps in UTC (QuickTimeUTC=1)"));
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

    m_progressDlg->setTitle(tr("Main", "Exporting…"));
    m_progressDlg->setButtons({}, tr("SettingsDialog", "Cancel"));
    m_syncing = false;
}

}  // namespace ege
