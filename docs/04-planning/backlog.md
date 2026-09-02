# Backlog

Phases as approved in the implementation plan. Each is a slice that leaves the app
runnable, not a layer.

| Phase | State | Scope |
|---|---|---|
| 0 | **done** | Skeleton: CMake/Ninja/MinGW/Qt, four libs + exe, Deploy + windeployqt, build number and .rc generation, docs, CI. Window opens, 13 tests green. |
| 1 | **done** | `ExifToolSession` (persistent `-stay_open`), `ExifToolCommand`, vendored ExifTool 13.59 via `tools/fetch-exiftool.ps1`. 23 tests green, including a write/read round trip and accented paths. |
| 2 | **done** | Topaz-style shell: drag-and-drop and command-line paths, `FileScanner`, threaded `MetadataReader`, `FileGridModel` + delegate, `ThumbnailProvider` Windows Shell path, `OptionsColumn` scaffold. Verified against 8976 files / 142.8 GiB without the window ever blocking. |
| 3 | **done** | Date section, `FilenameDateParser`, `DatePlanner`, `TagRecipe`, `BatchRunner`, `ExportController`. Live preview in the grid and a real write through the Export button, driven end to end by UI automation over 107 real files. |
| 3.5 | **done** | Migrated the UI from QWidgets to Qt Quick with the FluentWinUI3 style. Libraries untouched; 46 tests green throughout. Export verified end to end through the QML UI on 107 real files. |
| 4 | **done** | `PreflightCheck` (structural MP4 inspection + free-space check), BLOCKED badges, per-file progress from the temporary's size, destination folder, remove-original, `RenameMask` and the Rename section. |
| 5 | **done** | `GeoLib`: `TrackLog`, `GeoResolver`, `SyntheticGpxWriter`, `GeoTagRecipe`, Location section. Track logs and interpolation from neighbours, with the video position written to `UserData`, `Keys` and `ItemList`. Verified on a real MP4. Place names resolved offline by `PlaceLookup` and shown in the grid, for read and interpolated positions alike. |
| 6 | open | `MapPanel` and the manual pin. Qt Location in QML — the runtime is already in `Deploy` since the migration. Interpolation moved into phase 5 and is done. |
| 7 | open | Metadata, Privacy and Filter sections |
| 8 | open | JPEG watermark (`WatermarkRenderer`) — the only feature ExifTool cannot provide |
| 9 | open | Inno Setup installer, **code signing** (see technical-debt: heuristics flag the unsigned binary), app icon, pt-BR/en translations, final docs |

## Known gaps carried out of phase 0

- **No app icon.** `increment_build.cmake` emits an `.rc` without an `ICON` entry until
  `app-icon.ico` exists. Phase 9.
- **`PreflightCheck` must also reject oversized non-`mdat` atoms**, not just the `stco`
  promotion case — discovered in phase 1, see
  [../03-exiftool-reference/large-files-and-quicktime.md](../03-exiftool-reference/large-files-and-quicktime.md).

## Left over from phase 5

**Reverse geocoding is done.** `PlaceLookup` resolves coordinates to place names offline
through `Geolocation.dat`, and the grid shows the name under each tile - for positions read
from files and for positions the app interpolated alike. Display only: nothing is written.
`GeolocationTimeZone` comes back with it, unused so far but the only way the app can know a
file's real offset rather than assuming the machine's.

**The map still wants a place name for the pin** (phase 6). `PlaceLookup::resolve()` takes a
bare coordinate and needs no file, so the pin can call it directly.

**The three-app check passed.** A geotagged MP4 carries `UserData`, `ItemList` and `Keys`,
and Google Photos, Samsung Gallery and Windows Photos all recognise the result - confirmed by
opening a real file in each. Writing all three atoms rather than betting on one is what makes
that true; do not trim the set to whichever one seems redundant.

## Left over from phase 4

**Caption** was listed in the phase and belongs with the other IPTC/XMP fields, so it moves
to phase 7 with the rest of the Metadata section rather than standing alone.

## Pulled forward from phase 3

The large-file acceptance test was run early, against a copy of the real 9.8 GB
`carnavalia-extendido.mp4`, driven through `ExifToolSession`. It passed in 42.6 s with the
media data provably untouched — full result in
[../03-exiftool-reference/large-files-and-quicktime.md](../03-exiftool-reference/large-files-and-quicktime.md).

It also surfaced the "exit status 0 is not success" defect now covered by an invariant and
by `sessionTreatsRejectedTagsAsFailure`. What remains for phase 3 is `TagRecipe` and
`BatchRunner` around a mechanism that is now known to work.
- **CI is Linux-only and does not run the GUI.** Windows and macOS jobs are absent rather
  than known-red; adding them is worth doing once the app has something to smoke-test.

*Last verified: 2026-09-01*
