#pragma once

#include <atomic>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <guik/guik.hpp>

#include "ui/AsyncThumbnailCache.h"
#include "ui/OsmTileProvider.h"

class AppController;

namespace ege {

/// Workspace 2 ("2. Map"): Full-canvas interactive GPU OSM map + bottom Filmstrip + dedicated GPS inspector.
class MapWorkspaceView {
public:
    MapWorkspaceView(guik::ApplicationContext& app,
                     guik::Window* win,
                     guik::Widget* parent,
                     AppController& controller,
                     AsyncThumbnailCache& sharedCache,
                     std::function<void()> onRequestOpenExport);
    ~MapWorkspaceView();

    [[nodiscard]] guik::Widget* root() const noexcept { return m_root; }
    void rebuildFilmstrip();
    void syncSelection();
    void syncFromController();
    void refreshTexts();

private:
    void requestVisibleFilmstripThumbs(size_t first, size_t last);

    guik::ApplicationContext& m_app;
    guik::Window* m_win = nullptr;
    AppController& m_ctrl;
    AsyncThumbnailCache& m_thumbCache;
    std::function<void()> m_onRequestOpenExport;

    guik::Widget* m_root = nullptr;

    // Left: toolbar + full-height MapView + bottom Filmstrip
    guik::Label* m_titleLbl = nullptr;
    guik::Label* m_pinLbl = nullptr;
    guik::Button* m_fitBtn = nullptr;
    guik::Button* m_clearPinBtn = nullptr;
    guik::MapView* m_map = nullptr;
    guik::ThumbnailGrid* m_filmstrip = nullptr;
    std::shared_ptr<OsmTileProvider> m_provider;

    // Right: dedicated Location inspector
    guik::Label* m_secTitleLbl = nullptr;
    guik::SegmentedButton* m_geoModeSeg = nullptr;
    guik::Button* m_neighboursBtn = nullptr;
    guik::Button* m_stripGpsBtn = nullptr;
    guik::PathPicker* m_trackPicker = nullptr;
    guik::Checkbox* m_chkUnlimitedTime = nullptr;
    guik::Widget* m_tolPane = nullptr;
    guik::Label* m_interpLbl = nullptr;
    guik::Label* m_extrapLbl = nullptr;
    guik::InputStepper* m_interpMin = nullptr;
    guik::InputStepper* m_extrapMin = nullptr;
    guik::Checkbox* m_chkPlaceNames = nullptr;
    guik::Label* m_hintLbl = nullptr;
    guik::Label* m_geoStatusLbl = nullptr;
    guik::Label* m_summaryLbl = nullptr;
    guik::Button* m_reviewExportBtn = nullptr;

    std::vector<std::pair<uint64_t, std::string>> m_stripIdPaths;
    std::shared_ptr<std::atomic<bool>> m_alive = std::make_shared<std::atomic<bool>>(true);
    bool m_hasCenteredOnce = false;
    bool m_syncing = false;
};

}  // namespace ege
