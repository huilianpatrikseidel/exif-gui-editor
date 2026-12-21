#include "ui/views/FileGridView.h"
#include "ui/views/UiConstants.h"

#include "common/I18n.h"
#include "ui/AppController.h"
#include "ui/FileGridModel.h"

#include <algorithm>

namespace ege {

FileGridView::FileGridView(guik::ApplicationContext& app, guik::Widget* parent,
                           AppController& controller, AsyncThumbnailCache& sharedCache)
    : m_app(app)
    , m_ctrl(controller)
    , m_thumbCache(sharedCache) {
    m_root = parent->emplaceChild<guik::Widget>(&app);
    m_root->style().flex_grow = 1.0f;
    m_root->style().min_height = 0.0f;
    m_root->style().min_width = 0.0f;
    m_root->style().direction = guik::FlexDirection::Column;

    m_loadingBar = m_root->emplaceChild<guik::ProgressBar>(&app);
    m_loadingBar->setIndeterminate(true);
    m_loadingBar->style().height = 3.0f;
    m_loadingBar->setVisible(false);

    m_grid = m_root->emplaceChild<guik::ThumbnailGrid>(&app);
    m_grid->style().flex_grow = 1.0f;
    m_grid->style().min_height = 0.0f;
    m_grid->style().min_width = 0.0f;
    m_grid->setCellSize(164.0f, 196.0f);
    m_grid->setMultiSelectEnabled(true);
    m_grid->setReorderEnabled(true);

    m_emptyFilterBox = m_root->emplaceChild<guik::Container>(&app);
    m_emptyFilterBox->setVariant(guik::ContainerVariant::Transparent);
    m_emptyFilterBox->style().flex_grow = 1.0f;
    m_emptyFilterBox->style().direction = guik::FlexDirection::Column;
    m_emptyFilterBox->style().justify_content = guik::JustifyContent::Center;
    m_emptyFilterBox->style().align_items = guik::AlignItems::Center;
    m_emptyFilterBox->style().gap = 10.0f;
    m_emptyFilterBox->setVisible(false);

    m_emptyFilterTitle = m_emptyFilterBox->emplaceChild<guik::Label>("", &app);
    m_emptyFilterTitle->setFontSize(16.0f);
    m_emptyFilterTitle->setFontWeight(600);
    m_emptyFilterTitle->setAlign(guik::TextAlignH::Center);
    m_emptyFilterTitle->style().width = 360.0f;

    m_emptyFilterHint = m_emptyFilterBox->emplaceChild<guik::Label>("", &app);
    m_emptyFilterHint->setFontSize(13.0f);
    m_emptyFilterHint->setMuted(true);
    m_emptyFilterHint->setWordWrap(true);
    m_emptyFilterHint->setAlign(guik::TextAlignH::Center);
    m_emptyFilterHint->style().width = 380.0f;

    m_clearFilterBtn = m_emptyFilterBox->emplaceChild<guik::Button>("", guik::ButtonVariant::Primary, &app);
    m_clearFilterBtn->style().width = 148.0f;
    m_clearFilterBtn->onClick.connect([this]() { m_ctrl.clearFilters(); });

    m_grid->onMultiSelectionChanged.connect([this](const std::vector<uint64_t>& ids) {
        m_ctrl.setSelectedFileIds(ids, m_grid ? m_grid->selectedId() : 0);
    });

    m_grid->onItemsReordered.connect([this](const std::vector<uint64_t>& ids, size_t targetIdx) {
        m_ctrl.reorderFiles(ids, targetIdx);
    });

    m_grid->onVisibleRangeChanged.connect([this](size_t first, size_t last) {
        m_lastFirst = first;
        m_lastLast = last;
        requestVisibleThumbnails(first, last);
    });

    m_thumbCache.onThumbnailReady.connect([this](uint64_t id, guik::TextureHandle tex, guik::Vec2I pxSize) {
        m_grid->setItemTexture(id, tex, pxSize);
    });

    refreshTexts();
}

void FileGridView::syncSelection() {
    if (m_grid) {
        m_grid->setSelectedIds(m_ctrl.selectedFileIds(), m_ctrl.selectedFileId(), false);
    }
}

void FileGridView::refreshTexts() {
    m_emptyFilterTitle->setText(tr("FileGrid", "No matching files"));
    m_emptyFilterHint->setText(tr("FileGrid",
                                  "No files match the current filter criteria.\n"
                                  "Nothing will be written during export."));
    m_clearFilterBtn->setLabel(tr("FileGrid", "Clear filters"));
    rebuildItems();
}

void FileGridView::rebuildItems() {
    auto* model = m_ctrl.fileModel();
    if (!model) return;

    m_loadingBar->setVisible(model->isLoading());

    const size_t visCount = model->visibleRowCount();
    const bool filteredEmpty = (model->rowCount() > 0 && visCount == 0);
    m_emptyFilterBox->setVisible(filteredEmpty);
    m_grid->setVisible(!filteredEmpty);

    const auto& tok = m_app.tokens();
    std::vector<guik::ThumbnailItem> items;
    items.reserve(visCount);
    m_visibleIdPaths.clear();
    m_visibleIdPaths.reserve(visCount);

    for (size_t i = 0; i < visCount; ++i) {
        const auto td = model->tileAtVisibleRow(i);
        guik::ThumbnailItem item;
        item.id = td.id;
        item.filename = td.fileName;
        item.badge_text = td.badge;
        item.secondary_text = td.secondaryText;
        item.tertiary_text = td.place;
        item.left_badge_text = td.hasSidecar ? "XMP" : "";
        item.placeholder_ext = td.extUpper;
        item.tooltip_text = td.tooltip;
        item.is_video = (td.kind == MediaFile::Kind::Video);
        item.show_play_indicator = item.is_video;
        item.show_geo_dot = td.hasPosition || td.pendingGeo;

        if (!td.errorText.empty()) {
            item.secondary_color = tok.color.status.danger;
        } else if (td.secondaryChanged) {
            item.secondary_color = tok.color.accent.primary;
        }

        switch (td.badgeKind) {
            case FileGridModel::ErrorBadge:
            case FileGridModel::BlockedBadge:
                item.badge_bg = tok.color.status.danger;
                item.badge_fg = tok.color.status.on_danger;
                break;
            case FileGridModel::VideoBadge:
                item.badge_bg = tok.color.accent.primary;
                item.badge_fg = tok.color.accent.on_primary;
                break;
            case FileGridModel::ReadOnlyBadge:
                item.badge_bg = tok.color.bg.surface_elevated;
                item.badge_fg = tok.color.text.muted;
                break;
            default:
                break;
        }

        // Reuse already-uploaded GPU texture immediately without flicker
        const auto cached = m_thumbCache.lookupOrRequest(td.id, i < ui::kInitialThumbPrefetch ? td.path : std::string{});
        item.texture = cached.texture;
        item.texture_size = cached.pixelSize;

        m_visibleIdPaths.emplace_back(td.id, td.path);
        items.push_back(std::move(item));
    }

    m_grid->setItems(std::move(items));
    m_grid->setSelectedIds(m_ctrl.selectedFileIds(), m_ctrl.selectedFileId(), false);
    if (visCount > 0) {
        requestVisibleThumbnails(m_lastFirst, std::min(visCount, std::max<size_t>(m_lastLast, ui::kInitialThumbPrefetch)));
    }
}

void FileGridView::requestVisibleThumbnails(size_t first, size_t last) {
    if (m_visibleIdPaths.empty()) return;
    const size_t lo = (first >= 4) ? (first - 4) : 0;
    const size_t hi = std::min(m_visibleIdPaths.size(), last + 8);
    for (size_t i = lo; i < hi; ++i) {
        const auto& [id, path] = m_visibleIdPaths[i];
        const auto cached = m_thumbCache.lookupOrRequest(id, path);
        if (cached.texture != 0) {
            m_grid->setItemTexture(id, cached.texture, cached.pixelSize);
        }
    }
}

}  // namespace ege
