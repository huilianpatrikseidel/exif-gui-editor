#pragma once

#include <guik/guik.hpp>

class AppController;
struct MediaFile;

namespace ege {

/// Descriptive & technical EXIF/IPTC/XMP metadata editing section.
class MetadataOptionsSection {
public:
    MetadataOptionsSection(guik::ApplicationContext& app,
                           guik::Widget* host,
                           AppController& controller);

    void refreshTexts();
    void syncFromController();

private:
    AppController& m_ctrl;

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
    guik::Label* m_tzLbl = nullptr;
    guik::Textbox* m_tzBox = nullptr;
    guik::Label* m_orientationLbl = nullptr;
    guik::DropdownList* m_orientationDrop = nullptr;
    bool m_syncing = false;
};

}  // namespace ege
