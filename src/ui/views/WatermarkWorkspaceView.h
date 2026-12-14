#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include <guik/guik.hpp>

#include "imaging/ImageBuffer.h"
#include "ui/AsyncThumbnailCache.h"

class AppController;

namespace ege {

/// Workspace 3 ("3. Watermark"): Live WYSIWYG GPU Watermark preview + bottom Filmstrip + dedicated inspector.
class WatermarkWorkspaceView {
public:
    WatermarkWorkspaceView(guik::ApplicationContext& app,
                           guik::Window* win,
                           guik::Widget* parent,
                           AppController& controller,
                           AsyncThumbnailCache& sharedCache,
                           std::function<void()> onRequestOpenExport);
    ~WatermarkWorkspaceView();

    [[nodiscard]] guik::Widget* root() const noexcept { return m_root; }
    void setActive(bool active);
    void rebuildFilmstrip();
    void syncSelection();
    void syncFromController();
    void refreshTexts();

private:
    void ensureBaseImageLoaded();
    void recompositePreview();
    void destroyPreviewTexture();
    void requestVisibleFilmstripThumbs(size_t first, size_t last);

    guik::ApplicationContext& m_app;
    guik::Window* m_win = nullptr;
    AppController& m_ctrl;
    AsyncThumbnailCache& m_thumbCache;
    std::function<void()> m_onRequestOpenExport;

    guik::Widget* m_root = nullptr;
    bool m_active = false;

    // Left: toolbar + live ImageViewport + bottom Filmstrip
    guik::Label* m_titleLbl = nullptr;
    guik::Label* m_resolvedLbl = nullptr;
    guik::Button* m_gridBtn = nullptr;
    guik::Button* m_resetZoomBtn = nullptr;
    guik::ImageViewport* m_viewport = nullptr;
    guik::ThumbnailGrid* m_filmstrip = nullptr;

    // Right: dedicated Watermark inspector
    guik::Label* m_secTitleLbl = nullptr;
    guik::Checkbox* m_chkWmEnable = nullptr;
    guik::Label* m_tplLbl = nullptr;
    guik::Textbox* m_wmTextBox = nullptr;
    guik::Label* m_posLbl = nullptr;
    guik::DropdownList* m_wmPosDrop = nullptr;
    guik::InputStepper* m_wmSizeStep = nullptr;
    guik::InputStepper* m_wmOpacStep = nullptr;
    guik::Checkbox* m_chkWmShadow = nullptr;
    guik::Label* m_noteLbl = nullptr;
    guik::Label* m_summaryLbl = nullptr;
    guik::Button* m_reviewExportBtn = nullptr;

    std::vector<std::pair<uint64_t, std::string>> m_stripIdPaths;
    std::string m_loadedPath;
    ImageBuffer m_baseImage;
    guik::TextureHandle m_previewTex = 0;
    uint64_t m_loadGen = 0;
    bool m_showRuleOfThirds = false;
    bool m_syncing = false;
};

}  // namespace ege
