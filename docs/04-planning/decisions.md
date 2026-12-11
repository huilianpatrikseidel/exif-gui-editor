# Decisions

Settled trade-offs, recorded so they are not re-litigated.

## Drive ExifTool as a subprocess rather than parsing containers

ExifTool is thirty thousand lines of format knowledge covering formats this project would
otherwise reimplement badly. The cost is a Perl process and a text protocol; `-stay_open`
reduces the former from roughly 300 ms per file to about 5 ms.

## Keep `-api LargeFileSupport=1` even though 13.59 defaults it on

The project was planned on the belief that EXIF Date Changer failed on large videos because
it never passed this option. Measurement in phase 1 showed the belief was half wrong: the
option is the correct mechanism, but its default flipped to `1` somewhere between 12.52 and
13.59, so on a current ExifTool the flag is a no-op. See
[../03-exiftool-reference/large-files-and-quicktime.md](../03-exiftool-reference/large-files-and-quicktime.md)
for the two-version comparison.

It stays because a default that changed once can change again, because the 12.x default was
`0`, and because Settings lets a user point at their own ExifTool. It costs one argument.

The consequence worth stating plainly: with 13.59 in place, EXIF Date Changer's remaining
failure on large files is inside EXIF Date Changer. Replacing it is still the answer —
that is the component being replaced — but this app is not "the version that passes the
missing flag".

## Bundle ExifTool instead of requiring an install

The bug that motivated this project came from a stale bundled copy, which argues for the
opposite. The deciding factor is reproducibility: behaviour must not change with whatever
is on the user's `PATH`. The compromise is that an explicit path in Settings **wins over
the bundle**, so a newer ExifTool can be tested without rebuilding.

Note this reverses the search order written in the original plan, which put the bundle
first. As planned, the setting could never take effect while the bundle existed, which
made it useless.

## Modern single-window shell instead of a tabbed layout

The original packs five tabs of options above a folder picker, with no view of the files
being changed. Reversing that — files on the left, options on the right, nothing written
until Export — is what makes a pre-flight preview possible at all.

## Reuse ExifTool's geotag interpolation via a synthetic GPX

For "these three files are in sequence and only the first has GPS", the obvious
implementation is a bespoke interpolator. Instead `SyntheticGpxWriter` builds a GPX in
memory from the anchors and hands it to `-geotag`, which reuses ExifTool's interpolation
along with its `GeoMaxIntSecs` / `GeoMaxExtSecs` tolerances for free.

`GeoPoint::interpolate` still exists, but for previewing the result in the grid — not for
deciding what gets written.

## The repeat-export warning is limited to relative changes

After a successful export the files are re-read and the pending change is applied to the
new values, so the controls stay as the user left them. For a shift that means the grid
immediately shows another shift of the same size waiting to be committed - press Export
twice and everything moves by double.

Warning on every re-export would be wrong, because the hazard is not general. `Absolute`
and `FromFilename` compute a target that does not depend on the stored value, so a second
run produces the identical result: `DatePlanner` reports nothing to change and Export
disables itself with no special handling. Only `Shift` reads the current time and moves it.

So `DateChange::isRelative()` gates the warning, and `FileGridModel` remembers which paths
this session already wrote so the message can say how many are affected. Both behaviours
are pinned by `onlyShiftCompoundsWhenExportedTwice`.

The alternative - resetting the section to "Leave dates alone" after each run - was
rejected: it throws away settings the user may want to apply to a second folder, and it
would fire on the modes where nothing can go wrong.

## The UI is Qt Quick with FluentWinUI3, not QWidgets

Decided at phase 3, after the widget UI already worked. FluentWinUI3 is a Qt Quick Controls
style with no widget equivalent, and it is the only way to get one consistent Fluent look
across platforms - native widget styles give three different looks instead.

Timing drove it more than preference: phases 4 to 8 are almost entirely new UI, so the
rewrite cost roughly triples if deferred. At phase 3 it was about 1,200 lines, all of it
inside `src/ui`.

The evidence that the layering was right is that the 46 tests passed before and after
without a single change: the four libraries of the time never moved. See
[../02-architecture/ui-styling.md](../02-architecture/ui-styling.md).

## The controller layer lives in a library, not the executable

`AppController`, `FileGridModel`, `ExportController` and `ThumbnailImageProvider` were
compiled into the executable, which meant the test binary could not link them. Whole paths -
writing copies to a destination folder, deleting originals afterwards - could only be
checked by driving the UI, and driving a native `FolderDialog` through UI automation tests
the Windows shell rather than this project.

Moving them into `AppLib` turned that from an automation problem into a linking one. The
three tests that now cover it run headless in ctest, use real files and the real ExifTool,
and assert on what is on disk afterwards.

