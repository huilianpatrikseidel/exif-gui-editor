# EXIF GUI Editor

**Batch photos and videos Exif editor.**

[![License: LGPL v3](https://img.shields.io/badge/License-LGPL_v3-blue.svg)](LICENSE.txt)
[![Standard: C++20](https://img.shields.io/badge/C%2B%2B-20-blue.svg)](CMakeLists.txt)
[![Platforms](https://img.shields.io/badge/Platforms-Windows%20%7C%20Linux%20%7C%20macOS-informational.svg)](#installation)

EXIF GUI Editor is a native, GPU-accelerated desktop application for non-destructive batch metadata editing across photos and videos (`JPEG`, `HEIC`, `RAW`, `MP4`, `MOV`). Built in **C++20** with **Gauderio UI Kit (`guik`)** and powered by **ExifTool**, it lets you inspect, stage, preview, and undo changes across large media libraries before writing a single byte to disk.

---

## Key Features

- **Date & Time Batch Editing** — Shift timestamps by relative offsets, set fixed calendar/time values, parse capture dates directly from filenames, apply sequential per-file spacing, and optionally sync filesystem created/modified dates. Properly handles QuickTime UTC (`-api QuickTimeUTC=1`) vs. local XMP/UserData tags and large videos (`> 4 GB`).
- **Interactive Map & Geotagging** — Offline-capable OpenStreetMap workspace with unified filmstrip selection, manual GPS pin placement, GPX track matching, and linear GPS interpolation from neighbouring files. Writes all three MP4/MOV GPS atoms (`UserData`, `Keys`, `ItemList`) for compatibility with Google Photos, Samsung Gallery, and Windows Photos.
- **Batch Rename** — Token-based renaming with live preview, reusable user presets, and combined workflow presets.
- **Metadata & Privacy** — Edit IPTC/XMP/EXIF tags (`Title`, `Description`, `Artist`, `Copyright`, `Keywords`) or strip sensitive metadata while optionally preserving capture dates.
- **Watermark Preview & Export** — Real-time text watermark positioning and styling rendered with FreeType and HarfBuzz.
- **Undo/Redo & History Drawer** — Multi-step edit history with an interactive drawer to jump across previous states.
- **Native UI & Auto-Updater** — Fractional HiDPI scaling, Dark / Light / System themes, English & Portuguese (`pt-BR`) localization, and built-in SHA-256 verified update checks.

---

## Installation

Pre-built packages are published on the [Releases](https://github.com/huilianpatrikseidel/exif-gui-editor/releases) page:

- **Windows (x64):** Download and run `ExifGuiEditor_Setup.exe` (includes bundled ExifTool).
- **macOS (Universal `arm64` + `x86_64`):** Download `ExifGuiEditor-<version>-macos-universal.dmg` and drag `EXIF GUI Editor.app` to Applications.
- **Linux (Flatpak):** Build or install via the manifest in [`packaging/flatpak/`](packaging/flatpak/io.github.huilianpatrikseidel.ExifGuiEditor.yml).

---

## Building from Source

### Prerequisites

- **C++20 compiler** (LLVM-MinGW Clang, MSVC, AppleClang, or Linux Clang/GCC)
- **CMake 3.24+** and **Ninja**
- Sibling checkout of [`gauderio-ui-kit`](https://github.com/huilianpatrikseidel/gauderio-ui-kit) (or pass `-DEGE_GUIK_DIR=<path>`)

### Windows (PowerShell)

```powershell
# 1. Fetch/update bundled ExifTool into vendor/exiftool
powershell -NoProfile -ExecutionPolicy Bypass -File scripts/update-exiftool.ps1

# 2. Configure, build, and run tests
powershell -NoProfile -ExecutionPolicy Bypass -File scripts/build.ps1 -Preset windows-clang-release -RunTests

# 3. Stage portable bundle into Deploy/
powershell -NoProfile -ExecutionPolicy Bypass -File scripts/build.ps1 -Preset windows-clang-release -Install
```

### Linux / macOS

```bash
cmake -S . -B build/release -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/release --parallel
ctest --test-dir build/release --output-on-failure
```

---

## Documentation & Contributing

- **Contributor & Architecture Guide:** [CONTRIBUTING.md](CONTRIBUTING.md)
- **Full Documentation Index:** [docs/README.md](docs/README.md)
- **Changelog:** [CHANGELOG.md](CHANGELOG.md)

---

## License

Copyright © 2026 **Huilian Patrik Seidel**.
Licensed under the **GNU Lesser General Public License v3.0 (LGPL-3.0)** — see [LICENSE.txt](LICENSE.txt).

Powered by [ExifTool](https://exiftool.org/) by Phil Harvey and [Gauderio UI Kit](https://github.com/huilianpatrikseidel/gauderio-ui-kit).
