#include "ui/views/options/DateOptionsSection.h"

#include <cmath>
#include <functional>

#include "common/I18n.h"
#include "common/Utf8.h"
#include "ui/AppController.h"

namespace ege {

DateOptionsSection::DateOptionsSection(guik::ApplicationContext& app,
                                       guik::Widget* host,
                                       AppController& controller)
    : m_ctrl(controller) {
    m_secDate = host->emplaceChild<guik::CollapsibleSection>("", "", true, &app);
    auto* c = m_secDate->content();

    m_dateModeSeg = c->emplaceChild<guik::SegmentedButton>(&app);
    m_dateModeSeg->style().height = 30.0f;
    m_dateModeSeg->onSelectionChanged.connect([this](size_t idx) {
        if (m_syncing) return;
        m_ctrl.setDateMode(static_cast<DateChange::Mode>(idx));
    });

    // Shift subpane
    m_shiftPane = c->emplaceChild<guik::Widget>(&app);
    m_shiftPane->style().direction = guik::FlexDirection::Column;
    m_shiftPane->style().gap = 6.0f;
    auto pushShift = [this](double, double) {
        if (m_syncing) return;
        m_ctrl.setDateShift(
            static_cast<int>(std::round(m_shiftDays->value())),
            static_cast<int>(std::round(m_shiftHours->value())),
            static_cast<int>(std::round(m_shiftMins->value())),
            static_cast<int>(std::round(m_shiftSecs->value())));
    };
    auto* shiftRow1 = m_shiftPane->emplaceChild<guik::Widget>(&app);
    shiftRow1->style().direction = guik::FlexDirection::Row;
    shiftRow1->style().gap = 8.0f;
    m_shiftDays = shiftRow1->emplaceChild<guik::InputStepper>(&app);
    m_shiftDays->setRange(-36500.0, 36500.0, 1.0); m_shiftDays->setValue(0.0, false); m_shiftDays->setSuffix(" d");
    m_shiftDays->style().flex_grow = 1.0f;
    m_shiftDays->onValueChanged.connect(pushShift);
    m_shiftHours = shiftRow1->emplaceChild<guik::InputStepper>(&app);
    m_shiftHours->setRange(-2400.0, 2400.0, 1.0); m_shiftHours->setValue(0.0, false); m_shiftHours->setSuffix(" h");
    m_shiftHours->style().flex_grow = 1.0f;
    m_shiftHours->onValueChanged.connect(pushShift);

    auto* shiftRow2 = m_shiftPane->emplaceChild<guik::Widget>(&app);
    shiftRow2->style().direction = guik::FlexDirection::Row;
    shiftRow2->style().gap = 8.0f;
    m_shiftMins = shiftRow2->emplaceChild<guik::InputStepper>(&app);
    m_shiftMins->setRange(-14400.0, 14400.0, 1.0); m_shiftMins->setValue(0.0, false); m_shiftMins->setSuffix(" m");
    m_shiftMins->style().flex_grow = 1.0f;
    m_shiftMins->onValueChanged.connect(pushShift);
    m_shiftSecs = shiftRow2->emplaceChild<guik::InputStepper>(&app);
    m_shiftSecs->setRange(-86400.0, 86400.0, 1.0); m_shiftSecs->setValue(0.0, false); m_shiftSecs->setSuffix(" s");
    m_shiftSecs->style().flex_grow = 1.0f;
    m_shiftSecs->onValueChanged.connect(pushShift);

    // Absolute subpane
    m_absPane = c->emplaceChild<guik::Widget>(&app);
    m_absPane->style().direction = guik::FlexDirection::Column;
    m_absPane->style().gap = 6.0f;
    auto pushAbsDate = [this]() {
        if (m_syncing) return;
        m_ctrl.setDateAbsoluteDate(Date(m_absCalendar->year(), m_absCalendar->month(), m_absCalendar->day()));
    };
    auto pushAbsTime = [this]() {
        if (m_syncing) return;
        const Time t(static_cast<int>(std::round(m_absHour->value())),
                     static_cast<int>(std::round(m_absMin->value())),
                     static_cast<int>(std::round(m_absSec->value())));
        m_ctrl.setDateAbsoluteTime(t);
    };
    auto pushAbsFlags = [this]() {
        if (m_syncing) return;
        m_ctrl.setDateAbsoluteFlags(
            m_chkApplyDate->checkState() == guik::CheckState::Checked,
            m_chkApplyTime->checkState() == guik::CheckState::Checked);
    };
    auto* absDateRow = m_absPane->emplaceChild<guik::Widget>(&app);
    absDateRow->style().direction = guik::FlexDirection::Row;
    absDateRow->style().align_items = guik::AlignItems::Center;
    absDateRow->style().gap = 6.0f;

    m_chkApplyDate = absDateRow->emplaceChild<guik::Checkbox>("", &app);
    m_chkApplyDate->style().flex_grow = 1.0f;
    m_chkApplyDate->setCheckState(guik::CheckState::Checked, false);
    m_chkApplyDate->onValueChanged.connect([pushAbsFlags](guik::CheckState) { pushAbsFlags(); });

    m_absFromFilenameBtn = absDateRow->emplaceChild<guik::Button>("", guik::ButtonVariant::Outline, &app);
    m_absFromFilenameBtn->style().height = 26.0f;
    m_absFromFilenameBtn->onClick.connect([this]() { m_ctrl.applyFilenameDateToAbsolute(); });

    m_absCalendar = m_absPane->emplaceChild<guik::CalendarPicker>(&app);
    m_absCalendar->style().height = 224.0f;
    m_absCalendar->onDateSelected.connect([pushAbsDate](int, int, int) { pushAbsDate(); });

    m_chkApplyTime = m_absPane->emplaceChild<guik::Checkbox>("", &app);
    m_chkApplyTime->setCheckState(guik::CheckState::Checked, false);
    m_chkApplyTime->onValueChanged.connect([pushAbsFlags](guik::CheckState) { pushAbsFlags(); });

    auto makeHmsTimeRow = [&](guik::Widget* hostPane,
                              guik::InputStepper*& outH,
                              guik::InputStepper*& outM,
                              guik::InputStepper*& outS,
                              double defH,
                              const std::function<void()>& onChanged) {
        auto* row = hostPane->emplaceChild<guik::Widget>(&app);
        row->style().direction = guik::FlexDirection::Row;
        row->style().gap = 6.0f;
        auto addSeg = [&](guik::InputStepper*& slot, double maxVal, double defVal, const char* sfx) {
            slot = row->emplaceChild<guik::InputStepper>(&app);
            slot->setRange(0.0, maxVal, 1.0);
            slot->setValue(defVal, false);
            slot->setSuffix(sfx);
            slot->style().flex_grow = 1.0f;
            slot->onValueChanged.connect([onChanged](double, double) { onChanged(); });
        };
        addSeg(outH, 23.0, defH, " h");
        addSeg(outM, 59.0, 0.0, " m");
        addSeg(outS, 59.0, 0.0, " s");
        return row;
    };
    makeHmsTimeRow(m_absPane, m_absHour, m_absMin, m_absSec, 12.0, pushAbsTime);

    // FromFilename subpane
    m_fromNamePane = c->emplaceChild<guik::Widget>(&app);
    m_fromNamePane->style().direction = guik::FlexDirection::Column;
    m_fromNamePane->style().gap = 6.0f;

    m_fromNameHint = m_fromNamePane->emplaceChild<guik::Label>("", &app);
    m_fromNameHint->setRole(guik::TextRole::Caption);
    m_fromNameHint->setMuted(true);
    m_fromNameHint->setWordWrap(true);

    auto pushFromNameTime = [this]() {
        if (m_syncing) return;
        const Time t(static_cast<int>(std::round(m_fromNameHour->value())),
                     static_cast<int>(std::round(m_fromNameMin->value())),
                     static_cast<int>(std::round(m_fromNameSec->value())));
        m_ctrl.setDateFilenameFallbackTime(
            m_chkFromNameTime->checkState() == guik::CheckState::Checked, t);
    };
    m_chkFromNameTime = m_fromNamePane->emplaceChild<guik::Checkbox>("", &app);
    m_chkFromNameTime->onValueChanged.connect([pushFromNameTime](guik::CheckState) { pushFromNameTime(); });
    m_fromNameTimeRow = makeHmsTimeRow(m_fromNamePane, m_fromNameHour, m_fromNameMin, m_fromNameSec, 12.0,
                                       pushFromNameTime);

    m_incLbl = c->emplaceChild<guik::Label>("", &app);
    m_incLbl->setRole(guik::TextRole::FieldLabel);

    m_incStepper = c->emplaceChild<guik::InputStepper>(&app);
    m_incStepper->setRange(-3600.0, 3600.0, 1.0);
    m_incStepper->setValue(0.0, false);
    m_incStepper->setSuffix(" s/file");
    m_incStepper->style().width = 168.0f;
    m_incStepper->onValueChanged.connect([this](double v, double) {
        if (!m_syncing) m_ctrl.setDateIncrementSeconds(static_cast<int>(std::round(v)));
    });

    m_chkSetMod = c->emplaceChild<guik::Checkbox>("", &app);
    m_chkSetMod->onValueChanged.connect([this](guik::CheckState st) {
        if (!m_syncing) {
            m_ctrl.setDateFileTimestamps(st == guik::CheckState::Checked,
                                         m_chkSetCreated->checkState() == guik::CheckState::Checked);
        }
    });
    m_chkSetCreated = c->emplaceChild<guik::Checkbox>("", &app);
    m_chkSetCreated->onValueChanged.connect([this](guik::CheckState st) {
        if (!m_syncing) {
            m_ctrl.setDateFileTimestamps(m_chkSetMod->checkState() == guik::CheckState::Checked,
                                         st == guik::CheckState::Checked);
        }
    });
}

void DateOptionsSection::refreshTexts() {
    m_syncing = true;
    m_secDate->setTitle(tr("OptionsColumn", "Date & time"));
    m_dateModeSeg->setSegments({
        tr("DateSection", "Off"),
        tr("DateSection", "Adjust by"),
        tr("DateSection", "Set to"),
        tr("DateSection", "Filename"),
    });
    m_shiftDays->setSuffix(tr("DateSection", " d"));
    m_shiftHours->setSuffix(tr("DateSection", " h"));
    m_shiftMins->setSuffix(tr("DateSection", " m"));
    m_shiftSecs->setSuffix(tr("DateSection", " s"));
    m_absHour->setSuffix(tr("DateSection", " h"));
    m_absMin->setSuffix(tr("DateSection", " m"));
    m_absSec->setSuffix(tr("DateSection", " s"));
    m_fromNameHour->setSuffix(tr("DateSection", " h"));
    m_fromNameMin->setSuffix(tr("DateSection", " m"));
    m_fromNameSec->setSuffix(tr("DateSection", " s"));
    m_incLbl->setText(tr("DateSection", "Add per file"));
    m_incLbl->setTooltipText(
        tr("DateSection", "Spreads files that share one timestamp into a sequence, in grid order."));
    m_incStepper->setSuffix(tr("DateSection", " s/file"));
    m_incStepper->setTooltipText(
        tr("DateSection", "Spreads files that share one timestamp into a sequence, in grid order."));
    m_chkApplyDate->setLabel(tr("DateSection", "Date"));
    m_absFromFilenameBtn->setLabel(tr("DateSection", "From filename"));
    m_chkApplyTime->setLabel(tr("DateSection", "Time"));
    m_fromNameHint->setText(arg1(tr("DateSection", "Recognises: %1"),
                                 join(m_ctrl.knownFilenamePatterns(), ", ")));
    m_chkFromNameTime->setLabel(tr("DateSection", "Set time if filename has date only"));
    m_chkSetMod->setLabel(tr("DateSection", "Also set the file's modified date"));
    m_chkSetCreated->setLabel(tr("DateSection", "Also set the file's created date"));
    m_syncing = false;
}

void DateOptionsSection::syncFromController() {
    m_syncing = true;
    const auto dc = m_ctrl.dateChange();
    const bool dateModeActive = (dc.mode != DateChange::Mode::None);
    m_dateModeSeg->setSelectedIndex(static_cast<size_t>(dc.mode), false);
    m_shiftPane->setVisible(dc.mode == DateChange::Mode::Shift);
    m_absPane->setVisible(dc.mode == DateChange::Mode::Absolute);
    m_fromNamePane->setVisible(dc.mode == DateChange::Mode::FromFilename);
    m_incLbl->setVisible(dateModeActive);
    m_incStepper->setVisible(dateModeActive);
    m_chkSetMod->setVisible(dateModeActive);
    m_chkSetCreated->setVisible(dateModeActive);
    m_shiftDays->setValue(static_cast<double>(dc.days), false);
    m_shiftHours->setValue(static_cast<double>(dc.hours), false);
    m_shiftMins->setValue(static_cast<double>(dc.minutes), false);
    m_shiftSecs->setValue(static_cast<double>(dc.seconds), false);
    m_chkApplyDate->setCheckState(dc.applyDate ? guik::CheckState::Checked : guik::CheckState::Unchecked, false);
    m_absFromFilenameBtn->setEnabled(m_ctrl.hasFilenameDateInTargets());
    m_chkApplyTime->setCheckState(dc.applyTime ? guik::CheckState::Checked : guik::CheckState::Unchecked, false);
    if (dc.time.isValid()) {
        m_absHour->setValue(static_cast<double>(dc.time.hour), false);
        m_absMin->setValue(static_cast<double>(dc.time.minute), false);
        m_absSec->setValue(static_cast<double>(dc.time.second), false);
    }
    m_chkFromNameTime->setCheckState(
        dc.useFilenameFallbackTime ? guik::CheckState::Checked : guik::CheckState::Unchecked, false);
    m_fromNameTimeRow->setVisible(dc.useFilenameFallbackTime);
    if (dc.filenameFallbackTime.isValid()) {
        m_fromNameHour->setValue(static_cast<double>(dc.filenameFallbackTime.hour), false);
        m_fromNameMin->setValue(static_cast<double>(dc.filenameFallbackTime.minute), false);
        m_fromNameSec->setValue(static_cast<double>(dc.filenameFallbackTime.second), false);
    }
    m_incStepper->setValue(static_cast<double>(dc.incrementSeconds), false);
    m_chkSetMod->setCheckState(dc.setFileModified ? guik::CheckState::Checked : guik::CheckState::Unchecked, false);
    m_chkSetCreated->setCheckState(dc.setFileCreated ? guik::CheckState::Checked : guik::CheckState::Unchecked, false);
    if (dc.date.isValid()) {
        m_absCalendar->setYearMonthDay(dc.date.year, dc.date.month, dc.date.day, false);
    }
    m_secDate->setSubtitle(
        m_ctrl.dateMixed()
            ? tr("OptionsColumn", "Mixed")
            : (dc.isNoop() ? "" : tr("OptionsColumn", "Active")));
    m_syncing = false;
}

}  // namespace ege
