#include "ui/views/OptionsColumnView.h"

#include <vector>

#include "common/I18n.h"
#include "ui/AppController.h"
#include "ui/views/UiConstants.h"
#include "ui/views/options/DateOptionsSection.h"
#include "ui/views/options/FileInspectorSection.h"
#include "ui/views/options/MetadataOptionsSection.h"
#include "ui/views/options/PrivacyOptionsSection.h"
#include "ui/views/options/RenameOptionsSection.h"

namespace ege {

OptionsColumnView::OptionsColumnView(guik::ApplicationContext& app,
                                     guik::Widget* parent,
                                     AppController& controller,
                                     std::function<void()> onRequestOpenExport,
                                     std::function<void()> onRequestManagePresets,
                                     std::function<void()> onRequestManageWorkflows)
    : m_ctrl(controller)
    , m_onRequestOpenExport(std::move(onRequestOpenExport))
    , m_onRequestManageWorkflows(std::move(onRequestManageWorkflows)) {
    m_root = parent->emplaceChild<guik::Container>(&app);
    m_root->setVariant(guik::ContainerVariant::Surface);
    m_root->style().width = ui::kInspectorPanelWidth;
    m_root->style().min_height = 0.0f;
    m_root->style().direction = guik::FlexDirection::Column;

    m_scroll = m_root->emplaceChild<guik::ScrollView>(&app);
    m_scroll->style().flex_grow = 1.0f;
    m_scroll->style().min_height = 0.0f;
    m_scroll->style().min_width = 0.0f;
    m_scroll->style().direction = guik::FlexDirection::Column;
    m_scroll->style().padding = guik::Insets::all(10.0f);
    m_scroll->style().gap = 8.0f;

    auto* wfRow = m_scroll->emplaceChild<guik::Widget>(&app);
    wfRow->style().direction = guik::FlexDirection::Row;
    wfRow->style().gap = 6.0f;
    wfRow->style().height = 30.0f;
    m_wfPresetDrop = wfRow->emplaceChild<guik::DropdownList>(&app);
    m_wfPresetDrop->style().flex_grow = 1.0f;
    m_wfPresetDrop->style().height = 30.0f;
    m_wfPresetDrop->onSelectionChanged.connect([this](size_t idx, std::string_view) {
        if (m_syncing || idx == 0) return;
        m_ctrl.applyWorkflowPreset(static_cast<int>(idx - 1));
        m_syncing = true;
        m_wfPresetDrop->setSelectedIndex(0, false);
        m_syncing = false;
    });
    m_wfManageBtn = wfRow->emplaceChild<guik::Button>("", guik::ButtonVariant::Outline, &app);
    m_wfManageBtn->setLeadingIcon("edit");
    m_wfManageBtn->style().width = 92.0f;
    m_wfManageBtn->style().height = 30.0f;
    m_wfManageBtn->onClick.connect([this]() {
        if (m_onRequestManageWorkflows) m_onRequestManageWorkflows();
    });

    m_inspectorSec = std::make_unique<FileInspectorSection>(app, m_scroll, m_ctrl);
    m_dateSec = std::make_unique<DateOptionsSection>(app, m_scroll, m_ctrl);
    m_renameSec = std::make_unique<RenameOptionsSection>(app, m_scroll, m_ctrl, std::move(onRequestManagePresets));
    m_metadataSec = std::make_unique<MetadataOptionsSection>(app, m_scroll, m_ctrl);
    m_privacySec = std::make_unique<PrivacyOptionsSection>(app, m_scroll, m_ctrl);

    auto* footer = m_root->emplaceChild<guik::Container>(&app);
    footer->setVariant(guik::ContainerVariant::Elevated);
    footer->style().direction = guik::FlexDirection::Column;
    footer->style().flex_shrink = 0.0f;
    footer->style().padding = {
        ui::kActionFooterPadTop, ui::kActionFooterPadSide,
        ui::kActionFooterPadBottom, ui::kActionFooterPadSide
    };
    footer->style().gap = ui::kActionFooterGap;

    m_summaryLbl = footer->emplaceChild<guik::Label>("", &app);
    m_summaryLbl->setRole(guik::TextRole::Body);
    m_summaryLbl->setWordWrap(true);
    m_summaryLbl->setMuted(true);

    m_reviewExportBtn = footer->emplaceChild<guik::Button>("", guik::ButtonVariant::Primary, &app);
    m_reviewExportBtn->style().height = ui::kActionFooterButtonHeight;
    m_reviewExportBtn->onClick.connect([this]() {
        if (m_onRequestOpenExport) m_onRequestOpenExport();
    });

    refreshTexts();
}

OptionsColumnView::~OptionsColumnView() = default;

void OptionsColumnView::rebuildWorkflowDropdown() {
    std::vector<std::string> opts;
    const auto list = m_ctrl.userWorkflowPresets();
    opts.reserve(list.size() + 1);
    opts.push_back(tr("WorkflowPresets", "Apply workflow preset…"));
    for (const auto& p : list) {
        opts.push_back("★ " + p.name);
    }
    m_wfPresetDrop->setOptions(std::move(opts));
    m_wfPresetDrop->setSelectedIndex(0, false);
}

void OptionsColumnView::refreshTexts() {
    m_syncing = true;
    m_wfManageBtn->setLabel(tr("WorkflowPresets", "Presets"));
    rebuildWorkflowDropdown();
    m_inspectorSec->refreshTexts();
    m_dateSec->refreshTexts();
    m_renameSec->refreshTexts();
    m_metadataSec->refreshTexts();
    m_privacySec->refreshTexts();
    m_reviewExportBtn->setLabel(tr("OptionsColumn", "Review & Export →"));
    m_syncing = false;
    syncFromController();
}

void OptionsColumnView::syncFromController() {
    m_syncing = true;
    rebuildWorkflowDropdown();
    m_inspectorSec->syncFromController();
    m_dateSec->syncFromController();
    m_renameSec->syncFromController();
    m_metadataSec->syncFromController();
    m_privacySec->syncFromController();
    m_summaryLbl->setText(m_ctrl.summaryText());
    m_reviewExportBtn->setEnabled(m_ctrl.hasFiles());
    m_syncing = false;
}

}  // namespace ege
