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
    m_bar->style().flex_shrink = 0.0f;
    m_bar->style().padding = {6.0f, 12.0f, 6.0f, 12.0f};
    m_bar->style().gap = 8.0f;

    m_kindsSeg = m_bar->emplaceChild<guik::SegmentedButton>(&app);
    m_kindsSeg->style().width = 168.0f;
    m_kindsSeg->style().min_width = 132.0f;
    m_kindsSeg->style().flex_shrink = 1.0f;
    m_kindsSeg->style().height = 32.0f;
    m_kindsSeg->onSelectionChanged.connect([this](size_t idx) {
        if (m_syncing) return;
        m_ctrl.setFilterKinds(static_cast<int>(idx));
    });

    m_gpsSeg = m_bar->emplaceChild<guik::SegmentedButton>(&app);
    m_gpsSeg->style().width = 162.0f;
    m_gpsSeg->style().min_width = 128.0f;
    m_gpsSeg->style().flex_shrink = 1.0f;
    m_gpsSeg->style().height = 32.0f;
    m_gpsSeg->onSelectionChanged.connect([this](size_t idx) {
        if (m_syncing) return;
        m_ctrl.setFilterGps(static_cast<int>(idx));
    });

    m_cameraDrop = m_bar->emplaceChild<guik::DropdownList>(&app);
    m_cameraDrop->style().width = 148.0f;
    m_cameraDrop->style().min_width = 104.0f;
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
    m_searchBox->style().min_width = 120.0f;
    m_searchBox->style().height = 32.0f;
    m_searchBox->onValueChanged.connect([this](std::string_view text) {
        if (m_syncing) return;
        m_ctrl.setFilterName(std::string(text));
    });
    m_searchBox->onClear.connect([this]() {
        m_ctrl.setFilterName({});
    });

    m_sortDrop = m_bar->emplaceChild<guik::DropdownList>(&app);
    m_sortDrop->style().width = 124.0f;
    m_sortDrop->style().min_width = 96.0f;
    m_sortDrop->style().flex_shrink = 1.0f;
    m_sortDrop->style().height = 32.0f;
    m_sortDrop->onSelectionChanged.connect([this](size_t idx, std::string_view) {
        if (m_syncing) return;
        const auto cur = m_ctrl.sortOrder();
        m_ctrl.setSortOrder(static_cast<FileSortOrder::Field>(idx), cur.ascending);
    });

    m_sortDirBtn = m_bar->emplaceChild<guik::Button>("↑", guik::ButtonVariant::Outline, &app);
    m_sortDirBtn->style().width = 32.0f;
    m_sortDirBtn->style().flex_shrink = 0.0f;
    m_sortDirBtn->style().height = 32.0f;
    m_sortDirBtn->onClick.connect([this]() {
        const auto cur = m_ctrl.sortOrder();
        m_ctrl.setSortOrder(cur.field, !cur.ascending);
    });

    m_dateBtn = m_bar->emplaceChild<guik::Button>("", guik::ButtonVariant::Outline, &app);
    m_dateBtn->setLeadingIcon("calendar");
    m_dateBtn->style().width = 116.0f;
    m_dateBtn->style().min_width = 92.0f;
    m_dateBtn->style().flex_shrink = 1.0f;
    m_dateBtn->style().height = 32.0f;
    m_dateBtn->onClick.connect([this]() { openDateDialog(); });

    m_clearBtn = m_bar->emplaceChild<guik::Button>("", guik::ButtonVariant::Ghost, &app);
    m_clearBtn->style().width = 72.0f;
    m_clearBtn->style().height = 32.0f;
    m_clearBtn->setVisible(false);
    m_clearBtn->onClick.connect([this]() { m_ctrl.clearFilters(); });

    m_statusLbl = m_bar->emplaceChild<guik::Label>("", &app);
    m_statusLbl->setRole(guik::TextRole::FieldLabel);
    m_statusLbl->setMuted(true);
    m_statusLbl->style().width = 112.0f;
    m_statusLbl->setVisible(false);

    // Date range dialog overlay
    m_dateDlg = overlayRoot->emplaceChild<guik::Dialog>("", &app);
    m_dateDlg->setDialogSize(368.0f, 452.0f);
    auto* body = m_dateDlg->bodyHost();
    body->style().direction = guik::FlexDirection::Column;
    body->style().gap = 10.0f;

    m_dateTargetSeg = body->emplaceChild<guik::SegmentedButton>(&app);
    m_dateTargetSeg->style().height = 30.0f;
    m_dateTargetSeg->onSelectionChanged.connect([this](size_t idx) {
        if (m_syncing) return;
        const auto ep = (idx == 1) ? guik::CalendarRangeEndpoint::End : guik::CalendarRangeEndpoint::Start;
        m_calendar->setActiveRangeEndpoint(ep, false);
        const Date cur = (idx == 1)
            ? (m_ctrl.filterTo().isValid() ? m_ctrl.filterTo() : m_ctrl.filterFrom())
            : (m_ctrl.filterFrom().isValid() ? m_ctrl.filterFrom() : m_ctrl.filterTo());
        if (cur.isValid()) {
            m_calendar->setViewMonth(cur.year, cur.month);
        }
    });

    m_rangeLbl = body->emplaceChild<guik::Label>("", &app);
    m_rangeLbl->setRole(guik::TextRole::FieldLabel);
    m_rangeLbl->setAlign(guik::TextAlignH::Center);
    m_rangeLbl->setMuted(true);
    m_rangeLbl->style().height = 22.0f;

    m_calendar = body->emplaceChild<guik::CalendarPicker>(&app);
    m_calendar->setSelectionMode(guik::CalendarSelectionMode::Range);
    m_calendar->style().height = 256.0f;
    m_calendar->onActiveEndpointChanged.connect([this](guik::CalendarRangeEndpoint ep) {
        m_syncing = true;
        if (m_dateTargetSeg) {
            m_dateTargetSeg->setSelectedIndex(ep == guik::CalendarRangeEndpoint::End ? 1 : 0, false);
        }
        m_syncing = false;
    });
    m_calendar->onDateRangeSelected.connect(
        [this](std::optional<guik::CalendarDate> start, std::optional<guik::CalendarDate> end) {
            const Date from = (start && start->isValid()) ? Date(start->year, start->month, start->day) : Date();
            const Date to = (end && end->isValid()) ? Date(end->year, end->month, end->day) : Date();
            m_ctrl.setFilterDateRange(from, to);
            updateDateButtonLabel();
        });

    m_dateDlg->onConfirmed.connect([this](bool confirmed) {
        if (!confirmed) {
            m_calendar->clearDateRange(false);
            m_ctrl.setFilterDateRange({}, {});
            if (m_dateTargetSeg) m_dateTargetSeg->setSelectedIndex(0, false);
            updateDateButtonLabel();
        }
        m_dateDlg->close();
    });

    refreshTexts();
    syncFromController();
}

