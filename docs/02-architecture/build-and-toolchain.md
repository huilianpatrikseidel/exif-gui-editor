# Build and toolchain

CMake with Ninja and MinGW. **No FetchContent, no vcpkg** — the only external dependency
is ExifTool, which is vendored as a binary rather than built.

Commands are in [../../CONTRIBUTING.md](../../CONTRIBUTING.md).

## Target layout

Five shared libraries plus the executable, listed in [../../CONTRIBUTING.md](../../CONTRIBUTING.md).
Each sets `WINDOWS_EXPORT_ALL_SYMBOLS ON` and a matching `*_BUILD` compile definition, and
each has an export header (`CoreLibExport.h`, `GeoLibExport.h`, …) defining a `*_EXPORT`
macro that expands to `Q_DECL_EXPORT` while building the library and `Q_DECL_IMPORT`
elsewhere.

Output names drop the `Lib` suffix and take an `ege` prefix: `CoreLib` → `egeCore.dll`.

## Symbol export

See the invariant in [../../CONTRIBUTING.md](../../CONTRIBUTING.md). Short version: on MinGW,
auto-export is all-or-nothing, so a library either marks every public class or none.

## Qt modules

Linked today: `Core Gui Widgets Svg Network Concurrent`, plus `Test` for the test binary.

`Qml Quick QuickWidgets Positioning Location` are probed at configure time and reported,
but **not linked yet**. They arrive with `MapPanel` in phase 6. Linking them early would
pull the QML runtime into `Deploy` for no benefit, and `windeployqt` would then need
`--qmldir`.

Qt WebEngine is not an option: it is absent from this Qt installation and does not build
with MinGW. That rules out a Leaflet-in-a-webview map and is why the map is Qt Location.

## Deploy

`CMAKE_INSTALL_PREFIX` is `Deploy/`. `windeployqt` runs as a `POST_BUILD` step against both
the app and the test binary — the app does not link Qt Test, so without the second run
`Qt6Test.dll` would never be deployed.

The vendored ExifTool is installed to `Deploy/exiftool/`, which is where
`ExifToolLocator::bundledPath()` looks.

## Tests

One `ctest` entry running a QtTest binary. Unlike the sibling SamplerEditor project, it is
a **console** executable, so a failing case is identifiable from CI logs.

The two build details that keep it runnable — output directory and the offscreen platform
plugin — are documented in [../../CONTRIBUTING.md](../../CONTRIBUTING.md) because getting either wrong
produces a failure that does not look like a build problem.

## Sanitizers

Opt-in ASan/UBSan through CMake options, off by default:

```bash
cmake -B build-asan -G Ninja -DCMAKE_BUILD_TYPE=Debug -DENABLE_ASAN=ON
```

The configure step self-checks the toolchain and aborts early with an actionable message if
it cannot link a sanitized binary. MinGW GCC on Windows ships no libasan, so this is for
MSVC/Clang or Linux.

*Last verified: 2026-09-02*
