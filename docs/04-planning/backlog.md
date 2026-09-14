# Backlog

Phases as approved in the implementation plan. Each is a slice that leaves the app
runnable, not a layer.

| Phase | State | Scope |
|---|---|---|
| 0 | **done** | Skeleton: CMake/Ninja/MinGW/Qt, four libs + exe, Deploy + windeployqt, build number and .rc generation, docs, CI. Window opens, 13 tests green. |
| 1 | **done** | `ExifToolSession` (persistent `-stay_open`), `ExifToolCommand`, vendored ExifTool 13.59 via `tools/fetch-exiftool.ps1`. 23 tests green, including a write/read round trip and accented paths. |
| 2 | **done** | Modern single-window shell: drag-and-drop and command-line paths, `FileScanner`, threaded `MetadataReader`, `FileGridModel` + delegate, `ThumbnailProvider` Windows Shell path, `OptionsColumn` scaffold. Verified against 8976 files / 142.8 GiB without the window ever blocking. |
| 3 | **done** | Date section, `FilenameDateParser`, `DatePlanner`, `TagRecipe`, `BatchRunner`, `ExportController`. Live preview in the grid and a real write through the Export button, driven end to end by UI automation over 107 real files. |
| 3.5 | **done** | Migrated the UI from QWidgets to Qt Quick with the FluentWinUI3 style. Libraries untouched; 46 tests green throughout. Export verified end to end through the QML UI on 107 real files. |
| 4 | **done** | `PreflightCheck` (structural MP4 inspection + free-space check), BLOCKED badges, per-file progress from the temporary's size, destination folder, remove-original, `RenameMask` and the Rename section. |
| 5 | **done** | `GeoLib`: `TrackLog`, `GeoResolver`, `SyntheticGpxWriter`, `GeoTagRecipe`, Location section. Track logs and interpolation from neighbours, with the video position written to `UserData`, `Keys` and `ItemList`. Verified on a real MP4. Place names resolved offline by `PlaceLookup` and shown in the grid, for read and interpolated positions alike. |
| 6 | **done** | `MapPanel` (Qt Location, OSM tiles) behind a `Loader`, clustered markers for the batch, and the pin as a fourth Location source. Found and fixed a real gap on the way: without a track, `-geotag` never runs, so video was getting two of the three GPS atoms. |
| 7 | **done** | Metadata (copyright, creator, credit, caption, keywords), Privacy (strip all / camera identity / location, with an option to keep the date) and Filters (kind, camera, name, date range) — the filter hides rows through a proxy and skips them in the batch from the same decision. Five tag names written from memory turned out not to exist; each would have failed the whole file. |
| 8 | **done** | JPEG watermark (`WatermarkRenderer` in `ImagingLib`), dynamic placeholders (`{date}`, `{time}`, etc.), font scaling, contrast shadow, lossless EXIF/MakerNote preservation via `-tagsFromFile` copy pipeline, `WatermarkSection.qml`, and unit tests. |
| 9 | **done** | Multi-resolution `app-icon.ico` (16-256px), pt-BR and en i18n (`.ts`/`.qm` via `lrelease`), Inno Setup installer packaging (`installer.iss` -> `ExifGuiEditor_Setup.exe`), and user documentation in `docs/01-usage/`. |

## Cross-platform: structured for it, never proven

`.github/workflows/build.yml` builds and tests on `ubuntu-latest`, `windows-latest` and
`macos-latest`. **It has never run.** The repository has no remote — seven commits, all
local — so every claim about this app on Linux or macOS is a claim about the source, not
about a build that happened.

What the source does provide:

| | |
|---|---|
| `ThumbnailProvider` | Windows Shell path under `Q_OS_WIN`, with `QImageReader` as the portable fallback. Off Windows: thumbnails for JPEG/PNG and friends, none for raw or video. |
| `ExifToolLocator` | Both branches present. |
| QWindowKit, the generated `.rc`, `windeployqt` | All under `if(WIN32)` / `#ifdef Q_OS_WIN`, and the window falls back to an ordinary framed one when QWindowKit is absent. QWindowKit itself builds on all three platforms, but only the Windows path has been run. |

So it *should* build. Nobody has watched it. Push to a remote, or build in WSL, before
anything is said about it out loud — and before stacking any platform-specific dependency
on top.

## Glass, on both platforms, and why neither is a styling decision

QWindowKit — now vendored, see below — has attributes for both: `mica`, `mica-alt`,
`acrylic-material`, `dwm-blur` on Windows, and `glass-effect`, `glass-corner-radius`,
`glass-tint-color` on macOS — the last
three read as `NSGlassEffectView`, which is Liquid Glass, with `blur-effect`
(`NSVisualEffectView`) as the older fallback. So the answer to "could we have Mica *and*
Liquid Glass" is: apparently yes, through one dependency.