void FilterBarView::openDateDialog() {
    const Date from = m_ctrl.filterFrom();
    const Date to = m_ctrl.filterTo();
    std::optional<guik::CalendarDate> sOpt;
    std::optional<guik::CalendarDate> eOpt;
    if (from.isValid()) sOpt = guik::CalendarDate{from.year, from.month, from.day};
    if (to.isValid()) eOpt = guik::CalendarDate{to.year, to.month, to.day};
    m_calendar->setDateRange(sOpt, eOpt, false);
    m_dateTargetSeg->setSelectedIndex(
        m_calendar->activeRangeEndpoint() == guik::CalendarRangeEndpoint::End ? 1 : 0, false);
    const Date v = from.isValid() ? from : (to.isValid() ? to : Date::currentDate());
    m_calendar->setViewMonth(v.year, v.month);
    updateDateButtonLabel();
    m_dateDlg->open();
}

void FilterBarView::updateDateButtonLabel() {
    const Date from = m_ctrl.filterFrom();
    const Date to = m_ctrl.filterTo();
    if (!from.isValid() && !to.isValid()) {
        m_dateBtn->setLabel(tr("FilterBar", "Dates"));
        m_rangeLbl->setText(tr("FilterBar", "From: ") + tr("FilterBar", "Any") + "  →  " +
                            tr("FilterBar", "To: ") + tr("FilterBar", "Any"));
    } else {
        const std::string fStr = from.isValid() ? from.toIsoString() : tr("FilterBar", "Any");
        const std::string tStr = to.isValid() ? to.toIsoString() : tr("FilterBar", "Any");
        m_dateBtn->setLabel((from.isValid() ? from.toIsoString() : "…") + " – " +
                            (to.isValid() ? to.toIsoString() : "…"));
        m_rangeLbl->setText(tr("FilterBar", "From: ") + fStr + "  →  " +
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
    m_gpsSeg->setSegments({
        tr("FilterBar", "All GPS"),
        tr("FilterBar", "GPS"),
        tr("FilterBar", "No GPS"),
    });
    m_sortDrop->setOptions({
        tr("FilterBar", "Sort: Path"),
        tr("FilterBar", "Sort: Date"),
        tr("FilterBar", "Sort: Name"),
        tr("FilterBar", "Sort: Size"),
        tr("FilterBar", "Sort: GPS"),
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
    m_gpsSeg->setSelectedIndex(static_cast<size_t>(m_ctrl.filterGps()), false);
    const auto sort = m_ctrl.sortOrder();
    m_sortDrop->setSelectedIndex(static_cast<size_t>(sort.field), false);
    m_sortDirBtn->setLabel(sort.ascending ? "↑" : "↓");
    m_sortDirBtn->setEnabled(sort.field != FileSortOrder::Field::Path);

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
    if (m_calendar) {
        auto optFromCtrl = [](const Date& d) -> std::optional<guik::CalendarDate> {
            if (!d.isValid()) return std::nullopt;
            return guik::CalendarDate{d.year, d.month, d.day};
        };
        const auto sCtrl = optFromCtrl(m_ctrl.filterFrom());
        const auto eCtrl = optFromCtrl(m_ctrl.filterTo());
        if (m_calendar->rangeStart() != sCtrl || m_calendar->rangeEnd() != eCtrl) {
            m_calendar->setDateRange(sCtrl, eCtrl, false);
            if (m_dateTargetSeg) {
                m_dateTargetSeg->setSelectedIndex(
                    m_calendar->activeRangeEndpoint() == guik::CalendarRangeEndpoint::End ? 1 : 0, false);
            }
        }
    }

    const bool active = !m_ctrl.filter().isNoop();
    m_clearBtn->setVisible(active);
    const std::string st = m_ctrl.filterStatus();
    m_statusLbl->setText(st);
    m_statusLbl->setVisible(!st.empty());
    m_syncing = false;
}

}  // namespace ege
