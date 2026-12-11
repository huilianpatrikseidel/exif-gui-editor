#pragma once

#include <memory>
#include <string>
#include <unordered_map>

#include <guik/guik.hpp>

#include "ui/AsyncThumbnailCache.h"

class AppController;

namespace ege {

class FileGridView {
public:
    FileGridView(guik::ApplicationContext& app, guik::Widget* parent,
                 AppController& controller, AsyncThumbnailCache& sharedCache);

    void rebuildItems();
    void syncSelection();
    void refreshTexts();

private:
    void requestVisibleThumbnails(size_t first, size_t last);

    guik::ApplicationContext& m_app;
    AppController& m_ctrl;
    AsyncThumbnailCache& m_thumbCache;

    guik::Widget* m_root = nullptr;
    guik::ProgressBar* m_loadingBar = nullptr;
    guik::ThumbnailGrid* m_grid = nullptr;
    guik::Container* m_emptyFilterBox = nullptr;
    guik::Label* m_emptyFilterTitle = nullptr;
    guik::Label* m_emptyFilterHint = nullptr;
    guik::Button* m_clearFilterBtn = nullptr;

    std::vector<std::pair<uint64_t, std::string>> m_visibleIdPaths;
    size_t m_lastFirst = 0;
    size_t m_lastLast = 0;
};

}  // namespace ege
