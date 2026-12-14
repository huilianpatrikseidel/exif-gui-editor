#include "ui/views/options/PrivacyOptionsSection.h"

#include "common/I18n.h"
#include "ui/AppController.h"

namespace ege {

PrivacyOptionsSection::PrivacyOptionsSection(guik::ApplicationContext& app,
                                             guik::Widget* host,
                                             AppController& controller)
    : m_ctrl(controller) {
    m_secPrivacy = host->emplaceChild<guik::CollapsibleSection>("", "", false, &app);
    auto* c = m_secPrivacy->content();

    m_chkStripAll = c->emplaceChild<guik::Checkbox>("", &app);
    m_chkStripAll->onValueChanged.connect([this](guik::CheckState st) {
        if (!m_syncing) m_ctrl.setStripAll(st == guik::CheckState::Checked);
    });
    m_chkKeepDates = c->emplaceChild<guik::Checkbox>("", &app);
    m_chkKeepDates->onValueChanged.connect([this](guik::CheckState st) {
        if (!m_syncing) m_ctrl.setKeepDatesWhenStripping(st == guik::CheckState::Checked);
    });
    m_chkStripCam = c->emplaceChild<guik::Checkbox>("", &app);
    m_chkStripCam->onValueChanged.connect([this](guik::CheckState st) {
        if (!m_syncing) m_ctrl.setStripCameraIdentity(st == guik::CheckState::Checked);
    });
    m_chkStripGps = c->emplaceChild<guik::Checkbox>("", &app);
    m_chkStripGps->onValueChanged.connect([this](guik::CheckState st) {
        if (!m_syncing) m_ctrl.setStripGps(st == guik::CheckState::Checked);
    });

    m_privacyWarnLbl = c->emplaceChild<guik::Label>("", &app);
    m_privacyWarnLbl->setRole(guik::TextRole::Body);
    m_privacyWarnLbl->setMuted(true);
    m_privacyWarnLbl->setWordWrap(true);
    m_privacyWarnLbl->setVisible(false);
}

void PrivacyOptionsSection::refreshTexts() {
    m_syncing = true;
    m_secPrivacy->setTitle(tr("OptionsColumn", "Privacy"));
    m_chkStripAll->setLabel(tr("PrivacySection", "Strip all metadata (-all=)"));
    m_chkKeepDates->setLabel(tr("PrivacySection", "Keep capture dates when stripping"));
    m_chkStripCam->setLabel(tr("PrivacySection", "Strip camera & lens identity"));
    m_chkStripGps->setLabel(tr("PrivacySection", "Strip GPS location"));
    m_syncing = false;
}

void PrivacyOptionsSection::syncFromController() {
    m_syncing = true;
    m_chkStripAll->setCheckState(m_ctrl.stripAll() ? guik::CheckState::Checked : guik::CheckState::Unchecked, false);
    m_chkKeepDates->setVisible(m_ctrl.stripAll());
    m_chkKeepDates->setCheckState(m_ctrl.keepDatesWhenStripping() ? guik::CheckState::Checked : guik::CheckState::Unchecked, false);
    m_chkStripCam->setCheckState(m_ctrl.stripCameraIdentity() ? guik::CheckState::Checked : guik::CheckState::Unchecked, false);
    m_chkStripGps->setCheckState(m_ctrl.stripGps() ? guik::CheckState::Checked : guik::CheckState::Unchecked, false);
    const std::string pWarn = m_ctrl.privacyWarning();
    m_privacyWarnLbl->setText(pWarn);
    m_privacyWarnLbl->setVisible(!pWarn.empty());
    const bool privActive = m_ctrl.stripAll() || m_ctrl.stripCameraIdentity() || m_ctrl.stripGps();
    m_secPrivacy->setSubtitle(
        m_ctrl.privacyMixed()
            ? tr("OptionsColumn", "Mixed")
            : (privActive ? tr("OptionsColumn", "Active") : ""));
    m_syncing = false;
}

}  // namespace ege
