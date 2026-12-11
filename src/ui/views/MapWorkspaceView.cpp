#include "ui/views/MapWorkspaceView.h"

#include "common/I18n.h"
#include "common/Utf8.h"
#include "ui/AppController.h"

#include <cmath>

namespace ege {

MapWorkspaceView::MapWorkspaceView(guik::ApplicationContext& app,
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
    m_root->style().direction = guik::FlexDirection::Row;
    m_root->setVisible(false);

    // --- Left: Toolbar + Full-Canvas Map + Bottom Filmstrip ------------------
    auto* leftCol = m_root->emplaceChild<guik::Widget>(&app);
    leftCol->style().flex_grow = 1.0f;
    leftCol->style().direction = guik::FlexDirection::Column;

    auto* header = leftCol->emplaceChild<guik::Container>(&app);
    header->setVariant(guik::ContainerVariant::Surface);
    header->style().height = 42.0f;
    header->style().direction = guik::FlexDirection::Row;
    header->style().align_items = guik::AlignItems::Center;
    header->style().padding = {4.0f, 12.0f, 4.0f, 14.0f};
    header->style().gap = 8.0f;

    m_titleLbl = header->emplaceChild<guik::Label>("", &app);
    m_titleLbl->setFontWeight(600);
    m_titleLbl->style().width = 92.0f;

    m_pinLbl = header->emplaceChild<guik::Label>("", &app);
    m_pinLbl->setFontSize(12.0f);
    m_pinLbl->setMuted(true);
    m_pinLbl->style().flex_grow = 1.0f;

    m_fitBtn = header->emplaceChild<guik::Button>("", guik::ButtonVariant::Outline, &app);
    m_fitBtn->setLeadingIcon("fit_view");
    m_fitBtn->style().width = 132.0f;
    m_fitBtn->style().height = 28.0f;
    m_fitBtn->onClick.connect([this]() { m_map->fitToMarkers(); });

    m_clearPinBtn = header->emplaceChild<guik::Button>("", guik::ButtonVariant::Outline, &app);
    m_clearPinBtn->setLeadingIcon("pin");
    m_clearPinBtn->style().width = 124.0f;
    m_clearPinBtn->style().height = 28.0f;
    m_clearPinBtn->setVisible(false);
    m_clearPinBtn->onClick.connect([this]() { m_ctrl.clearPin(); });

    m_map = leftCol->emplaceChild<guik::MapView>(&app);
    m_map->style().flex_grow = 1.0f;
    m_provider = std::make_shared<OsmTileProvider>(app, m_ctrl.mapCacheDirectory(), [this]() {
        if (m_win) m_win->requestRepaint();
    });
    m_map->setTileProvider(m_provider);
    m_map->setAttributionText("© OpenStreetMap contributors");
    m_map->onMapClicked.connect([this](double lat, double lon) {
        m_ctrl.setPin(lat, lon);
    });

    m_filmstrip = leftCol->emplaceChild<guik::Filmstrip>(&app);
    m_filmstrip->style().height = 104.0f;
    m_filmstrip->setItemSize(96.0f, 84.0f);
    m_filmstrip->onSelectionChanged.connect([this](uint64_t id) {
        m_ctrl.setSelectedFileId(id);
        if (auto* model = m_ctrl.fileModel()) {
            if (const auto pos = model->effectivePositionForId(id); pos && pos->isValid()) {
                m_map->setCenter(pos->latitude, pos->longitude, std::max(13.0, m_map->zoomLevel()));
            }
        }
    });
    m_filmstrip->onVisibleRangeChanged.connect([this](size_t first, size_t last) {
        requestVisibleFilmstripThumbs(first, last);
    });
    m_thumbCache.onThumbnailReady.connect([this](uint64_t id, guik::TextureHandle tex, guik::Vec2I pxSize) {
        m_filmstrip->setItemTexture(id, tex, pxSize);
    });

    // --- Right: Dedicated Location Inspector ---------------------------------
    auto* rightPanel = m_root->emplaceChild<guik::Container>(&app);
    rightPanel->setVariant(guik::ContainerVariant::Surface);
    rightPanel->style().width = 348.0f;
    rightPanel->style().direction = guik::FlexDirection::Column;

    auto* scroll = rightPanel->emplaceChild<guik::ScrollView>(&app);
    scroll->style().flex_grow = 1.0f;
    scroll->style().direction = guik::FlexDirection::Column;
    scroll->style().padding = guik::Insets::all(14.0f);
    scroll->style().gap = 10.0f;

    m_secTitleLbl = scroll->emplaceChild<guik::Label>("", &app);
    m_secTitleLbl->setFontSize(14.0f);
    m_secTitleLbl->setFontWeight(600);

    m_geoModeSeg = scroll->emplaceChild<guik::SegmentedButton>(&app);
    m_geoModeSeg->style().height = 30.0f;
    m_geoModeSeg->onSelectionChanged.connect([this](size_t idx) {
        if (m_syncing) return;
        static constexpr int kMap[4] = {
            AppController::GeoNone, AppController::GeoNeighbours,
            AppController::GeoTrackLog, AppController::GeoManual
        };
        m_ctrl.setGeoMode(kMap[idx % 4]);
    });

    m_trackPicker = scroll->emplaceChild<guik::PathPicker>("", &app);
    m_trackPicker->onBrowseRequested.connect([this]() {
        guik::FileDialogs::openFiles(
            m_app, m_win,
            {{"GPS Tracks", "gpx;kml;nmea;tcx;log;json"}, {"All files", "*"}},
            false, {},
            [this](std::vector<std::string> files) {
                if (!files.empty()) {
                    m_ctrl.setTrackFile(files.front());
                    m_ctrl.setGeoMode(AppController::GeoTrackLog);
                }
            });
    });

    m_tolPane = scroll->emplaceChild<guik::Widget>(&app);
    m_tolPane->style().direction = guik::FlexDirection::Row;
    m_tolPane->style().gap = 8.0f;

    auto* interpCol = m_tolPane->emplaceChild<guik::Widget>(&app);
    interpCol->style().direction = guik::FlexDirection::Column;
    interpCol->style().flex_grow = 1.0f;
    interpCol->style().gap = 4.0f;
    m_interpLbl = interpCol->emplaceChild<guik::Label>("", &app);
    m_interpLbl->setFontSize(11.0f);
    m_interpLbl->setMuted(true);
    m_interpLbl->style().height = 16.0f;
    m_interpMin = interpCol->emplaceChild<guik::InputStepper>(&app);
    m_interpMin->setRange(5.0, 1440.0, 5.0);
    m_interpMin->setValue(30.0, false);
    m_interpMin->setSuffix(" min");
    m_interpMin->style().width = -1.0f;
    m_interpMin->onValueChanged.connect([this](double v, double) {
        if (!m_syncing) m_ctrl.setGeoMaxInterpolationSecs(static_cast<int>(std::round(v)) * 60);
    });

    auto* extrapCol = m_tolPane->emplaceChild<guik::Widget>(&app);
    extrapCol->style().direction = guik::FlexDirection::Column;
    extrapCol->style().flex_grow = 1.0f;
    extrapCol->style().gap = 4.0f;
    m_extrapLbl = extrapCol->emplaceChild<guik::Label>("", &app);
    m_extrapLbl->setFontSize(11.0f);
    m_extrapLbl->setMuted(true);
    m_extrapLbl->style().height = 16.0f;
    m_extrapMin = extrapCol->emplaceChild<guik::InputStepper>(&app);
    m_extrapMin->setRange(0.0, 1440.0, 5.0);
    m_extrapMin->setValue(30.0, false);
    m_extrapMin->setSuffix(" min");
    m_extrapMin->style().width = -1.0f;
    m_extrapMin->onValueChanged.connect([this](double v, double) {
        if (!m_syncing) m_ctrl.setGeoMaxExtrapolationSecs(static_cast<int>(std::round(v)) * 60);
    });

    m_pinTargetPane = scroll->emplaceChild<guik::Widget>(&app);
    m_pinTargetPane->style().direction = guik::FlexDirection::Column;
    m_pinTargetPane->style().gap = 4.0f;
    m_pinTargetLbl = m_pinTargetPane->emplaceChild<guik::Label>("", &app);
    m_pinTargetLbl->setFontSize(11.5f);
    m_pinTargetLbl->setMuted(true);
    m_pinTargetLbl->style().height = 16.0f;
    m_pinTargetSeg = m_pinTargetPane->emplaceChild<guik::SegmentedButton>(&app);
    m_pinTargetSeg->style().height = 28.0f;
    m_pinTargetSeg->onSelectionChanged.connect([this](size_t idx) {
        if (!m_syncing) m_ctrl.setPinTarget(static_cast<int>(idx));
    });

    m_chkPlaceNames = scroll->emplaceChild<guik::Checkbox>("", &app);
    m_chkPlaceNames->onValueChanged.connect([this](guik::CheckState st) {
        if (!m_syncing) m_ctrl.setShowPlaceNames(st == guik::CheckState::Checked);
    });

    m_hintLbl = scroll->emplaceChild<guik::Label>("", &app);
    m_hintLbl->setFontSize(12.0f);
    m_hintLbl->setMuted(true);
    m_hintLbl->setWordWrap(true);
    m_hintLbl->style().height = 38.0f;

    m_geoStatusLbl = scroll->emplaceChild<guik::Label>("", &app);
    m_geoStatusLbl->setFontSize(12.0f);
    m_geoStatusLbl->setMuted(true);
    m_geoStatusLbl->setWordWrap(true);
    m_geoStatusLbl->style().height = 42.0f;

    auto* footer = rightPanel->emplaceChild<guik::Container>(&app);
    footer->setVariant(guik::ContainerVariant::Elevated);
    footer->style().direction = guik::FlexDirection::Column;
    footer->style().padding = {10.0f, 12.0f, 12.0f, 12.0f};
    footer->style().gap = 8.0f;

    m_summaryLbl = footer->emplaceChild<guik::Label>("", &app);
    m_summaryLbl->setFontSize(12.0f);
    m_summaryLbl->setWordWrap(true);
    m_summaryLbl->setMuted(true);
    m_summaryLbl->style().height = 38.0f;

    m_reviewExportBtn = footer->emplaceChild<guik::Button>("", guik::ButtonVariant::Primary, &app);
    m_reviewExportBtn->onClick.connect([this]() {
        if (m_onRequestOpenExport) m_onRequestOpenExport();
    });

    refreshTexts();
}

void MapWorkspaceView::refreshTexts() {
    m_syncing = true;
    m_titleLbl->setText(tr("MapPanel", "Map"));
    m_fitBtn->setLabel(tr("MapPanel", "Fit to files"));
    m_clearPinBtn->setLabel(tr("MapPanel", "Remove pin"));
    m_secTitleLbl->setText(tr("OptionsColumn", "Location"));
    m_geoModeSeg->setSegments({
        tr("LocationSection", "Off"),
        tr("LocationSection", "Neighbours"),
        tr("LocationSection", "Track"),
        tr("LocationSection", "Pin"),
    });
    m_trackPicker->setPlaceholder(tr("LocationSection", "no track chosen"));
    m_trackPicker->setButtonLabel(tr("LocationSection", "Choose…"));
    m_interpLbl->setText(tr("LocationSection", "Max gap (interp.)"));
    m_extrapLbl->setText(tr("LocationSection", "Max beyond ends"));
    m_pinTargetLbl->setText(tr("LocationSection", "Apply pin to"));
    m_pinTargetSeg->setSegments({
        tr("LocationSection", "Missing GPS"),
        tr("LocationSection", "Selected"),
        tr("LocationSection", "All files"),
    });
    m_chkPlaceNames->setLabel(tr("LocationSection", "Show place names (offline)"));
    m_hintLbl->setText(tr("MapWorkspace", "Click anywhere on the map to place a manual GPS pin."));
    m_reviewExportBtn->setLabel(tr("OptionsColumn", "Review & Export →"));
    m_syncing = false;
    syncFromController();
}

void MapWorkspaceView::rebuildFilmstrip() {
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
        it.show_geo_dot = td.hasPosition || td.pendingGeo;
        if (td.pendingGeo) {
            it.badge_text = "GPS";
            it.badge_bg = tok.color.accent.primary;
            it.badge_fg = tok.color.accent.on_primary;
        }
        const auto cached = m_thumbCache.lookupOrRequest(td.id, i < 16 ? td.path : std::string{});
        it.texture = cached.texture;
        it.texture_size = cached.pixelSize;

        m_stripIdPaths.emplace_back(td.id, td.path);
        items.push_back(std::move(it));
    }
    m_filmstrip->setItems(std::move(items));
    m_filmstrip->setSelectedId(m_ctrl.selectedFileId(), false);
}

