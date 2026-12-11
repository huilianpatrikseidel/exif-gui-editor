#include "ui/views/MainWindow.h"

#include "common/I18n.h"
#include "core/AppSettings.h"
#include "ui/AppController.h"
#include "ui/views/DialogsView.h"
#include "ui/views/EmptyDropView.h"
#include "ui/views/ExportWorkspaceView.h"
#include "ui/views/FileGridView.h"
#include "ui/views/FilterBarView.h"
#include "ui/views/MapWorkspaceView.h"
#include "ui/views/OptionsColumnView.h"
#include "ui/views/WatermarkWorkspaceView.h"

#include <SDL3/SDL_scancode.h>

namespace ege {

namespace {

const std::vector<guik::FileDialogFilter>& mediaFileFilters() {
    static const std::vector<guik::FileDialogFilter> kFilters = {
        {"Photos & Videos", "jpg;jpeg;heic;tif;tiff;png;dng;cr2;cr3;nef;arw;orf;rw2;raf;mp4;mov;m4v;3gp"},
        {"All files", "*"},
    };
    return kFilters;
}

}  // namespace

MainWindow::MainWindow(guik::ApplicationContext& app, AppController& controller,
                       bool headlessOffscreen)
    : m_app(app)
    , m_ctrl(controller)
    , m_thumbCache(std::make_unique<AsyncThumbnailCache>(app)) {
    // Configure app brand accent once; guik::ThemeManager preserves it across Dark <-> Light fades.
    m_app.theme().setAccentColor(guik::Color::fromHex("#2B64EB"));

    m_win = m_app.windows().createWindow({
        .title = "exif gui editor",
        .size = {1280, 800},
        .min_size = {960, 620},
        .chrome_mode = guik::WindowChromeMode::CustomStandard,
        .headless_offscreen = headlessOffscreen,
    });

    // Built-in framework desktop shell: handles OS chrome, auto dark-frame sync on theme fade,
    // clickable brand -> Splash-aesthetic AboutDialog, hover-switching TitleBar menus & taskbar progress.
    m_shell = std::make_unique<guik::AppWindowShell>(m_app, m_win, headlessOffscreen);

    auto* tb = m_win->titleBar();
    tb->setTitle("exif gui editor");
    if (auto* sw = tb->workspaceSwitcher()) {
        sw->onSelectionChanged.connect([this](std::string_view newId, std::string_view) {
            setActiveWorkspace(newId);
        });
    }

    // Window-level file drop handled directly by guik::Window::onFilesDropped (zero DropCatcher boilerplate).
    m_win->onFilesDropped.connect([this](const std::vector<std::string>& paths) {
        if (m_ctrl.hasFiles()) m_ctrl.appendPaths(paths);
        else m_ctrl.openPaths(paths);
    });

    auto* host = m_win->contentHost();
    host->style().direction = guik::FlexDirection::Column;
    host->style().flex_grow = 1.0f;

    // 1. Empty Drop View (shown when no files loaded)
    m_emptyView = std::make_unique<EmptyDropView>(m_app, m_win, host, m_ctrl);

    // 2. Unified Workspace Host (shown when files are loaded)
    m_workspaceHost = host->emplaceChild<guik::Widget>(&m_app);
    m_workspaceHost->style().direction = guik::FlexDirection::Column;
    m_workspaceHost->style().flex_grow = 1.0f;
    m_workspaceHost->setVisible(false);

    auto openExportWs = [this]() { setActiveWorkspace("export"); };

    // --- Workspace 1: Gallery (FilterBar + ThumbnailGrid + 4-Section Inspector)
    m_galleryRoot = m_workspaceHost->emplaceChild<guik::Widget>(&m_app);
    m_galleryRoot->style().direction = guik::FlexDirection::Row;
    m_galleryRoot->style().flex_grow = 1.0f;

    auto* galleryLeft = m_galleryRoot->emplaceChild<guik::Widget>(&m_app);
    galleryLeft->style().direction = guik::FlexDirection::Column;
    galleryLeft->style().flex_grow = 1.0f;

    m_filterBar = std::make_unique<FilterBarView>(m_app, galleryLeft, m_win->rootWidget(), m_ctrl);
    m_fileGrid = std::make_unique<FileGridView>(m_app, galleryLeft, m_ctrl, *m_thumbCache);
    m_optionsCol = std::make_unique<OptionsColumnView>(
        m_app, m_galleryRoot, m_ctrl,
        openExportWs,
        [this]() { if (m_dialogs) m_dialogs->openRenamePresets(); });

    // --- Workspace 2: Map (Full-Canvas OSM Map + Filmstrip + Location Inspector)
    m_mapWs = std::make_unique<MapWorkspaceView>(
        m_app, m_win, m_workspaceHost, m_ctrl, *m_thumbCache, openExportWs);

    // --- Workspace 3: Watermark (Live WYSIWYG Preview + Filmstrip + Watermark Inspector)
    m_watermarkWs = std::make_unique<WatermarkWorkspaceView>(
        m_app, m_win, m_workspaceHost, m_ctrl, *m_thumbCache, openExportWs);

    // --- Workspace 4: Export (Before -> After DataTable + Output Inspector + Export CTA)
    m_exportWs = std::make_unique<ExportWorkspaceView>(
        m_app, m_win, m_workspaceHost, m_ctrl,
        [this]() { if (m_dialogs) m_dialogs->openExportConfirm(); });

    // 3. Bottom StatusBar
    m_statusBar = host->emplaceChild<guik::StatusBar>(&m_app);

    // 4. Modal Dialog Overlays (mounted directly on window root above everything)
    m_dialogs = std::make_unique<DialogsView>(m_app, m_win, m_win->rootWidget(), m_ctrl);

    // Connect AppController & FileGridModel signals
    m_ctrl.fileModel()->onModelChanged.connect([this]() {
        if (m_fileGrid) m_fileGrid->rebuildItems();
        if (m_optionsCol) m_optionsCol->syncFromController();
        if (m_mapWs) m_mapWs->rebuildFilmstrip();
        if (m_watermarkWs) m_watermarkWs->rebuildFilmstrip();
        if (m_exportWs) m_exportWs->syncFromController();
        if (m_win) m_win->requestRepaint();
    });
    m_ctrl.onSelectionChanged.connect([this](uint64_t) {
        if (m_fileGrid) m_fileGrid->syncSelection();
        if (m_optionsCol) m_optionsCol->syncFromController();
        if (m_mapWs) m_mapWs->syncSelection();
        if (m_watermarkWs) m_watermarkWs->syncSelection();
        if (m_win) m_win->requestRepaint();
    });
    m_ctrl.onStateChanged.connect([this]() {
        if (m_ctrl.mapVisible() && m_activeWorkspace != "map" && m_ctrl.hasFiles()) {
            setActiveWorkspace("map");
            return;
        }
        syncAll();
    });
    m_ctrl.onOutputChanged.connect([this]() { syncAll(); });
    m_ctrl.onUserRenamePresetsChanged.connect([this]() {
        if (m_optionsCol) m_optionsCol->syncFromController();
    });
    m_ctrl.onExportChanged.connect([this]() {
        m_app.setRealtimeWatchArmed(m_exportWatchId, m_ctrl.exporting());
        if (m_dialogs) m_dialogs->syncExportProgress();
        updateTaskbarProgress();
        if (m_win) m_win->requestRepaint();
    });
    m_ctrl.onExportFinished.connect([this](const std::string& summary, bool hadFailures) {
        m_app.setRealtimeWatchArmed(m_exportWatchId, false);
        updateTaskbarProgress();
        if (m_dialogs) {
            m_dialogs->syncExportProgress();
            m_dialogs->showAlert(
                hadFailures ? tr("Main", "Export finished with errors")
                            : tr("Main", "Export complete"),
                summary);
        }
    });
    m_ctrl.onProblem.connect([this](const std::string& title, const std::string& msg) {
        if (m_dialogs) m_dialogs->showAlert(title, msg);
    });
    m_ctrl.onThemeChanged.connect([this]() { applyTheme(/*animate=*/true); });
    m_ctrl.onLanguageChanged.connect([this]() { refreshAllTexts(); });

    // Hybrid Power Loop watch: disarmed while idle -> TRUE 0% CPU Sleeping;
    // armed during active exports to poll large _exiftool_tmp progress smoothly.
    m_exportWatchId = m_app.registerRealtimeWatch([this]() -> bool {
        if (!m_ctrl.exporting()) return false;
        m_ctrl.pollCurrentFile();
        return true;
    });
    m_app.setRealtimeWatchArmed(m_exportWatchId, false);

    bindShortcuts();
    applyTheme(/*animate=*/false);
    refreshAllTexts();
    syncAll();
}

MainWindow::~MainWindow() {
    if (m_exportWatchId != 0) {
        m_app.unregisterRealtimeWatch(m_exportWatchId);
        m_exportWatchId = 0;
    }
    m_watermarkWs.reset();
    m_thumbCache.reset();
    m_shell.reset();
}

void MainWindow::bindShortcuts() {
    auto& sc = m_app.shortcuts();
    sc.bind({"ege.file.open_folder", "Open folder", {SDL_SCANCODE_O, guik::KeyMod::Ctrl},
             guik::ShortcutScope::Global, [this]() { openFolderDialog(false); return true; }});
    sc.bind({"ege.file.open_files", "Open files",
             {SDL_SCANCODE_O, guik::KeyMod::Ctrl | guik::KeyMod::Shift},
             guik::ShortcutScope::Global, [this]() { openFilesDialog(false); return true; }});
    sc.bind({"ege.file.add_folder", "Add folder to session",
             {SDL_SCANCODE_O, guik::KeyMod::Ctrl | guik::KeyMod::Alt},
             guik::ShortcutScope::Global, [this]() { openFolderDialog(true); return true; }});
    sc.bind({"ege.file.export", "Export", {SDL_SCANCODE_E, guik::KeyMod::Ctrl},
             guik::ShortcutScope::Global, [this]() {
                 if (m_ctrl.canExport() && m_dialogs) m_dialogs->openExportConfirm();
                 return true;
             }});
    sc.bind({"ege.file.settings", "Settings", {SDL_SCANCODE_COMMA, guik::KeyMod::Ctrl},
             guik::ShortcutScope::Global, [this]() {
                 if (m_dialogs) m_dialogs->openSettings();
                 return true;
             }});
    sc.bind({"ege.ws.1", "Workspace 1", {SDL_SCANCODE_1, guik::KeyMod::Ctrl},
             guik::ShortcutScope::Global, [this]() { setActiveWorkspace("gallery"); return true; }});
    sc.bind({"ege.ws.2", "Workspace 2", {SDL_SCANCODE_2, guik::KeyMod::Ctrl},
             guik::ShortcutScope::Global, [this]() { setActiveWorkspace("map"); return true; }});
    sc.bind({"ege.ws.3", "Workspace 3", {SDL_SCANCODE_3, guik::KeyMod::Ctrl},
             guik::ShortcutScope::Global, [this]() { setActiveWorkspace("watermark"); return true; }});
    sc.bind({"ege.ws.4", "Workspace 4", {SDL_SCANCODE_4, guik::KeyMod::Ctrl},
             guik::ShortcutScope::Global, [this]() { setActiveWorkspace("export"); return true; }});
}

void MainWindow::openFolderDialog(bool append) {
    guik::FileDialogs::openFolder(
        m_app, m_win, AppSettings::instance().lastSourceFolder(),
        [this, append](std::string selected) {
            if (!selected.empty()) {
                AppSettings::instance().setLastSourceFolder(selected);
                if (append && m_ctrl.hasFiles()) m_ctrl.appendPaths({selected});
                else m_ctrl.openPaths({selected});
            }
        });
}

void MainWindow::openFilesDialog(bool append) {
    guik::FileDialogs::openFiles(
        m_app, m_win, mediaFileFilters(), true, AppSettings::instance().lastSourceFolder(),
        [this, append](std::vector<std::string> files) {
            if (!files.empty()) {
                if (append && m_ctrl.hasFiles()) m_ctrl.appendPaths(files);
                else m_ctrl.openPaths(files);
            }
        });
}

std::vector<guik::MenuItem> MainWindow::buildMenuItems(size_t menuIdx) {
    std::vector<guik::MenuItem> items;
    const bool has = m_ctrl.hasFiles();

    if (menuIdx == 0) {
        // File
        items.push_back({"open_folder", tr("MenuBar", "Open folder…"), "Ctrl+O", "", true, false, false, {},
                         [this]() { openFolderDialog(false); }});
        items.push_back({"open_files", tr("MenuBar", "Open files…"), "Ctrl+Shift+O", "", true, false, false, {},
                         [this]() { openFilesDialog(false); }});
        items.push_back({"add_folder", tr("MenuBar", "Add folder to session…"), "Ctrl+Alt+O", "", has, false, false, {},
                         [this]() { openFolderDialog(true); }});
        items.push_back({"add_files", tr("MenuBar", "Add files to session…"), "", "", has, false, false, {},
                         [this]() { openFilesDialog(true); }});
        items.push_back({"sep1", "", "", "", false, false, true, {}, {}});
        items.push_back({"clear_list", tr("MenuBar", "Clear list"), "", "", has, false, false, {},
                         [this]() {
                             m_ctrl.clearSession();
                             if (m_thumbCache) m_thumbCache->clear();
                         }});
        items.push_back({"sep2", "", "", "", false, false, true, {}, {}});
        items.push_back({"export", tr("MenuBar", "Export…"), "Ctrl+E", "", m_ctrl.canExport(), false, false, {},
                         [this]() { if (m_dialogs) m_dialogs->openExportConfirm(); }});
        items.push_back({"settings", tr("MenuBar", "Settings…"), "Ctrl+,", "", true, false, false, {},
                         [this]() { if (m_dialogs) m_dialogs->openSettings(); }});
        items.push_back({"sep3", "", "", "", false, false, true, {}, {}});
        items.push_back({"quit", tr("MenuBar", "Quit"), "Alt+F4", "", true, false, false, {},
                         [this]() { if (m_win) m_win->requestClose(); }});
    } else if (menuIdx == 1) {
        // Edit
        const bool filterActive = !m_ctrl.filter().isNoop();
        const bool anyEdits = m_ctrl.hasGalleryEdits() || m_ctrl.hasMapEdits() || m_ctrl.hasWatermarkEdits();
        items.push_back({"clear_filters", tr("MenuBar", "Clear filters"), "", "", filterActive, false, false, {},
                         [this]() { m_ctrl.clearFilters(); }});
        items.push_back({"reset_edits", tr("MenuBar", "Reset all edits"), "", "", anyEdits, false, false, {},
                         [this]() { m_ctrl.resetAllEdits(); }});
        items.push_back({"sep1", "", "", "", false, false, true, {}, {}});
        items.push_back({"presets", tr("MenuBar", "Manage rename presets…"), "", "", true, false, false, {},
                         [this]() { if (m_dialogs) m_dialogs->openRenamePresets(); }});
    } else {
        // View
        items.push_back({"ws_gallery", tr("Workspace", "1. Gallery"), "Ctrl+1", "", has,
                         m_activeWorkspace == "gallery", false, {},
                         [this]() { setActiveWorkspace("gallery"); }});
        items.push_back({"ws_map", tr("Workspace", "2. Map"), "Ctrl+2", "", has,
                         m_activeWorkspace == "map", false, {},
                         [this]() { setActiveWorkspace("map"); }});
        items.push_back({"ws_watermark", tr("Workspace", "3. Watermark"), "Ctrl+3", "", has,
                         m_activeWorkspace == "watermark", false, {},
                         [this]() { setActiveWorkspace("watermark"); }});
        items.push_back({"ws_export", tr("Workspace", "4. Export"), "Ctrl+4", "", has,
                         m_activeWorkspace == "export", false, {},
                         [this]() { setActiveWorkspace("export"); }});
        items.push_back({"sep1", "", "", "", false, false, true, {}, {}});
        const bool isDark = m_app.tokens().is_dark;
        items.push_back({"toggle_theme",
                         isDark ? tr("MenuBar", "Switch to Light theme")
                                : tr("MenuBar", "Switch to Dark theme"),
                         "", "", true, false, false, {},
                         [this, isDark]() { m_ctrl.setTheme(isDark ? "light" : "dark"); }});
    }
    return items;
}

void MainWindow::setActiveWorkspace(std::string_view id) {
    if (id != "gallery" && id != "map" && id != "watermark" && id != "export") return;
    if (m_activeWorkspace == id) {
        updateWorkspaceVisibility();
        return;
    }
    m_activeWorkspace = std::string(id);
    if (auto* sw = m_win->titleBar()->workspaceSwitcher()) {
        sw->setActiveId(m_activeWorkspace, false);
    }
    // Keep legacy controller flag aligned without recursion
    if (m_ctrl.mapVisible() != (m_activeWorkspace == "map")) {
        m_ctrl.setMapVisible(m_activeWorkspace == "map");
    }
    updateWorkspaceVisibility();
    syncAll();
}

void MainWindow::updateWorkspaceVisibility() {
    const bool has = m_ctrl.hasFiles();
    if (!has && m_activeWorkspace != "gallery") {
        m_activeWorkspace = "gallery";
    }
    if (m_emptyView) m_emptyView->root()->setVisible(!has);
    if (m_workspaceHost) m_workspaceHost->setVisible(has);

    if (auto* sw = m_win->titleBar()->workspaceSwitcher()) {
        sw->setVisible(true);
        sw->setActiveId(m_activeWorkspace, false);
        sw->setWorkspaceEnabled("gallery", true);
        sw->setWorkspaceEnabled("map", has);
        sw->setWorkspaceEnabled("watermark", has);
        sw->setWorkspaceEnabled("export", has);
        sw->setWorkspaceDirty("gallery", has && m_ctrl.hasGalleryEdits());
        sw->setWorkspaceDirty("map", has && m_ctrl.hasMapEdits());
        sw->setWorkspaceDirty("watermark", has && m_ctrl.hasWatermarkEdits());
        sw->setWorkspaceDirty("export", has && m_ctrl.hasOutputEdits());
    }

    if (m_galleryRoot) m_galleryRoot->setVisible(has && m_activeWorkspace == "gallery");
    if (m_mapWs) m_mapWs->root()->setVisible(has && m_activeWorkspace == "map");
    if (m_watermarkWs) m_watermarkWs->setActive(has && m_activeWorkspace == "watermark");
    if (m_exportWs) m_exportWs->root()->setVisible(has && m_activeWorkspace == "export");
}

void MainWindow::applyTheme(bool animate) {
    const std::string th = m_ctrl.theme();
    bool useDark = true;
    if (th == "light") useDark = false;
    else if (th == "system") useDark = guik::Win32WindowChrome::systemPrefersDark();

    // Framework-level OKLab fade (250ms): preserves #2B64EB brand accent and updates native OS frame automatically!
    m_app.theme().setPreset(
        useDark ? guik::ThemePreset::DarkStudio : guik::ThemePreset::LightDaylight,
        animate);

    if (m_fileGrid) m_fileGrid->rebuildItems();
    if (m_mapWs) m_mapWs->rebuildFilmstrip();
    if (m_watermarkWs) m_watermarkWs->rebuildFilmstrip();
    if (m_win) m_win->requestRepaint();
}

void MainWindow::refreshAllTexts() {
    m_app.i18n().setLocale(I18n::instance().activeLanguage());
    if (m_shell) {
        m_shell->setMenus(
            {tr("MenuBar", "File"), tr("MenuBar", "Edit"), tr("MenuBar", "View")},
            [this](size_t idx) { return buildMenuItems(idx); });
        m_shell->setSettingsAction(tr("SettingsDialog", "Settings"), [this]() {
            if (m_dialogs) m_dialogs->openSettings();
        });
        m_shell->setAboutInfo({
            .app_name = "exif gui editor",
            .subtitle = tr("AboutDialog", "Batch EXIF, GPS, rename & watermark workstation"),
            .version_text = "v" + m_ctrl.appVersion(),
            .engine_tag = "gauderio ui kit • " + m_ctrl.exifToolStatus(),
            .copyright_text = "© 2026 HPS Softwares",
            .license_text = "LGPL v3 • GPU SDF Renderer",
            .close_label = tr("AboutDialog", "Close"),
        });
    }
    if (auto* tb = m_win->titleBar()) {
        if (auto* sw = tb->workspaceSwitcher()) {
            const bool has = m_ctrl.hasFiles();
            sw->setWorkspaces({
                {"gallery",   tr("Workspace", "1. Gallery"),   has && m_ctrl.hasGalleryEdits(),   true},
                {"map",       tr("Workspace", "2. Map"),       has && m_ctrl.hasMapEdits(),       has},
                {"watermark", tr("Workspace", "3. Watermark"), has && m_ctrl.hasWatermarkEdits(), has},
                {"export",    tr("Workspace", "4. Export"),    has && m_ctrl.hasOutputEdits(),    has},
            });
            sw->setActiveId(m_activeWorkspace, false);
        }
    }

    if (m_emptyView) m_emptyView->refreshTexts();
    if (m_filterBar) m_filterBar->refreshTexts();
    if (m_fileGrid) m_fileGrid->refreshTexts();
    if (m_optionsCol) m_optionsCol->refreshTexts();
    if (m_mapWs) m_mapWs->refreshTexts();
    if (m_watermarkWs) m_watermarkWs->refreshTexts();
    if (m_exportWs) m_exportWs->refreshTexts();
    if (m_dialogs) m_dialogs->refreshTexts();
    syncAll();
}

void MainWindow::syncAll() {
    updateWorkspaceVisibility();

    if (m_filterBar) m_filterBar->syncFromController();
    if (m_optionsCol) m_optionsCol->syncFromController();
    if (m_mapWs) m_mapWs->syncFromController();
    if (m_watermarkWs) m_watermarkWs->syncFromController();
    if (m_exportWs) m_exportWs->syncFromController();

    if (m_statusBar) {
        const std::string st = m_ctrl.statusText();
        m_statusBar->setLeftText(st.empty() ? tr("AppController", "No files loaded.") : st);
        m_statusBar->setRightText(m_ctrl.exifToolStatus());
    }
    if (m_win) m_win->requestRepaint();
}

void MainWindow::updateTaskbarProgress() {
    if (!m_shell) return;
    if (m_ctrl.exporting()) {
        m_shell->setTaskbarProgress(guik::TaskbarProgressState::Normal,
                                    static_cast<uint64_t>(std::max(0, m_ctrl.exportDone())),
                                    static_cast<uint64_t>(std::max(1, m_ctrl.exportTotal())));
    } else {
        m_shell->setTaskbarProgress(guik::TaskbarProgressState::None);
    }
}

}  // namespace ege
