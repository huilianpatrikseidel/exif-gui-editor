#include "ui/views/ExportWorkspaceView.h"
#include "ui/views/UiConstants.h"

#include "common/I18n.h"
#include "core/AppSettings.h"
#include "ui/AppController.h"

namespace ege {

ExportWorkspaceView::ExportWorkspaceView(guik::ApplicationContext& app,
                                         guik::Window* win,
                                         guik::Widget* parent,
                                         AppController& controller,
                                         std::function<void()> onRequestExportConfirm)
    : m_app(app)
    , m_win(win)
    , m_ctrl(controller)
    , m_onRequestExportConfirm(std::move(onRequestExportConfirm)) {
    m_root = parent->emplaceChild<guik::Widget>(&app);
    m_root->style().flex_grow = 1.0f;
    m_root->style().min_height = 0.0f;
    m_root->style().min_width = 0.0f;
    m_root->style().direction = guik::FlexDirection::Row;
    m_root->setVisible(false);

    // --- Left: Changes Preview (Before -> After DataTable) -------------------
    auto* leftCol = m_root->emplaceChild<guik::Widget>(&app);
    leftCol->style().flex_grow = 1.0f;
    leftCol->style().min_height = 0.0f;
    leftCol->style().min_width = 0.0f;
    leftCol->style().direction = guik::FlexDirection::Column;

    auto* header = leftCol->emplaceChild<guik::Container>(&app);
    header->setVariant(guik::ContainerVariant::Surface);
    header->style().height = 44.0f;
    header->style().flex_shrink = 0.0f;
    header->style().direction = guik::FlexDirection::Row;
    header->style().align_items = guik::AlignItems::Center;
    header->style().padding = {6.0f, 14.0f, 6.0f, 14.0f};
    header->style().gap = 12.0f;

    m_headerTitleLbl = header->emplaceChild<guik::Label>("", &app);
    m_headerTitleLbl->setFontSize(13.5f);
    m_headerTitleLbl->setFontWeight(600);
    m_headerTitleLbl->style().flex_grow = 1.0f;

    m_headerStatsLbl = header->emplaceChild<guik::Label>("", &app);
    m_headerStatsLbl->setFontSize(12.0f);
    m_headerStatsLbl->setFontFamily(guik::FontFamilyKind::DisplayMono);
    m_headerStatsLbl->setMuted(true);
    m_headerStatsLbl->setAlign(guik::TextAlignH::Right);
    m_headerStatsLbl->style().width = 280.0f;

    m_table = leftCol->emplaceChild<guik::DataTable>(&app);
    m_table->style().flex_grow = 1.0f;
    m_table->style().min_height = 0.0f;
    m_table->style().min_width = 0.0f;
    m_table->setMultiSelectEnabled(true);
    m_table->onMultiSelectionChanged.connect([this](const std::vector<guik::RowId>& ids) {
        m_ctrl.setSelectedFileIds(ids, m_table ? m_table->selectedRow() : 0);
    });

    // --- Right: Dedicated Output Inspector + Prominent Export CTA ------------
    auto* rightPanel = m_root->emplaceChild<guik::Container>(&app);
    rightPanel->setVariant(guik::ContainerVariant::Surface);
    rightPanel->style().width = ui::kInspectorPanelWidth;
    rightPanel->style().min_height = 0.0f;
    rightPanel->style().direction = guik::FlexDirection::Column;

    auto* scroll = rightPanel->emplaceChild<guik::ScrollView>(&app);
    scroll->style().flex_grow = 1.0f;
    scroll->style().min_height = 0.0f;
    scroll->style().min_width = 0.0f;
    scroll->style().direction = guik::FlexDirection::Column;
    scroll->style().padding = guik::Insets::all(14.0f);
    scroll->style().gap = 10.0f;

    m_secTitleLbl = scroll->emplaceChild<guik::Label>("", &app);
    m_secTitleLbl->setFontSize(14.0f);
    m_secTitleLbl->setFontWeight(600);

    auto* row = scroll->emplaceChild<guik::Widget>(&app);
    row->style().direction = guik::FlexDirection::Row;
    row->style().height = 34.0f;
    row->style().gap = 6.0f;

    m_destPicker = row->emplaceChild<guik::PathPicker>("", &app);
    m_destPicker->style().flex_grow = 1.0f;
    m_destPicker->onBrowseRequested.connect([this]() {
        guik::FileDialogs::openFolder(
            m_app, m_win, m_ctrl.destinationFolder(),
            [this](std::string selected) {
                if (!selected.empty()) m_ctrl.setDestinationFolder(selected);
            });
    });

    m_destClearBtn = row->emplaceChild<guik::Button>("", guik::ButtonVariant::Ghost, &app);
    m_destClearBtn->setIconOnly("close");
    m_destClearBtn->style().width = 32.0f;
    m_destClearBtn->onClick.connect([this]() { m_ctrl.setDestinationFolder({}); });

    m_chkRemoveOrig = scroll->emplaceChild<guik::Checkbox>("", &app);
    m_chkRemoveOrig->onValueChanged.connect([this](guik::CheckState st) {
        if (!m_syncing) m_ctrl.setRemoveOriginal(st == guik::CheckState::Checked);
    });

    m_chkBackup = scroll->emplaceChild<guik::Checkbox>("", &app);
    m_chkBackup->onValueChanged.connect([this](guik::CheckState st) {
        if (!m_syncing) m_ctrl.setCreateBackup(st == guik::CheckState::Checked);
    });

    m_chkPreserveMod = scroll->emplaceChild<guik::Checkbox>("", &app);
    m_chkPreserveMod->onValueChanged.connect([this](guik::CheckState st) {
        if (!m_syncing) m_ctrl.setPreserveFileModified(st == guik::CheckState::Checked);
    });

    m_chkSidecar = scroll->emplaceChild<guik::Checkbox>("", &app);
    m_chkSidecar->onValueChanged.connect([this](guik::CheckState st) {
        if (!m_syncing) m_ctrl.setWriteToSidecar(st == guik::CheckState::Checked);
    });

    auto* footer = rightPanel->emplaceChild<guik::Container>(&app);
    footer->setVariant(guik::ContainerVariant::Elevated);
    footer->style().direction = guik::FlexDirection::Column;
    footer->style().flex_shrink = 0.0f;
    footer->style().padding = {
        ui::kActionFooterPadTop, ui::kActionFooterPadSide,
        ui::kActionFooterPadBottom, ui::kActionFooterPadSide
    };
    footer->style().gap = ui::kActionFooterGap;

    m_summaryLbl = footer->emplaceChild<guik::Label>("", &app);
    m_summaryLbl->setFontSize(12.0f);
    m_summaryLbl->setWordWrap(true);
    m_summaryLbl->setMuted(true);

    m_exportBtn = footer->emplaceChild<guik::Button>("", guik::ButtonVariant::Primary, &app);
    m_exportBtn->setLeadingIcon("export");
    m_exportBtn->style().height = ui::kActionFooterButtonHeight;
    m_exportBtn->onClick.connect([this]() {
        if (m_onRequestExportConfirm) m_onRequestExportConfirm();
    });

    refreshTexts();
}

void ExportWorkspaceView::refreshTexts() {
    m_syncing = true;
    m_headerTitleLbl->setText(tr("ExportWorkspace", "Changes preview (Before → After)"));
    m_table->setColumns({
        {"file",   tr("ExportWorkspace", "File"),     190.0f, false},
        {"rename", tr("ExportWorkspace", "New name"), 185.0f, true},
        {"date",   tr("ExportWorkspace", "Date"),     240.0f, true},
        {"geo",    tr("ExportWorkspace", "Location"), 155.0f, false},
        {"extras", tr("ExportWorkspace", "Extras"),   160.0f, false},
        {"status", tr("ExportWorkspace", "Status"),   110.0f, false},
    });
    m_secTitleLbl->setText(tr("OptionsColumn", "Output"));
    m_destPicker->setPlaceholder(tr("OutputSection", "Overwrite in place (default)"));
    m_destPicker->setButtonLabel(tr("LocationSection", "Choose…"));
    m_chkRemoveOrig->setLabel(tr("OutputSection", "Remove original after copy"));
    m_chkBackup->setLabel(tr("OutputSection", "Create pristine .bak backup"));
    m_chkPreserveMod->setLabel(tr("OutputSection", "Preserve file modified timestamp (-P)"));
    m_chkSidecar->setLabel(tr("OutputSection", "Write to non-destructive .xmp sidecar"));
    m_exportBtn->setLabel(tr("OptionsColumn", "Export"));
    m_syncing = false;
    syncFromController();
}

void ExportWorkspaceView::syncSelection() {
    if (m_table) {
        m_table->setSelectedIds(m_ctrl.selectedFileIds(), m_ctrl.selectedFileId(), false);
    }
}

void ExportWorkspaceView::syncFromController() {
    m_syncing = true;

    // 1. Rebuild Before -> After table
    const auto reviewRows = m_ctrl.buildExportReviewRows();
    std::vector<guik::TableRow> tableRows;
    tableRows.reserve(reviewRows.size());
    int willWrite = 0;
    int blocked = 0;
    for (const auto& rr : reviewRows) {
        if (rr.blocked) ++blocked;
        else if (rr.willChange) ++willWrite;
        tableRows.push_back({
            rr.id,
            {rr.fileName, rr.targetFileName, rr.dateSummary, rr.geoSummary, rr.extraSummary, rr.statusText}
        });
    }
    m_table->setRows(std::move(tableRows));
    std::string stats = trn("ExportWorkspace", "%n will write", willWrite);
    if (blocked > 0) {
        stats += "  ·  " + trn("ExportWorkspace", "%n blocked", blocked);
    }
    m_headerStatsLbl->setText(stats);

    // 2. Output options
    m_destPicker->setPath(m_ctrl.destinationFolder(), false);
    m_destClearBtn->setVisible(!m_ctrl.destinationFolder().empty());
    m_chkRemoveOrig->setVisible(!m_ctrl.destinationFolder().empty() && !m_ctrl.writeToSidecar());
    m_chkRemoveOrig->setCheckState(m_ctrl.removeOriginal() ? guik::CheckState::Checked : guik::CheckState::Unchecked, false);
    m_chkBackup->setVisible(m_ctrl.destinationFolder().empty() && !m_ctrl.writeToSidecar());
    m_chkBackup->setCheckState(m_ctrl.createBackup() ? guik::CheckState::Checked : guik::CheckState::Unchecked, false);
    m_chkPreserveMod->setCheckState(m_ctrl.preserveFileModified() ? guik::CheckState::Checked : guik::CheckState::Unchecked, false);
    m_chkSidecar->setCheckState(m_ctrl.writeToSidecar() ? guik::CheckState::Checked : guik::CheckState::Unchecked, false);

    m_summaryLbl->setText(m_ctrl.summaryText());
    m_exportBtn->setEnabled(m_ctrl.canExport());
    syncSelection();

    m_syncing = false;
}

}  // namespace ege
