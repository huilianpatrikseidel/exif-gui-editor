# Testing and verification

Two primary layers, both runnable headlessly via CTest and Catch2 v3.

## 1. `ctest` — Catch2 v3 unit, ExifTool integration, and headless UI/WCAG tests

```powershell
.\scripts\build.ps1 -Preset windows-clang-release -RunTests
# or directly:
ctest --preset windows-clang-release --output-on-failure
```

`ExifGuiEditorTests.exe` is built directly into the build root beside every DLL (`ExifToolLib`, `GeoLib`, `CoreLib`, `ImagingLib`, `AppLib`, `guik_*`, `SDL3`, `yoga`, `freetype`, `harfbuzz`). It links all layers and exercises:

- `tests/test_exiftool.cpp`: `ExifToolCommand` mandatory UTF-8/LargeFileSupport options, severe vs `[minor]` warnings, persistent `-stay_open` sessions, and accented UTF-8 paths against the vendored `exiftool.exe`.
- `tests/test_geo.cpp`: `GeoPoint`, `GeoPlace`, `TrackLog` GPX XML parsing, `GeoResolver`, `SyntheticGpxWriter` round-trips, `GeoTagRecipe` 3-atom MP4 GPS writes (2 values, never altitude), and `PlaceLookup` with `GeolocMaxDist`.
- `tests/test_core.cpp`: `FilenameDateParser`, `DatePlanner`, `FileFilter`, `RenameMask`, `FileScanner` O(1) sidecar discovery, `PreflightCheck`, `FileUtils` atomic replacement & pristine `.bak` backups, `AppSettings` JSON persistence + legacy `config.ini` migration, `TagRecipe` deletions-before-writes invariant & real ExifTool tag writability, MWG sidecar precedence, and `BatchRunner` RAII cleanup.
- `tests/test_imaging.cpp`: `ImageBuffer` EXIF orientation & scaling, `ThumbnailProvider`, and FreeType/HarfBuzz `WatermarkRenderer`.
- `tests/test_controller.cpp`: `AppController` & `FileGridModel` driven deterministically via `ege::ManualUiDispatcher` (async scan/read, unified `FileFilter::accepts` invariant between grid and `buildBatch`, end-to-end export, repeat-export shift warning, and rename preset CRUD).
- `tests/test_ui_golden.cpp`: Full `ege::MainWindow` rendered headlessly via `guik::OffscreenSdfRenderer` in Dark Studio and Light Daylight themes, plus WCAG 2.1 AA+ contrast verification (`>= 4.5:1`) and live language switching.

## 2. Live GPU smoke test & release bundle verification

```powershell
.\scripts\build.ps1 -Preset windows-clang-release -Install
```

Stages a self-contained Qt-free release bundle in `Deploy/` containing `ExifGuiEditor.exe`, domain DLLs, selective `guik` DLLs (excluding `guik_widgets_music`), SDL3/Yoga/FreeType/HarfBuzz, MinGW runtime DLLs, and `exiftool/`.

*Last verified: 2026-11-21*
