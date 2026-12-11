#pragma once

#include <functional>
#include <string>
#include <vector>

#include <guik/guik.hpp>

class AppController;

namespace ege {

/// Workspace 1 ("1. Gallery") right inspector: Date & time, Rename, Metadata, Privacy.
class OptionsColumnView {
public:
    OptionsColumnView(guik::ApplicationContext& app,
                      guik::Widget* parent,
                      AppController& controller,
                      std::function<void()> onRequestOpenExport,
                      std::function<void()> onRequestManagePresets);

    void syncFromController();
    void refreshTexts();

private:
    void buildInspectorSection(guik::Widget* host);
    void buildDateSection(guik::Widget* host);
    void buildRenameSection(guik::Widget* host);
    void buildMetadataSection(guik::Widget* host);
    void buildPrivacySection(guik::Widget* host);
    void rebuildPresetDropdown();
    void syncInspectorFromSelected();

    guik::ApplicationContext& m_app;
    AppController& m_ctrl;
    std::function<void()> m_onRequestOpenExport;
    std::function<void()> m_onRequestManagePresets;

    guik::Container* m_root = nullptr;
    guik::ScrollView* m_scroll = nullptr;

    // 0. File Details (EXIF Inspector for Selected Photo)
    guik::CollapsibleSection* m_secInspector = nullptr;
    guik::Label* m_inspFileLbl = nullptr;
    guik::Label* m_inspDateLbl = nullptr;
    guik::Label* m_inspCameraLbl = nullptr;
    guik::Label* m_inspExposureLbl = nullptr;
    guik::Label* m_inspGpsLbl = nullptr;
    guik::Label* m_inspMetaLbl = nullptr;

    // 1. Date & Time
    guik::CollapsibleSection* m_secDate = nullptr;
    guik::SegmentedButton* m_dateModeSeg = nullptr;
    guik::Widget* m_shiftPane = nullptr;
    guik::InputStepper* m_shiftDays = nullptr;
    guik::InputStepper* m_shiftHours = nullptr;
    guik::InputStepper* m_shiftMins = nullptr;
    guik::InputStepper* m_shiftSecs = nullptr;
    guik::Widget* m_absPane = nullptr;
    guik::Checkbox* m_chkApplyDate = nullptr;
    guik::CalendarPicker* m_absCalendar = nullptr;
    guik::Checkbox* m_chkApplyTime = nullptr;
    guik::InputStepper* m_absHour = nullptr;
    guik::InputStepper* m_absMin = nullptr;
    guik::InputStepper* m_absSec = nullptr;
    guik::Label* m_fromNameHint = nullptr;
    guik::InputStepper* m_incStepper = nullptr;
    guik::Checkbox* m_chkSetMod = nullptr;
    guik::Checkbox* m_chkSetCreated = nullptr;

    // 2. Rename
    guik::CollapsibleSection* m_secRename = nullptr;
    guik::DropdownList* m_presetDrop = nullptr;
    guik::Button* m_managePresetsBtn = nullptr;
    guik::Textbox* m_renameMaskBox = nullptr;
    guik::Label* m_renameErrLbl = nullptr;
    guik::Label* m_renameTokensLbl = nullptr;
    std::vector<std::string> m_presetMasks;

    // 3. Metadata
    guik::CollapsibleSection* m_secMeta = nullptr;
    guik::Button* m_loadMetaBtn = nullptr;
    guik::Label* m_copyrightLbl = nullptr;
    guik::Textbox* m_copyrightBox = nullptr;
    guik::Label* m_creatorLbl = nullptr;
    guik::Textbox* m_creatorBox = nullptr;
    guik::Label* m_creditLbl = nullptr;
    guik::Textbox* m_creditBox = nullptr;
    guik::Label* m_captionLbl = nullptr;
    guik::Textbox* m_captionBox = nullptr;
    guik::Label* m_keywordsLbl = nullptr;
    guik::Textbox* m_keywordsBox = nullptr;

    // 4. Privacy
    guik::CollapsibleSection* m_secPrivacy = nullptr;
    guik::Checkbox* m_chkStripAll = nullptr;
    guik::Checkbox* m_chkKeepDates = nullptr;
    guik::Checkbox* m_chkStripCam = nullptr;
    guik::Checkbox* m_chkStripGps = nullptr;
    guik::Label* m_privacyWarnLbl = nullptr;

    // Pinned Footer
    guik::Label* m_summaryLbl = nullptr;
    guik::Button* m_reviewExportBtn = nullptr;

    bool m_syncing = false;
};

}  // namespace ege
