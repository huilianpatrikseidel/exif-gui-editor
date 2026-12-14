#pragma once

#include <guik/guik.hpp>

class AppController;

namespace ege {

/// File details inspector section (filename, EXIF camera/exposure/GPS summary, copy-to-targets).
class FileInspectorSection {
public:
    FileInspectorSection(guik::ApplicationContext& app,
                         guik::Widget* host,
                         AppController& controller);

    void refreshTexts();
    void syncFromController();

private:
    AppController& m_ctrl;

    guik::CollapsibleSection* m_secInspector = nullptr;
    guik::Label* m_inspFileLbl = nullptr;
    guik::Label* m_inspDateLbl = nullptr;
    guik::Label* m_inspCameraLbl = nullptr;
    guik::Label* m_inspExposureLbl = nullptr;
    guik::Label* m_inspGpsLbl = nullptr;
    guik::Label* m_inspMetaLbl = nullptr;
    guik::Widget* m_copyRow = nullptr;
    guik::Label* m_copyLbl = nullptr;
    guik::Button* m_copyDateBtn = nullptr;
    guik::Button* m_copyGpsBtn = nullptr;
    guik::Button* m_copyMetaBtn = nullptr;
};

}  // namespace ege