It paid immediately: the extraction surfaced
`QMetaObject::invokeMethod: No such method BatchRunner::stop()` - the string-based invoke in
`ExportController`'s destructor had never matched anything, so the ExifTool child process was
never asked to exit. A GUI-subsystem binary had been swallowing that warning.

## Place names are shown, never written

The grid names the town each position falls in. Nothing is written into any file, and no
Metadata field is populated from it.

The reason is that a reverse-geocode is an inference, not an observation. The database
answers with the nearest city in it, which is a good label for a photo and a bad value for a
metadata field that other software will later treat as fact — and the app cannot tell the
two cases apart from the coordinate alone. The distance cap in `PlaceLookup` keeps the label
honest; writing it would outlive that context.

It also earns its keep as a check on the app's own work: an interpolated position that lands
in the wrong town is obvious in a way that `-29.68, -53.81` is not, which is exactly the
mistake a mismatched track log produces.

## Reverse geocoding resolves coordinates, not files

`MetadataReader` does not add `-api Geolocation` to the per-file read, even though that is
the obvious way to do it. Two reasons, both measured:

- It costs about 20% on a batch (600 files: 5.1 s → 6.2 s) and resolves the same town once
  per file.
- It cannot answer for a position that is not in a file yet, which is precisely the
  interpolated case the Location section exists to produce.

`PlaceLookup` takes a bare coordinate instead, caches by the position rounded to ~1.1 km,
and serves both. A folder shot in one town costs a handful of lookups rather than one per
file, and a file about to be given a position reads the same as the neighbours it came from.

## The map is a pane, behind a Loader, and optional

`MapPanel.qml` sits under the grid in a vertical splitter rather than in a dialog or in the
options column. A pin is chosen by looking at where the files already are, so the map has to
be visible at the same time as the grid it is about to change; and the options column is
320-460 px, which is a thumbnail, not a map.

It is the only part of the app that imports QtLocation, and the only part that needs a
network. Both make it a liability if it is loaded unconditionally: a missing module would
stop the window from opening at all - the failure mode phase 5 shipped once already, since
QML is compiled at run time. Behind a `Loader` the module is touched only when the map is
opened, and `Loader.Error` becomes a message that names what is missing while the rest of
the app carries on.

`find_package(Qt6 ... Location)` is `QUIET` for the same reason: the build must succeed
without it.

## OSM tiles are requested from OpenStreetMap directly

Qt's OSM plugin does not point at OpenStreetMap. It asks `maps-redirect.qt.io` which
providers to use, and for Street Map the answer is Thunderforest - whose tiles arrive
watermarked **"API Key Required"** across the whole map. Disabling the providers repository
does not help: the plugin's built-in fallback is Thunderforest too.

## Migrate completely from Qt 6 / QML / QWindowKit to Gauderio UI Kit (`guik`) + C++20

Decided after the Qt 6.11 + FluentWinUI3 + QWindowKit deployment reached ~153 MB (~113 MB of Qt/QML/opengl32sw/plugin overhead outside vendored ExifTool) and runtime QML compilation caused silent UI regressions.

- **UI Framework:** Migrated to the in-house C++20 GPU-accelerated SDF framework **Gauderio UI Kit (`guik`)**, linked selectively (`guik::widgets_std` + `guik::platform_extras`, excluding `guik_widgets_music`) from configurable `-DEGE_GUIK_DIR` (default `../gauderio-ui-kit`).
- **Missing Widgets Promoted to `guik`:** `CollapsibleSection`, interactive `CalendarPicker`, GPU Web Mercator `MapView`, `Filmstrip`, `AboutDialog`, `AppWindowShell`, virtualized `ThumbnailGrid` enhancements, real child-scrolling `ScrollView`, `TitleBar::addTrailingAction`, `Win32WindowChrome::setDarkFrame` / `setTaskbarProgress` / `systemPrefersDark`, and `FileDialogs` were implemented directly inside `gauderio-ui-kit` with showcase demos, Catch2 tests, and docs (Windows 11 Mica/Acrylic window materials were intentionally removed from both repos for a 100% consistent GPU SDF surface).
- **Typography:** Adopted `guik_core`'s embedded **Jost + Space Mono** fonts (removing `NotoSans-*.ttf`).
- **Zero Qt in Domain & Imaging:** Replaced `QProcess`/`QXmlStreamReader`/`QSettings`/`QImage`/`QPainter`/`QtLocation` with C++20 STL (`ege::Subprocess`, strict in-house GPX XML parser, atomic `config.json` with automatic `config.ini` migration, `stb_image` + `ExifOrientation` + Win32 Shell/WMF + FreeType/HarfBuzz `WatermarkRenderer`, and native WinHTTP/`NSURLSession`/`libcurl` `OsmTileProvider`).
- **Installer License:** Kept the existing LGPL screen in `installer/` for now.

*Last verified: 2026-11-21*

