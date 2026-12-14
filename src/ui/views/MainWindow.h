#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>

#include <guik/guik.hpp>

#include "ui/AsyncThumbnailCache.h"

class AppController;

namespace ege {

class EmptyDropView;
class FilterBarView;
class FileGridView;
class OptionsColumnView;
class MapWorkspaceView;
class WatermarkWorkspaceView;
class ExportWorkspaceView;
class DialogsView;

/// Top-level native Gauderio UI Kit application window for EXIF GUI Editor.
/// Organizes the app into 4 unified workspaces (Gallery, Map, Watermark, Export)
/// with a native TitleBar MenuBar (File / Edit / View), shared GPU thumbnail cache,
/// and live D3D11 / offscreen headless rendering.
class MainWindow {
public:
    MainWindow(guik::ApplicationContext& app, AppController& controller,
               bool headlessOffscreen = false);
    ~MainWindow();

    MainWindow(const MainWindow&) = delete;
    MainWindow& operator=(const MainWindow&) = delete;

    [[nodiscard]] guik::Window* window() const noexcept { return m_win; }
    [[nodiscard]] guik::AppWindowShell* shell() const noexcept { return m_shell.get(); }
    [[nodiscard]] const std::string& activeWorkspaceId() const noexcept { return m_activeWorkspace; }

    void setActiveWorkspace(std::string_view id);
    void applyTheme(bool animate = true);
    void refreshAllTexts();
    void syncAll();

private:
    void openFolderDialog(bool append);
    void openFilesDialog(bool append);
    std::vector<guik::MenuItem> buildMenuItems(size_t menuIdx);
    void bindShortcuts();
    void updateWorkspaceVisibility();
    void syncVisibleWorkspace();
    void updateHeaderAndStatus();
    void updateTaskbarProgress();

    guik::ApplicationContext& m_app;
    AppController& m_ctrl;

    guik::Window* m_win = nullptr;
    std::unique_ptr<guik::AppWindowShell> m_shell;
    guik::Widget* m_workspaceHost = nullptr;
    guik::Widget* m_galleryRoot = nullptr;
    guik::StatusBar* m_statusBar = nullptr;

    std::unique_ptr<AsyncThumbnailCache> m_thumbCache;
    std::unique_ptr<EmptyDropView> m_emptyView;
    std::unique_ptr<FilterBarView> m_filterBar;
    std::unique_ptr<FileGridView> m_fileGrid;
    std::unique_ptr<OptionsColumnView> m_optionsCol;
    std::unique_ptr<MapWorkspaceView> m_mapWs;
    std::unique_ptr<WatermarkWorkspaceView> m_watermarkWs;
    std::unique_ptr<ExportWorkspaceView> m_exportWs;
    std::unique_ptr<DialogsView> m_dialogs;

    std::string m_activeWorkspace = "gallery";
    uint64_t m_exportWatchId = 0;
    bool m_headlessOffscreen = false;
    bool m_startupUpdateChecked = false;

    bool m_dirtyGridItems = true;
    bool m_dirtyMapStrip = true;
    bool m_dirtyWmStrip = true;
    bool m_dirtyGalleryState = true;
    bool m_dirtyMapState = true;
    bool m_dirtyWmState = true;
    bool m_dirtyExportState = true;
};

}  // namespace ege
