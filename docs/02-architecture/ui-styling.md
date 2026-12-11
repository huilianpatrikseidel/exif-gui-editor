# UI styling

The frontend runs on **Gauderio UI Kit (`guik`)** — a native C++20 GPU-accelerated SDF UI framework (Direct3D 11 HLSL on Windows, with parallel macOS/Linux backend delivery in `gauderio-ui-kit`). Zero Qt, zero QML, zero QWindowKit, zero runtime style plugins.

## Typography & Design Tokens

- **Fonts:** Embedded **Jost** (UI sans) and **Space Mono** (monospace masks/counters) shipped inside `guik_core.dll` via FreeType + HarfBuzz. No external `.ttf` files are deployed by `ExifGuiEditor`.
- **Theme Presets & Transitions:** `guik::ThemePreset::DarkStudio` and `guik::ThemePreset::LightDaylight` with studio blue accent (`#2B64EB`) preserved automatically across framework-managed 250ms OKLab theme fades (`guik::ThemeManager::setPreset(..., true)`), with OKLCH-derived semantic tokens guaranteed WCAG 2.1 AA+ (`>= 4.5:1`), verified automatically in `tests/test_ui_golden.cpp`.
- **Window Chrome & Shell:** `guik::AppWindowShell` wraps `guik::TitleBar` (`CustomStandard` mode), OS chrome attach/detach, automatic dark-frame sync on theme fade, clickable lowercase brand title → built-in splash-aesthetic `guik::AboutDialog`, hover-switching `TitleBar` menus (`File ↔ Edit ↔ View`), Settings gear action, and cached Win32 taskbar progress — zero hardcoded Win32/chrome/animation boilerplate in `ExifGuiEditor`.

## Unified 4-Workspace View Structure (`src/ui/views/`)

| File | Role |
|---|---|
| `MainWindow.{h,cpp}` | Top-level `guik::Window` + `guik::AppWindowShell` (`File / Edit / View` hover-switching menus, clickable brand `AboutDialog`, taskbar progress), `WorkspaceSwitcher` (`1. Gallery`, `2. Map`, `3. Watermark`, `4. Export`), `Window::onFilesDropped`, global keyboard shortcuts, shared `AsyncThumbnailCache`, animated theme fade, and `0%` idle CPU hybrid power watch. |
| `EmptyDropView.{h,cpp}` | Standard `guik::Container` + `guik::Icon` drag-and-drop landing card with `guik::FileDialogs::openFolder` / `openFiles`. |
| `FilterBarView.{h,cpp}` | `SegmentedButton` media filter, Camera `DropdownList`, clearable search `Textbox`, and `CalendarPicker` date-range dialog. |
| `FileGridView.{h,cpp}` | Workspace 1 virtualized 2D `guik::ThumbnailGrid` wired to shared `AsyncThumbnailCache`. |
| `OptionsColumnView.{h,cpp}` | Workspace 1 inspector (`Date & time`, `Rename`, `Metadata`, `Privacy`) + `Review & Export →` footer. |
| `MapWorkspaceView.{h,cpp}` | Workspace 2 full-canvas GPU Web Mercator `guik::MapView` (`OsmTileProvider`), bottom `guik::Filmstrip`, and dedicated GPS inspector. |
| `WatermarkWorkspaceView.{h,cpp}` | Workspace 3 live WYSIWYG `guik::ImageViewport` composited via `WatermarkRenderer`, bottom `guik::Filmstrip`, and dedicated Watermark inspector with quick-insert token chips. |
| `ExportWorkspaceView.{h,cpp}` | Workspace 4 virtualized `guik::DataTable` (Before → After review) and dedicated Output inspector + primary Export action. |
| `DialogsView.{h,cpp}` | Modal `guik::Dialog` overlays: Settings (with scalable `guik::DropdownList` language selector), Rename Preset Manager, Export Confirmation, Dual-Bar Export Progress, and Alerts. |

*Last verified: 2026-11-21*
