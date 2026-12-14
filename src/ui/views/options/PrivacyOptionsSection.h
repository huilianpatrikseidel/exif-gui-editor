#pragma once

#include <guik/guik.hpp>

class AppController;

namespace ege {

/// Privacy stripping inspector section (-all=, camera identity, GPS, warnings).
class PrivacyOptionsSection {
public:
    PrivacyOptionsSection(guik::ApplicationContext& app,
                          guik::Widget* host,
                          AppController& controller);

    void refreshTexts();
    void syncFromController();

private:
    AppController& m_ctrl;

    guik::CollapsibleSection* m_secPrivacy = nullptr;
    guik::Checkbox* m_chkStripAll = nullptr;
    guik::Checkbox* m_chkKeepDates = nullptr;
    guik::Checkbox* m_chkStripCam = nullptr;
    guik::Checkbox* m_chkStripGps = nullptr;
    guik::Label* m_privacyWarnLbl = nullptr;
    bool m_syncing = false;
};

}  // namespace ege