**It still would not look right, and that is the part worth remembering.** Both are window
*backdrops*. Every control inside is drawn by Qt Quick in the FluentWinUI3 style — 
Microsoft's design language, chosen deliberately because it looks identical on every
platform (see [../02-architecture/ui-styling.md](../02-architecture/ui-styling.md)). Liquid
Glass around Fluent controls is a macOS frame with a Windows app inside it. Getting a
genuinely native Mac look is a second controls style, not a backdrop.

Qt's own position: forward-compatible on macOS 26, still "looking into how to best enable the
liquid glass effect in our styles", with `UIDesignRequiresCompatibility` as the opt-out. That
work is on the *native* styles, so it does not reach this app either way.

Also unresolved: `NSGlassEffectView` is reported to be private API, which is an App Store
question if the app ever goes there.

## The Fluent pass (between phases 7 and 8)

The controls were already Fluent; everything painted by hand was not. `UiTheme` now carries
the published WinUI 3 tokens and no QML file names a colour, a size or a radius directly —
see [../02-architecture/ui-styling.md](../02-architecture/ui-styling.md).

Fixed on the way: **the light theme never applied**. `main.cpp` set `Qt::ColorScheme::Dark`
for "dark" and did nothing for "light", so choosing light on a dark Windows changed nothing.
And **the title bar followed the system, not the app** — fixed through DWM, which also needs
a frame-change nudge to take effect on a window that is already showing.

**Mica is not reachable from Qt Quick alone**, and the reason is structural rather than a
setting that was missed. Qt implements Quick translucency as a *layered* window and only for
frameless ones; DWM draws no system backdrop on a layered window, and a frameless one has no
DWM frame to draw into. Measured both halves. It was taken the rest of the way afterwards —
see below.

## Mica (after the Fluent pass, before phase 8)

QWindowKit is vendored, the same way ExifTool is: not committed, fetched by
`tools/fetch-qwindowkit.ps1` at a pinned revision, gitignored. It reaches into Qt's private
implementation, so "whatever main is today" is not something to build against.

The window now keeps `WS_CAPTION | WS_THICKFRAME` — native snap, resize and shadow — while
the *visual* frame is removed through `WM_NCCALCSIZE`, and the client area is presented
through DirectComposition so it can be transparent without being layered. `TitleBar.qml` and
`CaptionButton.qml` draw the caption; the strip and each button are handed to the agent, so
Windows still owns the gestures, Snap Layouts included. All the hand-rolled DWM code in
`main.cpp` is gone.

**The backdrop is real, and flat on this machine.** Every backdrop type renders a different
pixel (`NONE` shows the wallpaper through the window, Mica `243`, Acrylic `211`, Mica Alt
`232`), which is what proves DWM is compositing behind a genuinely transparent client area.
What does *not* happen is the wallpaper texture coming through: the tint is uniform at any
window position, in both schemes. That is the machine, not the app — File Explorer, a Mica
window shipped by Windows, reads `232,232,232` flat at two very different screen positions
too. Worth re-checking on another machine before drawing conclusions about it.

Two traps cost a full round of measurement each, both written up in
[../02-architecture/ui-styling.md](../02-architecture/ui-styling.md): a missing
`import QWindowKit 1.0` turned every `setSystemButton` call into a silent `ReferenceError`
(the window looked perfect and no caption button did anything), and registration from
`Component.onCompleted` runs before `setup()` has created the agent's context.

Fixed on the way: `AppController` and `UiTheme` are now declared *before* the engine, so it
is destroyed first. The other order left every binding re-evaluating against a dangling
context property on shutdown — a screenful of `Cannot read property of null` as the window
closed.

## Carried out of phase 7

**Correcting a wrong position is now possible**, as the phase 6 note anticipated: strip the
location in Privacy and place a new one from the map or a track in the same batch. The
deletions run before the writes, so the two do not fight. It is two checkboxes rather than
one action, which is honest about what is happening but worth revisiting if it turns out to
be a common need.

**Metadata clears nothing.** An empty box means "leave alone", because one control cannot
mean both that and "wipe this field". Clearing a *single* field - the copyright but not the
caption - is therefore not expressible; Privacy is all-or-nothing per category. No one has
asked for it yet.

**Filters do not persist.** They are a property of the batch in front of you, not a setting,
and are cleared by loading a new folder.

## Carried out of phase 6

**The map needs the network; nothing else does.** Tiles come from
`tile.openstreetmap.org`. With no connection the tiles stay blank while the markers, the
pin and the place names keep working, because all three are computed locally. There is
deliberately no "offline" banner: a failed tile fetch does not set `Map.error`, so any such
banner would be guessing.

**OSM's tile policy** asks for an identifying `User-Agent` (set) and discourages bulk use.
Fine for a desktop tool at this scale; a wider release should revisit it — see
[decisions.md](decisions.md).

**The pin fills gaps only**, like the other two sources: a file that already carries a
position is never moved. Deliberate, but it means correcting a *wrong* position is not
possible yet. That belongs with the Privacy section's GPS-stripping in phase 7, where
"remove, then re-place" becomes a two-step the user can actually express.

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

*Last verified: 2026-09-12*
