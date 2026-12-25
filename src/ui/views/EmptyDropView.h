#pragma once

#include <guik/guik.hpp>

class AppController;

namespace ege {

class EmptyDropView {
public:
    EmptyDropView(guik::ApplicationContext& app, guik::Window* win,
                  guik::Widget* parent, AppController& controller);

    [[nodiscard]] guik::Widget* root() const noexcept { return m_emptyState; }
    void refreshTexts();

private:
    void promptOpenFolder();
    void promptOpenFiles();

    guik::ApplicationContext& m_app;
    guik::Window* m_win = nullptr;
    AppController& m_ctrl;

    guik::EmptyState* m_emptyState = nullptr;
};

}  // namespace ege
