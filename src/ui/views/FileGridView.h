#pragma once

#include <memory>
#include <string>
#include <unordered_map>

#include <guik/guik.hpp>

class AppController;

namespace ege {

class FileGridView {
public:
    FileGridView(guik::ApplicationContext& app, guik::Widget* parent,
                 AppController& controller, guik::AsyncThumbnailCache& sharedCache);

    void rebuildItems();
    void syncSelection();
    void refreshTexts();

private:
    guik::ApplicationContext& m_app;
    AppController& m_ctrl;
    guik::AsyncThumbnailCache& m_thumbCache;

    guik::Widget* m_root = nullptr;
    guik::ProgressBar* m_loadingBar = nullptr;
    guik::ThumbnailGrid* m_grid = nullptr;
    guik::Container* m_emptyFilterBox = nullptr;
    guik::Label* m_emptyFilterTitle = nullptr;
    guik::Label* m_emptyFilterHint = nullptr;
    guik::Button* m_clearFilterBtn = nullptr;
};

}  // namespace ege
