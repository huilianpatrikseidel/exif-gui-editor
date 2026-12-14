#include "ui/views/options/RenameOptionsSection.h"

#include "common/I18n.h"
#include "common/Utf8.h"
#include "ui/AppController.h"

namespace ege {

RenameOptionsSection::RenameOptionsSection(guik::ApplicationContext& app,
                                           guik::Widget* host,
                                           AppController& controller,
                                           std::function<void()> onRequestManagePresets)
    : m_ctrl(controller)
    , m_onRequestManagePresets(std::move(onRequestManagePresets)) {
    m_secRename = host->emplaceChild<guik::CollapsibleSection>("", "", false, &app);
    auto* c = m_secRename->content();

    auto* presetRow = c->emplaceChild<guik::Widget>(&app);
    presetRow->style().direction = guik::FlexDirection::Row;
    presetRow->style().gap = 6.0f;

    m_presetDrop = presetRow->emplaceChild<guik::DropdownList>(&app);
    m_presetDrop->style().flex_grow = 1.0f;
    m_presetDrop->onSelectionChanged.connect([this](size_t idx, std::string_view) {
        if (m_syncing || idx >= m_presetMasks.size()) return;
        if (m_presetMasks[idx] == "__custom__") {
            if (m_ctrl.renameMask().empty()) {
                m_ctrl.setRenameMask(m_ctrl.defaultRenameMask());
            }
            return;
        }
        m_ctrl.setRenameMask(m_presetMasks[idx]);
    });

    m_managePresetsBtn = presetRow->emplaceChild<guik::Button>("", guik::ButtonVariant::Outline, &app);
    m_managePresetsBtn->setLeadingIcon("edit");
    m_managePresetsBtn->style().width = 94.0f;
    m_managePresetsBtn->onClick.connect([this]() {
        if (m_onRequestManagePresets) m_onRequestManagePresets();
    });

    m_renameMaskBox = c->emplaceChild<guik::Textbox>("", &app);
    m_renameMaskBox->setMonospace(true);
    m_renameMaskBox->setClearable(true);
    m_renameMaskBox->onValueChanged.connect([this](std::string_view t) {
        if (!m_syncing) m_ctrl.setRenameMask(std::string(t));
    });
    m_renameMaskBox->onClear.connect([this]() { m_ctrl.setRenameMask({}); });

    m_renameErrLbl = c->emplaceChild<guik::Label>("", &app);
    m_renameErrLbl->setRole(guik::TextRole::Body);
    m_renameErrLbl->setWordWrap(true);
    m_renameErrLbl->setVisible(false);

    m_renameTokensLbl = c->emplaceChild<guik::Label>("", &app);
    m_renameTokensLbl->setRole(guik::TextRole::Caption);
    m_renameTokensLbl->setMuted(true);
    m_renameTokensLbl->setWordWrap(true);
}

void RenameOptionsSection::rebuildPresetDropdown() {
    std::vector<std::string> names;
    m_presetMasks.clear();
    names.push_back(tr("RenameSection", "Off (keep original names)"));
    m_presetMasks.push_back("");

    for (const auto& p : m_ctrl.factoryRenamePresets()) {
        names.push_back(p.name);
        m_presetMasks.push_back(p.mask);
    }
    for (const auto& p : m_ctrl.userRenamePresets()) {
        names.push_back("★ " + p.name);
        m_presetMasks.push_back(p.mask);
    }
    names.push_back(tr("RenameSection", "Custom pattern"));
    m_presetMasks.push_back("__custom__");

    m_presetDrop->setOptions(std::move(names));
    const std::string cur = m_ctrl.renameMask();
    size_t match = 0;
    if (!cur.empty()) {
        match = m_presetMasks.size() - 1;
        for (size_t i = 1; i + 1 < m_presetMasks.size(); ++i) {
            if (m_presetMasks[i] == cur) {
                match = i;
                break;
            }
        }
    }
    m_presetDrop->setSelectedIndex(match, false);
}

void RenameOptionsSection::refreshTexts() {
    m_syncing = true;
    m_secRename->setTitle(tr("OptionsColumn", "Rename"));
    m_managePresetsBtn->setLabel(tr("RenameSection", "Presets"));
    m_renameMaskBox->setPlaceholder(m_ctrl.defaultRenameMask());
    m_renameTokensLbl->setText(join(m_ctrl.renameTokens(), "  ·  "));
    rebuildPresetDropdown();
    m_syncing = false;
}

void RenameOptionsSection::syncFromController() {
    m_syncing = true;
    rebuildPresetDropdown();
    const bool renameOn = !m_ctrl.renameMask().empty();
    if (m_renameMaskBox->text() != m_ctrl.renameMask()) {
        m_renameMaskBox->setText(m_ctrl.renameMask(), false);
    }
    m_renameMaskBox->setVisible(renameOn);
    m_renameTokensLbl->setVisible(renameOn);
    const std::string rErr = renameOn ? m_ctrl.renameMaskError() : std::string{};
    m_renameErrLbl->setText(rErr);
    m_renameErrLbl->setVisible(!rErr.empty());
    m_secRename->setSubtitle(
        m_ctrl.renameMixed()
            ? tr("OptionsColumn", "Mixed")
            : (renameOn ? tr("OptionsColumn", "Active") : ""));
    m_syncing = false;
}

}  // namespace ege
