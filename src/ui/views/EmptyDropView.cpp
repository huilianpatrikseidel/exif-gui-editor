#include "ui/views/EmptyDropView.h"

#include "common/I18n.h"
#include "core/AppSettings.h"
#include "ui/AppController.h"

namespace ege {

EmptyDropView::EmptyDropView(guik::ApplicationContext& app, guik::Window* win,
                             guik::Widget* parent, AppController& controller)
    : m_app(app), m_win(win), m_ctrl(controller) {
    m_root = parent->emplaceChild<guik::Container>(&app);
    m_root->setVariant(guik::ContainerVariant::Transparent);
    m_root->style().flex_grow = 1.0f;
    m_root->style().direction = guik::FlexDirection::Column;
    m_root->style().justify_content = guik::JustifyContent::Center;
    m_root->style().align_items = guik::AlignItems::Center;
    m_root->style().padding = guik::Insets::all(24.0f);

    auto* card = m_root->emplaceChild<guik::Container>(&app);
    card->setVariant(guik::ContainerVariant::Surface);
    card->setCornerRadius(12.0f);
    card->style().width = 520.0f;
    card->style().padding = {34.0f, 36.0f, 32.0f, 36.0f};
    card->style().direction = guik::FlexDirection::Column;
    card->style().align_items = guik::AlignItems::Center;
    card->style().gap = 12.0f;

    auto* folderIcon = card->emplaceChild<guik::Icon>("folder", 42.0f, &app);
    folderIcon->setTint(app.tokens().color.accent.primary);
    folderIcon->style().margin = {0.0f, 0.0f, 4.0f, 0.0f};

    m_titleLbl = card->emplaceChild<guik::Label>("", &app);
    m_titleLbl->setFontSize(18.0f);
    m_titleLbl->setFontWeight(600);
    m_titleLbl->setAlign(guik::TextAlignH::Center);
    m_titleLbl->style().width = 440.0f;
    m_titleLbl->style().height = 28.0f;

    m_hintLbl = card->emplaceChild<guik::Label>("", &app);
    m_hintLbl->setFontSize(13.0f);
    m_hintLbl->setMuted(true);
    m_hintLbl->setWordWrap(true);
    m_hintLbl->setAlign(guik::TextAlignH::Center);
    m_hintLbl->style().width = 440.0f;
    m_hintLbl->style().height = 46.0f;

    auto* btnRow = card->emplaceChild<guik::Widget>(&app);
    btnRow->style().direction = guik::FlexDirection::Row;
    btnRow->style().justify_content = guik::JustifyContent::Center;
    btnRow->style().gap = 10.0f;
    btnRow->style().margin = {8.0f, 0.0f, 0.0f, 0.0f};

    m_openFolderBtn = btnRow->emplaceChild<guik::Button>("", guik::ButtonVariant::Primary, &app);
    m_openFolderBtn->setLeadingIcon("folder");
    m_openFolderBtn->style().width = 168.0f;
    m_openFolderBtn->onClick.connect([this]() {
        guik::FileDialogs::openFolder(
            m_app, m_win, AppSettings::instance().lastSourceFolder(),
            [this](std::string selected) {
                if (!selected.empty()) {
                    AppSettings::instance().setLastSourceFolder(selected);
                    m_ctrl.openPaths({selected});
                }
            });
    });

    m_openFilesBtn = btnRow->emplaceChild<guik::Button>("", guik::ButtonVariant::Outline, &app);
    m_openFilesBtn->style().width = 156.0f;
    m_openFilesBtn->onClick.connect([this]() {
        guik::FileDialogs::openFiles(
            m_app, m_win,
            {{"Photos & Videos", "jpg;jpeg;heic;tif;tiff;png;dng;cr2;cr3;nef;arw;orf;rw2;raf;mp4;mov;m4v;3gp"},
             {"All files", "*"}},
            true,
            AppSettings::instance().lastSourceFolder(),
            [this](std::vector<std::string> files) {
                if (!files.empty()) m_ctrl.openPaths(files);
            });
    });

    refreshTexts();
}

void EmptyDropView::refreshTexts() {
    m_titleLbl->setText(tr("EmptyDropView", "Drop photos or videos here"));
    m_hintLbl->setText(tr("EmptyDropView",
                          "Folders are scanned; sub-folders are included.\n"
                          "JPEG, HEIC, raw, MP4 and MOV are read and written."));
    m_openFolderBtn->setLabel(tr("EmptyDropView", "Open folder…"));
    m_openFilesBtn->setLabel(tr("EmptyDropView", "Open files…"));
}

}  // namespace ege
