#pragma once

#include <guik/guik.hpp>

class AppController;

namespace ege {

class EmptyDropView {
public:
    EmptyDropView(guik::ApplicationContext& app, guik::Window* win,
                  guik::Widget* parent, AppController& controller);

    [[nodiscard]] guik::Widget* root() const noexcept { return m_root; }
    void refreshTexts();

private:
    guik::ApplicationContext& m_app;
    guik::Window* m_win = nullptr;
    AppController& m_ctrl;

    guik::Container* m_root = nullptr;
    guik::Label* m_titleLbl = nullptr;
    guik::Label* m_hintLbl = nullptr;
    guik::Button* m_openFolderBtn = nullptr;
    guik::Button* m_openFilesBtn = nullptr;
};

}  // namespace ege
