#pragma once

#include <guik/guik.hpp>

class AppController;

namespace ege {

/// Date & time inspector section (Off / Adjust by / Set to / Filename + timestamps).
class DateOptionsSection {
public:
    DateOptionsSection(guik::ApplicationContext& app,
                       guik::Widget* host,
                       AppController& controller);

    void refreshTexts();
    void syncFromController();

private:
    AppController& m_ctrl;

    guik::CollapsibleSection* m_secDate = nullptr;
    guik::SegmentedButton* m_dateModeSeg = nullptr;
    guik::Widget* m_shiftPane = nullptr;
    guik::InputStepper* m_shiftDays = nullptr;
    guik::InputStepper* m_shiftHours = nullptr;
    guik::InputStepper* m_shiftMins = nullptr;
    guik::InputStepper* m_shiftSecs = nullptr;
    guik::Widget* m_absPane = nullptr;
    guik::Checkbox* m_chkApplyDate = nullptr;
    guik::Button* m_absFromFilenameBtn = nullptr;
    guik::CalendarPicker* m_absCalendar = nullptr;
    guik::Checkbox* m_chkApplyTime = nullptr;
    guik::InputStepper* m_absHour = nullptr;
    guik::InputStepper* m_absMin = nullptr;
    guik::InputStepper* m_absSec = nullptr;
    guik::Widget* m_fromNamePane = nullptr;
    guik::Label* m_fromNameHint = nullptr;
    guik::Checkbox* m_chkFromNameTime = nullptr;
    guik::Widget* m_fromNameTimeRow = nullptr;
    guik::InputStepper* m_fromNameHour = nullptr;
    guik::InputStepper* m_fromNameMin = nullptr;
    guik::InputStepper* m_fromNameSec = nullptr;
    guik::Label* m_incLbl = nullptr;
    guik::InputStepper* m_incStepper = nullptr;
    guik::Checkbox* m_chkSetMod = nullptr;
    guik::Checkbox* m_chkSetCreated = nullptr;

    bool m_syncing = false;
};

}  // namespace ege
