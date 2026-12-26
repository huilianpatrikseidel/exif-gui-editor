#include "ui/views/MainWindow.h"

#include "common/I18n.h"
#include "common/Utf8.h"
#include "core/AppSettings.h"
#include "ui/AppController.h"
#include "ui/views/DialogsView.h"
#include "ui/views/EmptyDropView.h"
#include "ui/views/ExportWorkspaceView.h"
#include "ui/views/FileGridView.h"
#include "ui/views/FilterBarView.h"
#include "ui/views/MapWorkspaceView.h"
#include "ui/views/OptionsColumnView.h"
#include "ui/views/UiConstants.h"
#include "ui/views/WatermarkWorkspaceView.h"

#include <SDL3/SDL_scancode.h>
#include <algorithm>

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
    , m_thumbCache(std::make_unique<guik::AsyncThumbnailCache>(app))
    , m_headlessOffscreen(headlessOffscreen) {
    // Configure app brand accent once; guik::ThemeManager preserves it across Dark <-> Light fades.
    m_app.theme().setAccentColor(guik::Color::fromHex(ui::kBrandAccentHex));

    m_win = m_app.windows().createWindow({
        .title = "EXIF GUI Editor",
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
    m_workspaceHost->style().min_height = 0.0f;
    m_workspaceHost->style().min_width = 0.0f;
    m_workspaceHost->setVisible(false);

    auto openExportWs = [this]() { setActiveWorkspace("export"); };

    // --- Workspace 1: Gallery (FilterBar + ThumbnailGrid + 4-Section Inspector)
    m_galleryRoot = m_workspaceHost->emplaceChild<guik::Widget>(&m_app);
    m_galleryRoot->style().direction = guik::FlexDirection::Row;
    m_galleryRoot->style().flex_grow = 1.0f;
    m_galleryRoot->style().min_height = 0.0f;
    m_galleryRoot->style().min_width = 0.0f;

    auto* galleryLeft = m_galleryRoot->emplaceChild<guik::Widget>(&m_app);
    galleryLeft->style().direction = guik::FlexDirection::Column;
    galleryLeft->style().flex_grow = 1.0f;
    galleryLeft->style().min_height = 0.0f;
    galleryLeft->style().min_width = 0.0f;

    m_filterBar = std::make_unique<FilterBarView>(m_app, galleryLeft, m_win->rootWidget(), m_ctrl);
    m_fileGrid = std::make_unique<FileGridView>(m_app, galleryLeft, m_ctrl, *m_thumbCache);
    m_optionsCol = std::make_unique<OptionsColumnView>(
        m_app, m_galleryRoot, m_ctrl,
        openExportWs,
        [this]() { if (m_dialogs) m_dialogs->openRenamePresets(); },
        [this]() { if (m_dialogs) m_dialogs->openWorkflowPresets(); });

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
    m_statusBar->style().flex_shrink = 0.0f;

    // 4. Modal Dialog Overlays (mounted directly on window root above everything)
    m_dialogs = std::make_unique<DialogsView>(
        m_app, m_win, m_win->rootWidget(), m_ctrl,
        [this]() { if (m_shell) m_shell->checkForUpdates(false); });

    // Connect AppController & FileGridModel signals
    m_ctrl.fileModel()->onModelChanged.connect([this]() {
        m_dirtyGridItems = m_dirtyMapStrip = m_dirtyWmStrip = true;
        m_dirtyGalleryState = m_dirtyMapState = m_dirtyWmState = m_dirtyExportState = true;
        updateWorkspaceVisibility();
        syncVisibleWorkspace();
        updateHeaderAndStatus();
        if (m_win) m_win->requestRepaint();
    });
    m_ctrl.onSelectionChanged.connect([this](uint64_t) {
        m_dirtyGalleryState = m_dirtyMapState = m_dirtyWmState = m_dirtyExportState = true;
        syncVisibleWorkspace();
        updateHeaderAndStatus();
        if (m_win) m_win->requestRepaint();
    });
    m_ctrl.onMultiSelectionChanged.connect([this](const std::vector<uint64_t>&) {
        m_dirtyGalleryState = m_dirtyMapState = m_dirtyWmState = m_dirtyExportState = true;
        syncVisibleWorkspace();
        updateHeaderAndStatus();
        if (m_win) m_win->requestRepaint();
    });
    m_ctrl.onStateChanged.connect([this]() {
        syncAll();
    });
    m_ctrl.onOutputChanged.connect([this]() { syncAll(); });
    m_ctrl.onUndoChanged.connect([this]() {
        updateWorkspaceVisibility();
        if (m_win) m_win->requestRepaint();
    });
    m_ctrl.onUserRenamePresetsChanged.connect([this]() {
        m_dirtyGalleryState = true;
        if (m_activeWorkspace == "gallery" && m_optionsCol) {
            m_optionsCol->syncFromController();
            m_dirtyGalleryState = false;
        }
    });
    m_ctrl.onUserWorkflowPresetsChanged.connect([this]() {
        m_dirtyGalleryState = true;
        if (m_activeWorkspace == "gallery" && m_optionsCol) {
            m_optionsCol->syncFromController();
            m_dirtyGalleryState = false;
        }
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

    if (!m_headlessOffscreen && !m_startupUpdateChecked && AppSettings::instance().autoCheckUpdates()) {
        m_startupUpdateChecked = true;
        if (m_shell) m_shell->checkForUpdates(/*silent=*/true);
    }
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
    sc.bind({"ege.file.open_folder", "Open folder", {SDL_SCANCODE_O, guik::KeyMod::Primary},
             guik::ShortcutScope::Global, [this]() { openFolderDialog(false); return true; }});
    sc.bind({"ege.file.open_files", "Open files",
             {SDL_SCANCODE_O, guik::KeyMod::Primary | guik::KeyMod::Shift},
             guik::ShortcutScope::Global, [this]() { openFilesDialog(false); return true; }});
    sc.bind({"ege.file.add_folder", "Add folder to session",
             {SDL_SCANCODE_O, guik::KeyMod::Primary | guik::KeyMod::Alt},
             guik::ShortcutScope::Global, [this]() { openFolderDialog(true); return true; }});
    sc.bind({"ege.file.export", "Export", {SDL_SCANCODE_E, guik::KeyMod::Primary},
             guik::ShortcutScope::Global, [this]() {
                 if (m_ctrl.canExport() && m_dialogs) m_dialogs->openExportConfirm();
                 return true;
             }});
    sc.bind({"ege.file.settings", "Settings", {SDL_SCANCODE_COMMA, guik::KeyMod::Primary},
             guik::ShortcutScope::Global, [this]() {
                 if (m_dialogs) m_dialogs->openSettings();
                 return true;
             }});
    sc.bind({"ege.edit.undo", "Undo", {SDL_SCANCODE_Z, guik::KeyMod::Primary},
             guik::ShortcutScope::ActiveWindow, [this]() {
                 if (!m_ctrl.canUndo()) return false;
                 return m_ctrl.undo();
             }, true});
    sc.bind({"ege.edit.redo", "Redo",
             {SDL_SCANCODE_Z, guik::KeyMod::Primary | guik::KeyMod::Shift},
             guik::ShortcutScope::ActiveWindow, [this]() {
                 if (!m_ctrl.canRedo()) return false;
                 return m_ctrl.redo();
             }, true});
    sc.bind({"ege.edit.redo_y", "Redo", {SDL_SCANCODE_Y, guik::KeyMod::Primary},
             guik::ShortcutScope::ActiveWindow, [this]() {
                 if (!m_ctrl.canRedo()) return false;
                 return m_ctrl.redo();
             }, true});
    sc.bind({"ege.edit.select_all", "Select all", {SDL_SCANCODE_A, guik::KeyMod::Primary},
             guik::ShortcutScope::ActiveWindow, [this]() {
                 if (!m_ctrl.hasFiles()) return false;
                 m_ctrl.selectAllVisibleFiles();
                 return true;
             }, true});
    sc.bind({"ege.ws.1", "Workspace 1", {SDL_SCANCODE_1, guik::KeyMod::Primary},
             guik::ShortcutScope::Global, [this]() { setActiveWorkspace("gallery"); return true; }});
    sc.bind({"ege.ws.2", "Workspace 2", {SDL_SCANCODE_2, guik::KeyMod::Primary},
             guik::ShortcutScope::Global, [this]() { setActiveWorkspace("map"); return true; }});
    sc.bind({"ege.ws.3", "Workspace 3", {SDL_SCANCODE_3, guik::KeyMod::Primary},
             guik::ShortcutScope::Global, [this]() { setActiveWorkspace("watermark"); return true; }});
    sc.bind({"ege.ws.4", "Workspace 4", {SDL_SCANCODE_4, guik::KeyMod::Primary},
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
        items.push_back({"open_folder", tr("MenuBar", "Open folder…"),
                         guik::Platform::primaryShortcutLabel("O"), "", true, false, false, {},
                         [this]() { openFolderDialog(false); }});
        items.push_back({"open_files", tr("MenuBar", "Open files…"),
                         guik::Platform::primaryShortcutLabel("O", true), "", true, false, false, {},
                         [this]() { openFilesDialog(false); }});
        items.push_back({"add_folder", tr("MenuBar", "Add folder to session…"),
                         guik::Platform::primaryShortcutLabel("O", false, true), "", has, false, false, {},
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
        items.push_back({"export", tr("MenuBar", "Export…"),
                         guik::Platform::primaryShortcutLabel("E"), "", m_ctrl.canExport(), false, false, {},
                         [this]() { if (m_dialogs) m_dialogs->openExportConfirm(); }});
        items.push_back({"settings", tr("MenuBar", "Settings…"),
                         guik::Platform::primaryShortcutLabel(","), "", true, false, false, {},
                         [this]() { if (m_dialogs) m_dialogs->openSettings(); }});
        items.push_back({"check_updates", tr("MenuBar", "Check for updates…"),
                         "", "", true, false, false, {},
                         [this]() { if (m_shell) m_shell->checkForUpdates(false); }});
        items.push_back({"sep3", "", "", "", false, false, true, {}, {}});
        items.push_back({"quit", tr("MenuBar", "Quit"),
                         guik::Platform::quitShortcutLabel(), "", true, false, false, {},
                         [this]() { if (m_win) m_win->requestClose(); }});
    } else if (menuIdx == 1) {
        // Edit
        const bool canUndo = m_ctrl.canUndo();
        const bool canRedo = m_ctrl.canRedo();
        const std::string undoLabel = canUndo
            ? arg1(tr("MenuBar", "Undo %1"), m_ctrl.undoDescription())
            : tr("MenuBar", "Undo");
        const std::string redoLabel = canRedo
            ? arg1(tr("MenuBar", "Redo %1"), m_ctrl.redoDescription())
            : tr("MenuBar", "Redo");

        items.push_back({"undo", undoLabel,
                         guik::Platform::primaryShortcutLabel("Z"), "", canUndo, false, false, {},
                         [this]() { m_ctrl.undo(); }});
        items.push_back({"redo", redoLabel,
                         guik::Platform::primaryShortcutLabel("Z", true), "", canRedo, false, false, {},
                         [this]() { m_ctrl.redo(); }});

        std::vector<guik::MenuItem> historyItems;
        const auto descs = m_ctrl.historyDescriptions();
        const size_t cursor = m_ctrl.historyCursor();
        historyItems.push_back({"hist_0", tr("History", "Initial state"),
                                "", "", !descs.empty(), cursor == 0, false, {},
                                [this]() { m_ctrl.jumpToHistory(0); }});
        for (size_t i = 0; i < descs.size(); ++i) {
            const size_t target = i + 1;
            historyItems.push_back({"hist_" + std::to_string(target),
                                    std::to_string(target) + ". " + descs[i],
                                    "", "", true, cursor == target, false, {},
                                    [this, target]() { m_ctrl.jumpToHistory(target); }});
        }
        items.push_back({"history", tr("MenuBar", "History"),
                         "", "", !descs.empty(), false, false, std::move(historyItems), {}});
        items.push_back({"sep_undo", "", "", "", false, false, true, {}, {}});

        const bool hasFiles = m_ctrl.hasFiles();
        const bool hasSel = m_ctrl.selectedFileCount() > 0;
        const bool filterActive = !m_ctrl.filter().isNoop();
        const bool anyEdits = m_ctrl.hasGalleryEdits() || m_ctrl.hasMapEdits() || m_ctrl.hasWatermarkEdits();
        items.push_back({"select_all", tr("MenuBar", "Select all"),
                         guik::Platform::primaryShortcutLabel("A"), "", hasFiles, false, false, {},
                         [this]() { m_ctrl.selectAllVisibleFiles(); }});
        items.push_back({"clear_selection", tr("MenuBar", "Clear selection"), "", "", hasSel, false, false, {},
                         [this]() { m_ctrl.clearFileSelection(); }});
        items.push_back({"sep_sel", "", "", "", false, false, true, {}, {}});
        items.push_back({"clear_filters", tr("MenuBar", "Clear filters"), "", "", filterActive, false, false, {},
                         [this]() { m_ctrl.clearFilters(); }});
        items.push_back({"reset_edits", tr("MenuBar", "Reset all edits"), "", "", anyEdits, false, false, {},
                         [this]() { m_ctrl.resetAllEdits(); }});
        items.push_back({"sep1", "", "", "", false, false, true, {}, {}});
        items.push_back({"presets", tr("MenuBar", "Manage rename presets…"), "", "", true, false, false, {},
                         [this]() { if (m_dialogs) m_dialogs->openRenamePresets(); }});
        items.push_back({"wf_presets", tr("MenuBar", "Manage workflow presets…"), "", "", true, false, false, {},
                         [this]() { if (m_dialogs) m_dialogs->openWorkflowPresets(); }});
    } else {
        // View
        items.push_back({"ws_gallery", tr("Workspace", "1. Gallery"),
                         guik::Platform::primaryShortcutLabel("1"), "", has,
                         m_activeWorkspace == "gallery", false, {},
                         [this]() { setActiveWorkspace("gallery"); }});
        items.push_back({"ws_map", tr("Workspace", "2. Map"),
                         guik::Platform::primaryShortcutLabel("2"), "", has,
                         m_activeWorkspace == "map", false, {},
                         [this]() { setActiveWorkspace("map"); }});
        items.push_back({"ws_watermark", tr("Workspace", "3. Watermark"),
                         guik::Platform::primaryShortcutLabel("3"), "", has,
                         m_activeWorkspace == "watermark", false, {},
                         [this]() { setActiveWorkspace("watermark"); }});
        items.push_back({"ws_export", tr("Workspace", "4. Export"),
                         guik::Platform::primaryShortcutLabel("4"), "", has,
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
    updateWorkspaceVisibility();
    syncVisibleWorkspace();
    updateHeaderAndStatus();
    if (m_win) m_win->requestRepaint();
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
    else if (th == "system") useDark = guik::Platform::systemPrefersDark();

    // Framework-level OKLab fade (250ms): preserves #2B64EB brand accent and updates native OS frame automatically!
    m_app.theme().setPreset(
        useDark ? guik::ThemePreset::DarkStudio : guik::ThemePreset::LightDaylight,
        animate);

    m_dirtyGridItems = m_dirtyMapStrip = m_dirtyWmStrip = true;
    m_dirtyGalleryState = m_dirtyMapState = m_dirtyWmState = m_dirtyExportState = true;
    syncVisibleWorkspace();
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
        std::string etVer = m_ctrl.exifToolStatus();
        if (etVer.rfind("ExifTool ", 0) == 0) {
            etVer = etVer.substr(9);
        } else if (etVer.empty()) {
            etVer = "13.x";
        }
        m_shell->setAboutInfo({
            .app_name = "exif gui editor",
            .subtitle = tr("AboutDialog", "Batch photos and videos Exif editor"),
            .version_text = "v" + m_ctrl.appVersion(),
            .engine_tag = {},
            .copyright_text = "© 2026 Huilian Patrik Seidel",
            .license_text = "GNU LGPL v3",
            .version_label = tr("AboutDialog", "Version"),
            .copyright_label = tr("AboutDialog", "Copyright"),
            .license_label = tr("AboutDialog", "License"),
            .extra_info_rows = {{"ExifTool", etVer}},
            .app_summary = {},
            .app_license_body =
                "EXIF GUI Editor — GNU Lesser General Public License (LGPL) Version 3\n"
                "Copyright (C) 2026 Huilian Patrik Seidel.\n\n"
                "This program is free software: you can redistribute it and/or modify it under the terms of the GNU Lesser General Public License as published by the Free Software Foundation, version 3 of the License, or (at your option) any later version.\n\n"
                "This program is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Lesser General Public License (LICENSE.txt) bundled with this distribution.",
            .third_party = {
                {
                    "ExifTool",
                    etVer,
                    "Artistic License / GNU GPL v1+",
                    "Copyright (c) 2003-2026 Phil Harvey",
                    tr("AboutDialog", "Metadata read/write engine across JPEG, HEIC, RAW, MP4 and MOV"),
                },
                {
                    "Strawberry Perl Portable",
                    "5.x",
                    "Artistic License / GPL",
                    "Copyright (c) Larry Wall & Strawberry Perl Contributors",
                    tr("AboutDialog", "Embedded Perl runtime for bundled ExifTool on Windows"),
                },
                {
                    "stb_image & stb_image_write",
                    "Public Domain",
                    "MIT / Public Domain (Unlicense)",
                    "Sean Barrett",
                    tr("AboutDialog", "Zero-dependency raster decode/encode & watermark image export"),
                },
                {
                    "OpenStreetMap",
                    "Live Tiles",
                    "Open Database License (ODbL 1.0)",
                    "(c) OpenStreetMap contributors",
                    tr("AboutDialog", "Interactive street/terrain map tiles with local disk cache"),
                },
                {
                    "GeoNames",
                    "Offline Index",
                    "CC BY 4.0",
                    "GeoNames / ExifTool Geolocation database",
                    tr("AboutDialog", "Offline reverse-geocoding for city, region and country labels"),
                },
            },
            .close_label = tr("AboutDialog", "Close"),
            .tab_about_label = tr("AboutDialog", "About"),
            .tab_third_party_label = tr("AboutDialog", "Third-Party"),
            .tab_licenses_label = tr("AboutDialog", "Licenses"),
        });

        guik::UpdateConfig updCfg;
        updCfg.app_slug = "ExifGuiEditor";
        updCfg.app_name = "EXIF GUI Editor";
        updCfg.current_version = m_ctrl.appVersion();
#ifdef EGE_UPDATE_MANIFEST_URL
        updCfg.manifest_url = EGE_UPDATE_MANIFEST_URL;
#endif
#ifdef EGE_APP_ID
        updCfg.flatpak_app_id = EGE_APP_ID;
#endif
        updCfg.user_agent = "ExifGuiEditor/" + m_ctrl.appVersion();
        updCfg.get_skipped_version = []() { return AppSettings::instance().skippedUpdateVersion(); };
        updCfg.set_skipped_version = [](const std::string& v) { AppSettings::instance().setSkippedUpdateVersion(v); };
        updCfg.on_request_app_quit = [this]() { if (m_win) m_win->requestClose(); };

        guik::UpdateDialogLabels updLbl;
        updLbl.title = tr("UpdateDialog", "Software Update");
        updLbl.checking_title = tr("UpdateDialog", "Checking for Updates…");
        updLbl.up_to_date_title = tr("UpdateDialog", "You’re Up to Date");
        updLbl.up_to_date_body = tr("UpdateDialog", "You are already running the latest version.");
        updLbl.available_subtitle = tr("UpdateDialog", "A new version is available.");
        updLbl.error_title = tr("UpdateDialog", "Update Check Failed");
        updLbl.current_version_label = tr("UpdateDialog", "Current version");
        updLbl.new_version_label = tr("UpdateDialog", "New version");
        updLbl.whats_new_label = tr("UpdateDialog", "What’s new");
        updLbl.btn_release_notes = tr("UpdateDialog", "Release Notes");
        updLbl.downloading_label = tr("UpdateDialog", "Downloading update…");
        updLbl.verifying_label = tr("UpdateDialog", "Verifying SHA-256 signature…");
        updLbl.installing_label = tr("UpdateDialog", "Launching installer…");
        updLbl.flatpak_hint = tr("UpdateDialog", "Installed via Flatpak. Update via your software center or run:");
        updLbl.btn_download_install = tr("UpdateDialog", "Download & Install");
        updLbl.btn_open_flathub = tr("UpdateDialog", "Open Flathub");
        updLbl.btn_copy_cmd = tr("UpdateDialog", "Copy Command");
        updLbl.btn_copied = tr("UpdateDialog", "Copied");
        updLbl.btn_skip = tr("UpdateDialog", "Skip Version");
        updLbl.btn_later = tr("UpdateDialog", "Later");
        updLbl.btn_cancel = tr("SettingsDialog", "Cancel");
        updLbl.btn_close = tr("AboutDialog", "Close");
        m_shell->setUpdateConfig(std::move(updCfg), std::move(updLbl));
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

void MainWindow::syncVisibleWorkspace() {
    if (m_activeWorkspace == "gallery") {
        if (m_dirtyGridItems) {
            if (m_fileGrid) m_fileGrid->rebuildItems();
            m_dirtyGridItems = false;
        }
        if (m_dirtyGalleryState) {
            if (m_filterBar) m_filterBar->syncFromController();
            if (m_fileGrid) m_fileGrid->syncSelection();
            if (m_optionsCol) m_optionsCol->syncFromController();
            m_dirtyGalleryState = false;
        }
    } else if (m_activeWorkspace == "map") {
        if (m_dirtyMapStrip) {
            if (m_mapWs) m_mapWs->rebuildFilmstrip();
            m_dirtyMapStrip = false;
        }
        if (m_dirtyMapState) {
            if (m_mapWs) {
                m_mapWs->syncSelection();
                m_mapWs->syncFromController();
            }
            m_dirtyMapState = false;
        }
    } else if (m_activeWorkspace == "watermark") {
        if (m_dirtyWmStrip) {
            if (m_watermarkWs) m_watermarkWs->rebuildFilmstrip();
            m_dirtyWmStrip = false;
        }
        if (m_dirtyWmState) {
            if (m_watermarkWs) {
                m_watermarkWs->syncSelection();
                m_watermarkWs->syncFromController();
            }
            m_dirtyWmState = false;
        }
    } else if (m_activeWorkspace == "export") {
        if (m_dirtyExportState) {
            if (m_exportWs) {
                m_exportWs->syncSelection();
                m_exportWs->syncFromController();
            }
            m_dirtyExportState = false;
        }
    }
}

void MainWindow::updateHeaderAndStatus() {
    if (m_statusBar) {
        const std::string st = m_ctrl.statusText();
        m_statusBar->setLeftText(st.empty() ? tr("AppController", "No files loaded.") : st);
        m_statusBar->setRightText(m_ctrl.exifToolStatus());
    }
}

void MainWindow::syncAll() {
    updateWorkspaceVisibility();
    m_dirtyGalleryState = m_dirtyMapState = m_dirtyWmState = m_dirtyExportState = true;
    syncVisibleWorkspace();
    updateHeaderAndStatus();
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