The obligation that comes with it: OSM's tile policy asks for an identifying `User-Agent`,
which `osm.useragent` sets, and discourages bulk use. A desktop tool panning a map a few
times a session is within it. A wide release with many users would not be, and should either
carry a Thunderforest key or run its own cache - noted in the backlog rather than solved
here.

## An empty Metadata box leaves the field alone

One text box cannot mean both "set this to nothing" and "do not touch this", and of the two
the destructive reading is the one that costs a user their copyright line. So blank means
leave alone, and removing is the Privacy section's job — which is also where the warning
about what a strip costs belongs.

The price is that clearing a *single* field is not expressible: Privacy works by category,
not by field. Recorded in the backlog rather than solved, because nothing has asked for it.

## The filter hides rows through a proxy, and skips them from the same decision

`FileGridModel` keeps four arrays aligned with its file list — plans, geo results, new
names, places — every one indexed by row. Teaching it to hide rows would mean remapping
indices in each of those places, and one mistake would show one file's data under another's
name.

`FileFilterProxy` leaves all of that untouched. It carries no logic of its own: it reads
`FilteredOutRole`, which the model answers from the same `FileFilter` that `buildBatch`
consults. That is the point — a file hidden from the grid and a file skipped by the batch
are the same decision, so they cannot drift apart and write something the user cannot see.

## Console test binary

The sibling SamplerEditor project builds its tests as a GUI-subsystem executable and
documents that a failing case therefore cannot be identified from CI logs. Building a
console binary costs nothing and avoids inheriting that.

## QWindowKit is vendored, to get Mica

Mica is not reachable from Qt Quick by configuration - the write-up is in
[../02-architecture/ui-styling.md](../02-architecture/ui-styling.md) - so it was a choice
between doing without it and taking on a dependency.

It was taken, on these terms:

- **Vendored, not committed**, at a pinned revision, fetched by `tools/fetch-qwindowkit.ps1`
  exactly as ExifTool is. QWindowKit reaches into Qt's private implementation, so tracking a
  moving branch is not a thing to do; upgrading it is a deliberate act with a rebuild and a
  look at the window afterwards.
- **Optional at build time.** CMake detects it; without it `hasWindowKit` is false, the app's
  own title bar is not built, and the window is an ordinary framed one. Nothing about the
  build breaks if the fetch was never run.
- **It replaced code, rather than adding to it.** The hand-rolled DWM calls in `main.cpp` are
  gone, and so is the `dwmapi` link.

What it costs: the caption is ours to draw and maintain, in `TitleBar.qml` and
`CaptionButton.qml`. What it does not cost is the window behaviour - dragging, snapping,
resizing and the Snap Layouts flyout all stay Windows' own, because the strip and each button
are registered with the agent rather than reimplemented.

The same dependency is what would provide Liquid Glass on macOS, which is noted in the
backlog and is not a reason on its own: a macOS backdrop around FluentWinUI3 controls is a
Mac frame with a Windows app inside it.

*Last verified: 2026-09-03*

## Horizontal top FilterBar complements side panel filters

Side panel filters are suited for configuring deep batch metadata inclusion/exclusion rules. For rapid photo triage, browsing, and isolation (by media type, star rating, pick/reject flags, capture date, or filename), a horizontal top bar immediately beneath the title bar provides instant feedback with zero scroll overhead. The FilterBar binds reactively to `FileGridModel` and updates thumbnail visibility without modifying file states.

## Standardized on Acrylic frosted glass with midnight-slate tint

Testing proved that standard Mica fallback colors can blend into complex wallpapers or light desktop backgrounds. Standardizing on Acrylic blur (`DWMSBT_TRANSIENTWINDOW`) with an 85% midnight-slate translucent tint layer ensures uniform readability, sharp text contrast, and consistent dark-mode aesthetics across diverse Windows environments.

## Modular Fluent Dark Inno Setup Architecture

The legacy monolithic Inno Setup script was replaced by a 9-module decoupled Pascal Script architecture (`installer/`). Key architectural decisions:
- **Design Token Decoupling (`installer_constants.iss`):** All dimensions, colors, and the `APP_NAME_STR` constant are isolated, allowing 100% turnkey reuse across new projects.
- **Native Fluent Vector Glyphs (`GetFluentIconFont`):** Eliminates bitmap rasterization traps (such as black box artifacts in Delphi VCL `TBitmapImage`) by using Microsoft's native `Segoe Fluent Icons` (Windows 11) and `Segoe MDL2 Assets` (Windows 10/11) via `TLabel` with 100% vector transparency.
- **Dynamic Lifecycle and Frictionless Updates:** When existing installations are detected, the GNU LGPL license screen is automatically bypassed (`ShouldSkipPage`), dynamically adapting the navigation sidebar to a clean 4-stage flow.


