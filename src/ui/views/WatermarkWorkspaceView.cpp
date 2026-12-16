#include "ui/views/WatermarkWorkspaceView.h"
#include "ui/views/UiConstants.h"

#include "common/I18n.h"
#include "common/Utf8.h"
#include "core/FileFilter.h"
#include "imaging/ThumbnailProvider.h"
#include "imaging/WatermarkRenderer.h"
#include "ui/AppController.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <span>

namespace ege {

WatermarkWorkspaceView::WatermarkWorkspaceView(guik::ApplicationContext& app,
                                               guik::Window* win,
                                               guik::Widget* parent,
                                               AppController& controller,
                                               AsyncThumbnailCache& sharedCache,
                                               std::function<void()> onRequestOpenExport)
    : m_app(app)
    , m_win(win)
    , m_ctrl(controller)
    , m_thumbCache(sharedCache)
    , m_onRequestOpenExport(std::move(onRequestOpenExport)) {
    m_root = parent->emplaceChild<guik::Widget>(&app);
    m_root->style().flex_grow = 1.0f;
    m_root->style().min_height = 0.0f;
    m_root->style().min_width = 0.0f;
    m_root->style().direction = guik::FlexDirection::Row;
    m_root->setVisible(false);

    // --- Left: Preview Toolbar + Live ImageViewport + Bottom Filmstrip -------
    auto* leftCol = m_root->emplaceChild<guik::Widget>(&app);
    leftCol->style().flex_grow = 1.0f;
    leftCol->style().min_height = 0.0f;
    leftCol->style().min_width = 0.0f;
    leftCol->style().direction = guik::FlexDirection::Column;

    auto* header = leftCol->emplaceChild<guik::Container>(&app);
    header->setVariant(guik::ContainerVariant::Surface);
    header->style().height = 42.0f;
    header->style().flex_shrink = 0.0f;
    header->style().direction = guik::FlexDirection::Row;
    header->style().align_items = guik::AlignItems::Center;
    header->style().padding = {4.0f, 12.0f, 4.0f, 14.0f};
    header->style().gap = 8.0f;

    m_titleLbl = header->emplaceChild<guik::Label>("", &app);
    m_titleLbl->setFontWeight(600);
    m_titleLbl->style().width = 130.0f;

    m_resolvedLbl = header->emplaceChild<guik::Label>("", &app);
    m_resolvedLbl->setFontSize(12.0f);
    m_resolvedLbl->setMuted(true);
    m_resolvedLbl->style().flex_grow = 1.0f;

    m_gridBtn = header->emplaceChild<guik::Button>("", guik::ButtonVariant::Outline, &app);
    m_gridBtn->setLeadingIcon("grid");
    m_gridBtn->style().width = 128.0f;
    m_gridBtn->style().height = 28.0f;
    m_gridBtn->onClick.connect([this]() {
        m_showRuleOfThirds = !m_showRuleOfThirds;
        m_gridBtn->setVariant(m_showRuleOfThirds ? guik::ButtonVariant::Primary : guik::ButtonVariant::Outline);
        m_viewport->setShowGridOverlay(m_showRuleOfThirds);
    });

    m_resetZoomBtn = header->emplaceChild<guik::Button>("", guik::ButtonVariant::Outline, &app);
    m_resetZoomBtn->setLeadingIcon("zoom_reset");
    m_resetZoomBtn->style().width = 120.0f;
    m_resetZoomBtn->style().height = 28.0f;
    m_resetZoomBtn->onClick.connect([this]() { m_viewport->resetView(); });

    m_viewport = leftCol->emplaceChild<guik::ImageViewport>(&app);
    m_viewport->style().flex_grow = 1.0f;
    m_viewport->style().min_height = 0.0f;
    m_viewport->setShowHud(true);

    m_filmstrip = leftCol->emplaceChild<guik::ThumbnailGrid>(&app);
    m_filmstrip->setLayoutMode(guik::ThumbnailLayoutMode::Filmstrip);
    m_filmstrip->setMultiSelectEnabled(true);
    m_filmstrip->style().height = 104.0f;
    m_filmstrip->style().flex_shrink = 0.0f;
    m_filmstrip->setCellSize(96.0f, 84.0f);
    m_filmstrip->onMultiSelectionChanged.connect([this](const std::vector<uint64_t>& ids) {
        const uint64_t primary = m_filmstrip ? m_filmstrip->selectedId() : 0;
        m_ctrl.setSelectedFileIds(ids, primary);
        ensureBaseImageLoaded();
    });
    m_filmstrip->onVisibleRangeChanged.connect([this](size_t first, size_t last) {
        requestVisibleFilmstripThumbs(first, last);
    });
    m_thumbCache.onThumbnailReady.connect([this](uint64_t id, guik::TextureHandle tex, guik::Vec2I pxSize) {
        m_filmstrip->setItemTexture(id, tex, pxSize);
    });

    // --- Right: Dedicated Watermark Inspector --------------------------------
    auto* rightPanel = m_root->emplaceChild<guik::Container>(&app);
    rightPanel->setVariant(guik::ContainerVariant::Surface);
    rightPanel->style().width = ui::kInspectorPanelWidth;
    rightPanel->style().min_height = 0.0f;
    rightPanel->style().direction = guik::FlexDirection::Column;

    auto* scroll = rightPanel->emplaceChild<guik::ScrollView>(&app);
    scroll->style().flex_grow = 1.0f;
    scroll->style().min_height = 0.0f;
    scroll->style().min_width = 0.0f;
    scroll->style().direction = guik::FlexDirection::Column;
    scroll->style().padding = guik::Insets::all(14.0f);
    scroll->style().gap = 10.0f;

    m_secTitleLbl = scroll->emplaceChild<guik::Label>("", &app);
    m_secTitleLbl->setFontSize(14.0f);
    m_secTitleLbl->setFontWeight(600);

    m_chkWmEnable = scroll->emplaceChild<guik::Checkbox>("", &app);
    m_chkWmEnable->onValueChanged.connect([this](guik::CheckState st) {
        if (!m_syncing) m_ctrl.setWatermarkEnabled(st == guik::CheckState::Checked);
    });

    m_tplLbl = scroll->emplaceChild<guik::Label>("", &app);
    m_tplLbl->setFontSize(12.0f);
    m_tplLbl->setMuted(true);

    m_wmTextBox = scroll->emplaceChild<guik::Textbox>("", &app);
    m_wmTextBox->setClearable(true);
    m_wmTextBox->onValueChanged.connect([this](std::string_view t) {
        if (!m_syncing) m_ctrl.setWatermarkText(std::string(t));
    });
    m_wmTextBox->onClear.connect([this]() { m_ctrl.setWatermarkText({}); });

    // Quick-insert token buttons (2 compact rows)
    auto addTokenRow = [&](std::initializer_list<const char*> tokens) {
        auto* row = scroll->emplaceChild<guik::Widget>(&m_app);
        row->style().direction = guik::FlexDirection::Row;
        row->style().gap = 6.0f;
        for (const char* tok : tokens) {
            auto* b = row->emplaceChild<guik::Button>(tok, guik::ButtonVariant::Secondary, &m_app);
            b->style().flex_grow = 1.0f;
            b->style().min_width = 56.0f;
            b->style().height = 26.0f;
            std::string tokenStr(tok);
            b->onClick.connect([this, tokenStr]() {
                std::string cur = m_ctrl.watermarkText();
                if (!cur.empty() && cur.back() != ' ') cur += " ";
                cur += tokenStr;
                m_ctrl.setWatermarkText(cur);
                if (!m_ctrl.watermarkEnabled()) m_ctrl.setWatermarkEnabled(true);
            });
        }
    };
    addTokenRow({"{datetime}", "{date}", "{camera}"});
    addTokenRow({"{caption}", "{copyright}"});

    m_posLbl = scroll->emplaceChild<guik::Label>("", &app);
    m_posLbl->setFontSize(12.0f);
    m_posLbl->setMuted(true);

    m_wmPosDrop = scroll->emplaceChild<guik::DropdownList>(&app);
    m_wmPosDrop->onSelectionChanged.connect([this](size_t idx, std::string_view) {
        if (!m_syncing) m_ctrl.setWatermarkPosition(static_cast<int>(idx));
    });

    auto* row = scroll->emplaceChild<guik::Widget>(&app);
    row->style().direction = guik::FlexDirection::Row;
    row->style().gap = 8.0f;
    m_wmSizeStep = row->emplaceChild<guik::InputStepper>(&app);
    m_wmSizeStep->setRange(1.0, 15.0, 1.0);
    m_wmSizeStep->setValue(4.0, false);
    m_wmSizeStep->setSuffix("% sz");
    m_wmSizeStep->style().flex_grow = 1.0f;
    m_wmSizeStep->onValueChanged.connect([this](double v, double) {
        if (!m_syncing) m_ctrl.setWatermarkSizePercent(static_cast<int>(std::round(v)));
    });
    m_wmOpacStep = row->emplaceChild<guik::InputStepper>(&app);
    m_wmOpacStep->setRange(10.0, 100.0, 5.0);
    m_wmOpacStep->setValue(85.0, false);
    m_wmOpacStep->setSuffix("% op");
    m_wmOpacStep->style().flex_grow = 1.0f;
    m_wmOpacStep->onValueChanged.connect([this](double v, double) {
        if (!m_syncing) m_ctrl.setWatermarkOpacity(v / 100.0);
    });

    m_chkWmShadow = scroll->emplaceChild<guik::Checkbox>("", &app);
    m_chkWmShadow->setCheckState(guik::CheckState::Checked, false);
    m_chkWmShadow->onValueChanged.connect([this](guik::CheckState st) {
        if (!m_syncing) m_ctrl.setWatermarkDropShadow(st == guik::CheckState::Checked);
    });

    m_noteLbl = scroll->emplaceChild<guik::Label>("", &app);
    m_noteLbl->setFontSize(11.5f);
    m_noteLbl->setMuted(true);
    m_noteLbl->setWordWrap(true);

    auto* footer = rightPanel->emplaceChild<guik::Container>(&app);
    footer->setVariant(guik::ContainerVariant::Elevated);
    footer->style().direction = guik::FlexDirection::Column;
    footer->style().flex_shrink = 0.0f;
    footer->style().padding = {
        ui::kActionFooterPadTop, ui::kActionFooterPadSide,
        ui::kActionFooterPadBottom, ui::kActionFooterPadSide
    };
    footer->style().gap = ui::kActionFooterGap;

    m_summaryLbl = footer->emplaceChild<guik::Label>("", &app);
    m_summaryLbl->setFontSize(12.0f);
    m_summaryLbl->setWordWrap(true);
    m_summaryLbl->setMuted(true);

    m_reviewExportBtn = footer->emplaceChild<guik::Button>("", guik::ButtonVariant::Primary, &app);
    m_reviewExportBtn->style().height = ui::kActionFooterButtonHeight;
    m_reviewExportBtn->onClick.connect([this]() {
        if (m_onRequestOpenExport) m_onRequestOpenExport();
    });

    refreshTexts();
}

WatermarkWorkspaceView::~WatermarkWorkspaceView() {
    ++m_loadGen;
    destroyPreviewTexture();
}

void WatermarkWorkspaceView::destroyPreviewTexture() {
    if (m_previewTex != 0 && m_app.renderer()) {
        m_app.renderer()->destroyTexture(m_previewTex);
        m_previewTex = 0;
    }
}

void WatermarkWorkspaceView::setActive(bool active) {
    m_active = active;
    if (m_root) m_root->setVisible(active);
    if (active) {
        ensureBaseImageLoaded();
    }
}

void WatermarkWorkspaceView::refreshTexts() {
    m_syncing = true;
    m_titleLbl->setText(tr("WatermarkWorkspace", "Live preview"));
    m_gridBtn->setLabel(tr("WatermarkWorkspace", "Rule of thirds"));
    m_resetZoomBtn->setLabel(tr("WatermarkWorkspace", "Reset zoom"));
    m_viewport->setEmptyMessage(tr("WatermarkWorkspace",
                                   "Select a photo below to preview the watermark live."));
    m_secTitleLbl->setText(tr("OptionsColumn", "Watermark"));
    m_chkWmEnable->setLabel(tr("WatermarkSection", "Stamp watermark on JPEGs"));
    m_tplLbl->setText(tr("WatermarkSection", "Text template"));
    m_wmTextBox->setPlaceholder(tr("WatermarkSection", "e.g. {date} - {caption}"));
    m_posLbl->setText(tr("WatermarkSection", "Position"));
    m_wmPosDrop->setOptions({
        tr("WatermarkSection", "Bottom-Right"),
        tr("WatermarkSection", "Bottom-Left"),
        tr("WatermarkSection", "Top-Right"),
        tr("WatermarkSection", "Top-Left"),
        tr("WatermarkSection", "Center"),
    });
    m_chkWmShadow->setLabel(tr("WatermarkSection", "Contrast shadow"));
    m_noteLbl->setText(tr("WatermarkSection",
                          "Watermarks are stamped directly onto JPEG photos. "
                          "Original EXIF and metadata are preserved."));
    m_reviewExportBtn->setLabel(tr("OptionsColumn", "Review & Export →"));
    m_syncing = false;
    syncFromController();
}

void WatermarkWorkspaceView::rebuildFilmstrip() {
    auto* model = m_ctrl.fileModel();
    if (!model) return;
    const size_t n = model->visibleRowCount();
    const auto& tok = m_app.tokens();

    std::vector<guik::ThumbnailItem> items;
    items.reserve(n);
    m_stripIdPaths.clear();
    m_stripIdPaths.reserve(n);

    for (size_t i = 0; i < n; ++i) {
        const auto td = model->tileAtVisibleRow(i);
        guik::ThumbnailItem it;
        it.id = td.id;
        it.filename = td.fileName;
        it.placeholder_ext = td.extUpper;
        const bool isJpeg = WatermarkRenderer::isSupported(td.path);
        const auto* edit = m_ctrl.editStateForId(td.id);
        const bool fileWm = edit && edit->watermark.enabled && !edit->watermark.text.empty();
        if (isJpeg && fileWm) {
            it.badge_text = "WM";
            it.badge_bg = tok.color.accent.primary;
            it.badge_fg = tok.color.accent.on_primary;
        } else if (!isJpeg) {
            it.badge_text = td.extUpper;
            it.badge_bg = tok.color.bg.surface_elevated;
            it.badge_fg = tok.color.text.muted;
        }
        const auto cached = m_thumbCache.lookupOrRequest(td.id, i < ui::kInitialThumbPrefetch ? td.path : std::string{});
        it.texture = cached.texture;
        it.texture_size = cached.pixelSize;

        m_stripIdPaths.emplace_back(td.id, td.path);
        items.push_back(std::move(it));
    }
    m_filmstrip->setItems(std::move(items));
    m_filmstrip->setSelectedIds(m_ctrl.selectedFileIds(), m_ctrl.selectedFileId(), false);
    if (m_active) ensureBaseImageLoaded();
}

void WatermarkWorkspaceView::syncSelection() {
    if (m_filmstrip) {
        m_filmstrip->setSelectedIds(m_ctrl.selectedFileIds(), m_ctrl.selectedFileId(), false);
        m_filmstrip->scrollToId(m_ctrl.selectedFileId());
    }
    if (m_active) ensureBaseImageLoaded();
}

void WatermarkWorkspaceView::requestVisibleFilmstripThumbs(size_t first, size_t last) {
    if (m_stripIdPaths.empty()) return;
    const size_t lo = (first >= 2) ? (first - 2) : 0;
    const size_t hi = std::min(m_stripIdPaths.size(), last + 4);
    for (size_t i = lo; i < hi; ++i) {
        const auto& [id, path] = m_stripIdPaths[i];
        const auto cached = m_thumbCache.lookupOrRequest(id, path);
        if (cached.texture != 0) {
            m_filmstrip->setItemTexture(id, cached.texture, cached.pixelSize);
        }
    }
}

void WatermarkWorkspaceView::ensureBaseImageLoaded() {
    const MediaFile* f = m_ctrl.selectedFile();
    if (!f) {
        m_loadedPath.clear();
        m_baseImage = {};
        destroyPreviewTexture();
        m_viewport->setImageTexture(0, {0, 0});
        m_resolvedLbl->setText("");
        return;
    }
    if (m_loadedPath == f->path && m_baseImage.isValid()) {
        recompositePreview();
        return;
    }

    m_loadedPath = f->path;
    const uint64_t gen = ++m_loadGen;
    const std::string pathCopy = f->path;
    auto decoded = std::make_shared<ThumbnailProvider::Result>();

    // Decode at crisp 1400px preview resolution asynchronously on guik::TaskPool
    m_app.taskPool().submitTask(
        guik::TaskPriority::Normal,
        "WatermarkPreview",
        [pathCopy, decoded](const guik::CancellationToken& tok, auto) {
            if (tok.isCancelled()) return;
            *decoded = ThumbnailProvider::thumbnailFor(pathCopy, 1400, 1400);
        },
        [this, gen, pathCopy, decoded]() {
            if (gen != m_loadGen || m_loadedPath != pathCopy) return;
            m_baseImage = std::move(decoded->image);
            m_viewport->resetView();
            recompositePreview();
        });
}

void WatermarkWorkspaceView::recompositePreview() {
    const MediaFile* f = m_ctrl.selectedFile();
    if (!f || !m_baseImage.isValid() || !m_app.renderer()) return;

    ImageBuffer composed = m_baseImage;
    const bool isJpeg = WatermarkRenderer::isSupported(f->path);
    const auto* fileEdit = m_ctrl.editStateForId(
        m_ctrl.selectedFileId() != 0 ? m_ctrl.selectedFileId()
                                     : (m_ctrl.fileModel() && m_ctrl.fileModel()->visibleRowCount() > 0
                                            ? m_ctrl.fileModel()->tileAtVisibleRow(0).id
                                            : 0));
    const auto wmOpts = fileEdit ? fileEdit->watermark : m_ctrl.watermarkOptions();
    const bool wmOn = wmOpts.enabled && !wmOpts.text.empty();

    std::string hud = f->fileName();
    if (!isJpeg) {
        m_resolvedLbl->setText(tr("WatermarkWorkspace",
                                  "Non-JPEG file — watermarks are stamped only on JPEG photos."));
    } else if (!wmOn) {
        m_resolvedLbl->setText(tr("WatermarkWorkspace",
                                  "Previewing without watermark (enable on the right to burn onto JPEG)."));
    } else {
        const auto meta = fileEdit ? fileEdit->metadata : m_ctrl.metadataChange();
        const std::string cap = !meta.caption.empty() ? meta.caption : f->caption;
        const std::string copy = !meta.copyright.empty() ? meta.copyright : f->copyright;
        const std::string resolved = WatermarkRenderer::formatText(
            wmOpts.text, f->captureTime, cap, copy, FileFilter::cameraOf(*f));
        WatermarkRenderer::render(composed, wmOpts, resolved);
        m_resolvedLbl->setText(resolved.empty() ? f->fileName() : ("\"" + resolved + "\""));
        hud += " • " + std::to_string(composed.width) + "x" + std::to_string(composed.height) + " (WYSIWYG)";
    }

    destroyPreviewTexture();
    m_previewTex = m_app.renderer()->createTextureRgba8(
        composed.width, composed.height,
        std::span<const uint8_t>(composed.rgba.data(), composed.rgba.size()));
    m_viewport->setHudText(hud);
    m_viewport->setImageTexture(m_previewTex, {composed.width, composed.height}, "sRGB");
    if (m_win) m_win->requestRepaint();
}

void WatermarkWorkspaceView::syncFromController() {
    m_syncing = true;
    m_chkWmEnable->setCheckState(m_ctrl.watermarkEnabled() ? guik::CheckState::Checked : guik::CheckState::Unchecked, false);
    if (m_wmTextBox->text() != m_ctrl.watermarkText()) {
        m_wmTextBox->setText(m_ctrl.watermarkText(), false);
    }
    m_wmPosDrop->setSelectedIndex(static_cast<size_t>(m_ctrl.watermarkPosition()), false);
    m_wmSizeStep->setValue(static_cast<double>(m_ctrl.watermarkSizePercent()), false);
    m_wmOpacStep->setValue(std::round(m_ctrl.watermarkOpacity() * 100.0), false);
    m_chkWmShadow->setCheckState(m_ctrl.watermarkDropShadow() ? guik::CheckState::Checked : guik::CheckState::Unchecked, false);
    m_summaryLbl->setText(m_ctrl.summaryText());
    m_reviewExportBtn->setEnabled(m_ctrl.hasFiles());
    m_syncing = false;

    if (m_active) {
        recompositePreview();
    }
}

}  // namespace ege