void MapWorkspaceView::syncSelection() {
    if (m_filmstrip) {
        m_filmstrip->setSelectedId(m_ctrl.selectedFileId(), false);
        m_filmstrip->scrollToId(m_ctrl.selectedFileId());
    }
}

void MapWorkspaceView::requestVisibleFilmstripThumbs(size_t first, size_t last) {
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

void MapWorkspaceView::syncFromController() {
    m_syncing = true;

    const auto clusters = m_ctrl.mapMarkers();
    std::vector<guik::GeoMarker> markers;
    markers.reserve(clusters.size());
    for (const auto& c : clusters) {
        guik::GeoMarker gm;
        gm.lat = c.latitude;
        gm.lon = c.longitude;
        gm.count = c.files;
        gm.pending = c.pending;
        gm.label = c.place;
        markers.push_back(std::move(gm));
    }
    m_map->setMarkers(std::move(markers));

    if (m_ctrl.hasPin()) {
        const std::string place = m_ctrl.pinPlaceName();
        char coords[64];
        std::snprintf(coords, sizeof(coords), "%.5f, %.5f", m_ctrl.pinLatitude(), m_ctrl.pinLongitude());
        m_map->setDropPin(guik::GeoPin{place.empty() ? coords : place,
                                       m_ctrl.pinLatitude(), m_ctrl.pinLongitude()});
        m_pinLbl->setText(place.empty() ? std::string(coords) : (place + " (" + coords + ")"));
        m_clearPinBtn->setVisible(true);
    } else {
        m_map->setDropPin(std::nullopt);
        m_pinLbl->setText(tr("MapPanel", "Click the map to place a manual GPS pin"));
        m_clearPinBtn->setVisible(false);
    }

    if (!m_hasCenteredOnce) {
        if (const auto center = m_ctrl.mapStartCenter()) {
            m_map->setCenter(center->first, center->second, 11.5);
            m_hasCenteredOnce = true;
        }
    }

    static constexpr size_t kRevGeo[4] = {0, 2, 1, 3};
    m_geoModeSeg->setSelectedIndex(kRevGeo[m_ctrl.geoMode() % 4], false);
    m_trackPicker->setVisible(m_ctrl.geoMode() == AppController::GeoTrackLog);
    m_trackPicker->setPath(m_ctrl.trackFile(), false);
    const bool showTol = (m_ctrl.geoMode() == AppController::GeoTrackLog ||
                          m_ctrl.geoMode() == AppController::GeoNeighbours);
    m_tolPane->setVisible(showTol);
    m_interpMin->setValue(std::round(m_ctrl.geoMaxInterpolationSecs() / 60.0), false);
    m_extrapMin->setValue(std::round(m_ctrl.geoMaxExtrapolationSecs() / 60.0), false);
    m_pinTargetPane->setVisible(m_ctrl.geoMode() == AppController::GeoManual);
    m_pinTargetSeg->setSelectedIndex(static_cast<size_t>(std::clamp(m_ctrl.pinTarget(), 0, 2)), false);
    m_chkPlaceNames->setCheckState(m_ctrl.showPlaceNames() ? guik::CheckState::Checked : guik::CheckState::Unchecked, false);

    const std::string geoSt = m_ctrl.geoStatus();
    m_geoStatusLbl->setText(geoSt);
    m_geoStatusLbl->setVisible(!geoSt.empty());

    m_summaryLbl->setText(m_ctrl.summaryText());
    m_reviewExportBtn->setEnabled(m_ctrl.hasFiles());

    m_syncing = false;
}

}  // namespace ege
