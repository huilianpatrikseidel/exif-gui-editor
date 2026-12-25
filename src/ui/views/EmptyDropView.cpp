#include "ui/views/EmptyDropView.h"

#include "common/I18n.h"
#include "core/AppSettings.h"
#include "ui/AppController.h"

namespace ege {

EmptyDropView::EmptyDropView(guik::ApplicationContext& app, guik::Window* win,
                             guik::Widget* parent, AppController& controller)
    : m_app(app), m_win(win), m_ctrl(controller) {
    m_emptyState = parent->emplaceChild<guik::EmptyState>(&app);
    m_emptyState->setCardWidth(520.0f);
    m_emptyState->setIcon("folder", 42.0f);
    refreshTexts();
}

void EmptyDropView::promptOpenFolder() {
    guik::FileDialogs::openFolder(
        m_app, m_win, AppSettings::instance().lastSourceFolder(),
        [this](std::string selected) {
            if (!selected.empty()) {
                AppSettings::instance().setLastSourceFolder(selected);
                m_ctrl.openPaths({selected});
            }
        });
}

void EmptyDropView::promptOpenFiles() {
    guik::FileDialogs::openFiles(
        m_app, m_win,
        {{"Photos & Videos", "jpg;jpeg;heic;tif;tiff;png;dng;cr2;cr3;nef;arw;orf;rw2;raf;mp4;mov;m4v;3gp"},
         {"All files", "*"}},
        true,
        AppSettings::instance().lastSourceFolder(),
        [this](std::vector<std::string> files) {
            if (!files.empty()) m_ctrl.openPaths(files);
        });
}

void EmptyDropView::refreshTexts() {
    if (!m_emptyState) return;
    m_emptyState->setTitle(tr("EmptyDropView", "Drop photos or videos here"));
    m_emptyState->setDescription(tr("EmptyDropView",
                                    "Folders are scanned; sub-folders are included.\n"
                                    "JPEG, HEIC, raw, MP4 and MOV are read and written."));
    m_emptyState->setActions({
        {"open_folder", tr("EmptyDropView", "Open folder…"), guik::ButtonVariant::Primary, "folder", 168.0f,
         [this]() { promptOpenFolder(); }},
        {"open_files", tr("EmptyDropView", "Open files…"), guik::ButtonVariant::Outline, "", 156.0f,
         [this]() { promptOpenFiles(); }},
    });
}

}  // namespace ege
