#include "ui/views/FilterBarView.h"

#include "common/I18n.h"
#include "ui/AppController.h"

namespace ege {

FilterBarView::FilterBarView(guik::ApplicationContext& app, guik::Widget* parent,
                             guik::Widget* overlayRoot, AppController& controller)
    : m_ctrl(controller) {
    m_bar = parent->emplaceChild<guik::Container>(&app);
    m_bar->setVariant(guik::ContainerVariant::Surface);
    m_bar->style().direction = guik::FlexDirection::Row;
    m_bar->style().align_items = guik::AlignItems::Center;
    m_bar->style().height = 48.0f;
    m_bar->style().padding = {6.0f, 12.0f, 6.0f, 12.0f};
    m_bar->style().gap = 8.0f;

    m_kindsSeg = m_bar->emplaceChild<guik::SegmentedButton>(&app);
    m_kindsSeg->style().width = 186.0f;
    m_kindsSeg->style().min_width = 138.0f;
    m_kindsSeg->style().flex_shrink = 1.0f;
    m_kindsSeg->style().height = 32.0f;
    m_kindsSeg->onSelectionChanged.connect([this](size_t idx) {
        if (m_syncing) return;
        m_ctrl.setFilterKinds(static_cast<int>(idx));
    });

    m_cameraDrop = m_bar->emplaceChild<guik::DropdownList>(&app);
    m_cameraDrop->style().width = 158.0f;
    m_cameraDrop->style().min_width = 112.0f;
    m_cameraDrop->style().flex_shrink = 1.0f;
    m_cameraDrop->style().height = 32.0f;
    m_cameraDrop->onSelectionChanged.connect([this](size_t idx, std::string_view) {
        if (m_syncing) return;
        if (idx == 0 || idx >= m_cameraOptions.size()) {
            m_ctrl.setFilterCamera({});
        } else {
            m_ctrl.setFilterCamera(m_cameraOptions[idx]);
        }
    });

    m_searchBox = m_bar->emplaceChild<guik::Textbox>("", &app);
    m_searchBox->setLeadingIcon("search");
    m_searchBox->setClearable(true);
    m_searchBox->style().flex_grow = 1.0f;
    m_searchBox->style().flex_shrink = 1.0f;
    m_searchBox->style().min_width = 148.0f;
    m_searchBox->style().height = 32.0f;
    m_searchBox->onValueChanged.connect([this](std::string_view text) {
        if (m_syncing) return;
        m_ctrl.setFilterName(std::string(text));
    });
    m_searchBox->onClear.connect([this]() {
        m_ctrl.setFilterName({});
    });

    m_dateBtn = m_bar->emplaceChild<guik::Button>("", guik::ButtonVariant::Outline, &app);
    m_dateBtn->setLeadingIcon("calendar");
    m_dateBtn->style().width = 122.0f;
    m_dateBtn->style().min_width = 92.0f;
    m_dateBtn->style().flex_shrink = 1.0f;
    m_dateBtn->style().height = 32.0f;
    m_dateBtn->onClick.connect([this]() { openDateDialog(); });

    m_clearBtn = m_bar->emplaceChild<guik::Button>("", guik::ButtonVariant::Ghost, &app);
    m_clearBtn->style().width = 78.0f;
    m_clearBtn->style().height = 32.0f;
    m_clearBtn->setVisible(false);
    m_clearBtn->onClick.connect([this]() { m_ctrl.clearFilters(); });

    m_statusLbl = m_bar->emplaceChild<guik::Label>("", &app);
    m_statusLbl->setFontSize(12.0f);
    m_statusLbl->setMuted(true);
    m_statusLbl->style().width = 132.0f;
    m_statusLbl->setVisible(false);

    // Date range dialog overlay
    m_dateDlg = overlayRoot->emplaceChild<guik::Dialog>("", &app);
    m_dateDlg->setDialogSize(348.0f, 446.0f);
    auto* body = m_dateDlg->bodyHost();
    body->style().direction = guik::FlexDirection::Column;
    body->style().gap = 8.0f;

    m_dateTargetSeg = body->emplaceChild<guik::SegmentedButton>(&app);
    m_dateTargetSeg->style().height = 30.0f;
    m_dateTargetSeg->onSelectionChanged.connect([this](size_t idx) {
        m_editingToDate = (idx == 1);
        const Date cur = m_editingToDate ? m_ctrl.filterTo() : m_ctrl.filterFrom();
        if (cur.isValid()) m_calendar->setYearMonthDay(cur.year, cur.month, cur.day, false);
    });

    m_rangeLbl = body->emplaceChild<guik::Label>("", &app);
    m_rangeLbl->setFontSize(12.0f);
    m_rangeLbl->setMuted(true);
    m_rangeLbl->style().height = 20.0f;

    m_calendar = body->emplaceChild<guik::CalendarPicker>(&app);
    m_calendar->style().height = 228.0f;
    m_calendar->onDateSelected.connect([this](int y, int m, int d) {
        if (m_editingToDate) m_ctrl.setFilterTo(Date(y, m, d));
        else m_ctrl.setFilterFrom(Date(y, m, d));
        updateDateButtonLabel();
    });

    auto* clearDateBtn = body->emplaceChild<guik::Button>("", guik::ButtonVariant::Ghost, &app);
    clearDateBtn->setLabel(tr("FilterBar", "Clear"));
    clearDateBtn->style().height = 28.0f;
    clearDateBtn->onClick.connect([this]() {
        m_ctrl.setFilterFrom({});
        m_ctrl.setFilterTo({});
        updateDateButtonLabel();
    });

    m_dateDlg->onConfirmed.connect([this](bool) { m_dateDlg->close(); });

    refreshTexts();
    syncFromController();
}

void FilterBarView::openDateDialog() {
    m_editingToDate = false;
    m_dateTargetSeg->setSelectedIndex(0, false);
    const Date d = m_ctrl.filterFrom().isValid() ? m_ctrl.filterFrom() : Date::currentDate();
    m_calendar->setYearMonthDay(d.year, d.month, d.day, false);
    updateDateButtonLabel();
    m_dateDlg->open();
}

void FilterBarView::updateDateButtonLabel() {
    const Date from = m_ctrl.filterFrom();
    const Date to = m_ctrl.filterTo();
    if (!from.isValid() && !to.isValid()) {
        m_dateBtn->setLabel(tr("FilterBar", "Date") + " ↓");
        m_rangeLbl->setText(tr("FilterBar", "From: ") + tr("FilterBar", "Any") + "  •  " +
                            tr("FilterBar", "To: ") + tr("FilterBar", "Any"));
    } else {
        const std::string fStr = from.isValid() ? from.toIsoString() : tr("FilterBar", "Any");
        const std::string tStr = to.isValid() ? to.toIsoString() : tr("FilterBar", "Any");
        m_dateBtn->setLabel((from.isValid() ? from.toIsoString() : "…") + " – " +
                            (to.isValid() ? to.toIsoString() : "…"));
        m_rangeLbl->setText(tr("FilterBar", "From: ") + fStr + "  •  " +
                            tr("FilterBar", "To: ") + tStr);
    }
}

void FilterBarView::refreshTexts() {
    m_syncing = true;
    m_kindsSeg->setSegments({
        tr("FilterBar", "All"),
        tr("FilterBar", "Photos"),
        tr("FilterBar", "Videos"),
    });
    m_searchBox->setPlaceholder(tr("FilterBar", "Search name…"));
    m_clearBtn->setLabel(tr("FilterBar", "Clear"));
    m_dateDlg->setTitle(tr("FilterBar", "Filter by Date"));
    m_dateDlg->setButtons(tr("FilterBar", "Done"), tr("FilterBar", "Clear"));
    m_dateTargetSeg->setSegments({
        tr("FilterBar", "From: "),
        tr("FilterBar", "To: "),
    });
    updateDateButtonLabel();
    m_syncing = false;
    syncFromController();
}

void FilterBarView::syncFromController() {
    m_syncing = true;
    m_kindsSeg->setSelectedIndex(static_cast<size_t>(m_ctrl.filterKinds()), false);

    std::vector<std::string> opts;
    opts.push_back(tr("FilterBar", "Any camera"));
    const auto cams = m_ctrl.camerasPresent();
    opts.insert(opts.end(), cams.begin(), cams.end());
    if (opts != m_cameraOptions) {
        m_cameraOptions = std::move(opts);
        m_cameraDrop->setOptions(m_cameraOptions);
    }
    size_t camIdx = 0;
    const std::string curCam = m_ctrl.filterCamera();
    if (!curCam.empty()) {
        for (size_t i = 1; i < m_cameraOptions.size(); ++i) {
            if (m_cameraOptions[i] == curCam) { camIdx = i; break; }
        }
    }
    m_cameraDrop->setSelectedIndex(camIdx, false);

    if (m_searchBox->text() != m_ctrl.filterName()) {
        m_searchBox->setText(m_ctrl.filterName(), false);
    }

    updateDateButtonLabel();

    const bool active = !m_ctrl.filter().isNoop();
    m_clearBtn->setVisible(active);
    const std::string st = m_ctrl.filterStatus();
    m_statusLbl->setText(st);
    m_statusLbl->setVisible(!st.empty());
    m_syncing = false;
}

}  // namespace ege
