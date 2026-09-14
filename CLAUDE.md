# EXIF GUI Editor — agent and contributor guide

A Qt 6 / C++17 desktop app for editing photo and video metadata in batches: dates, GPS,
captions, renaming, privacy scrubbing. It drives a bundled ExifTool rather than parsing
containers itself.

**Read this file before searching the source.** It exists so that facts which cost a full
investigation to rediscover are already in context. If something here is wrong, fixing it
is more valuable than working around it.

---

## Why this project exists

EXIF Date Changer Pro cannot write metadata to videos larger than 4 GB. The mechanism is
ExifTool's `LargeFileSupport` option: with it off, `WriteQuickTime.pl` stops at the first
64-bit atom with `End of processing at large atom (LargeFileSupport not enabled)`.

Measured on a synthetic 4.3 GB MP4 carrying a 64-bit `mdat`:

| ExifTool | Result |
|---|---|
| **12.52** — what EDC shipped with | `Error: End of processing at large atom (LargeFileSupport not enabled)` |
| **13.59** — current | Writes successfully |

The default changed. `ExifTool.pm` now reads
`[ 'LargeFileSupport', 1, 'flag indicating support of 64-bit file offsets' ]`, so on 13.59
the option is on unless something turns it off, and passing it explicitly is a no-op.

**This means the version swap alone should fix large files, and EDC failing with 13.59 in
place is a defect in EDC itself, not in ExifTool.** That does not weaken the case for this
app — it strengthens it, because the broken component is the one being replaced — but it
does change what the invariant below is for. It pins behaviour against an older or
differently-configured ExifTool; it is not a repair.

An earlier version of this document claimed the missing flag was the whole cause. It was
wrong, and the measurement above is why.

---

## Build and test

The toolchain is **MinGW + Ninja + Qt 6.11.1**, driven by CMake. Neither Ninja nor Qt is
on `PATH` by default on the dev machine.

```bash
export PATH="/d/Development/Softwares/QT/6.11.1/mingw_64/bin:/d/Development/Softwares/QT/Tools/Ninja:/d/Development/Softwares/QT/Tools/mingw1310_64/bin:$PATH"
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 8
```

**Two dependencies are vendored but not committed**, each at a pinned revision, each fetched
by its own script. Both are third-party trees with their own history and no business in this
repository's log:

```powershell
.	oolsetch-exiftool.ps1      # vendor/exiftool  - the tool the whole app drives
.	oolsetch-qwindowkit.ps1    # vendor/qwindowkit - the Mica backdrop and the frameless window
```

CMake detects each and degrades rather than failing: without QWindowKit the window is an
ordinary framed one, `hasWindowKit` is false in QML, and the app's own title bar is not
built. Configure prints which of the two it found.

Tests need no extra setup — the test binary is built into the build root, beside every DLL
it links, and `tests/CMakeLists.txt` sets `QT_QPA_PLATFORM=offscreen` as a test property:

```bash
ctest --test-dir build --output-on-failure
```

Two build-level details make that work, and removing either brings back a failure that
looks like a broken test but is not:

- **The test binary lives in the build root, not `build/tests`.** Windows resolves DLLs
  from the executable's own directory before `PATH`, and all four `ege*.dll` plus the
  deployed Qt set are in the build root. Left in `build/tests` the process dies during
  loader init with `STATUS_DLL_INIT_FAILED` (`0xC0000142`) before `main()` runs.
- **`qoffscreen.dll` is copied explicitly.** `windeployqt` inspects the binary, concludes
  it needs the `windows` platform plugin, and ships only that. With `QT_QPA_PLATFORM=offscreen`
  and no offscreen plugin, `QGuiApplication` has no platform to load and startup dies with
  no diagnostic at all.

> **Note on this machine:** the first execution after a build can take minutes and may fail
> spuriously while the antivirus scans the newly written binaries. A second run of the same
> files is fast. Do not chase a first-run failure before repeating it.

---

## Repo map

Five shared libraries plus the executable.

| Target | DLL | Owns |
|---|---|---|
| `ExifToolLib` | `egeExifTool.dll` | The ExifTool subprocess: locator, persistent `-stay_open` session, argument building (`src/exiftool`) |
| `CoreLib` | `egeCore.dll` | Scanning, filters, date planning, tag recipes, renaming, pre-flight, batch runner, settings (`src/core`) |
| `GeoLib` | `egeGeo.dll` | Track logs, position resolving and interpolation, GPS recipes for photo **and** video, offline reverse geocoding (`src/geo`) |
| `ImagingLib` | `egeImaging.dll` | Thumbnails and watermark rendering (`src/imaging`) |
| `AppLib` | `egeApp.dll` | The controller layer QML binds to: `AppController`, `FileGridModel`, `ExportController`, `ThumbnailImageProvider` (`src/ui`) |
| `ExifGuiEditor` | `.exe` | `main.cpp` and the QML (`src/ui/qml`), and nothing else. `MapPanel.qml` is the one piece behind a `Loader`: it imports QtLocation, which is optional at build *and* run time |

`AppLib` exists so the controller layer can be **tested**. While it lived in the executable,
nothing above `CoreLib` could be linked by the test binary, and whole paths - writing to a
destination folder, deleting originals - could only be checked by driving the UI. Keep
`main.cpp` the only thing outside it.

The dependency direction is `ExifToolLib` → `GeoLib` → `CoreLib` → `AppLib` → executable, with
`ImagingLib` standing alone. **`GeoLib` sits below `CoreLib`, not above it**, which is the
opposite of what the phase plan assumed: `MediaFile` carries a `GeoPoint`, so putting the
geo code on top would make the two libraries depend on each other. Everything in `GeoLib`
therefore takes plain coordinates and times rather than a `MediaFile` — including the phase
5 recipes.

---

## Invariants

Each of these was learned the hard way; violating one produces a bug that is expensive to
trace back.

### Every ExifTool invocation passes `-api LargeFileSupport=1`

Redundant on 13.59, where it is already the default — and pinned anyway. The default was
`0` through the 12.x series, a user can point the app at their own older ExifTool through
Settings, and a default that changed once can change again. Stating it costs one argument
and removes a whole class of silent, size-dependent failure.

It belongs in the one place that builds argument lists (`ExifToolCommand`), never sprinkled
at call sites, so a new code path cannot omit it.

The same applies to `-charset filename=UTF8` and `-charset exiftool=UTF8`: the target
library is full of paths like `Galeria Samsung/huilian-patrik/concertos`, and arguments
must be written to ExifTool's stdin as UTF-8 — never `QString::toLocal8Bit`.

### Exit status 0 is not success

ExifTool exits `0` and prints `1 image files updated` even when it rejected individual
tags. Measured against the real 9.8 GB video: a command writing ten date tags had seven
refused with `Warning: Invalid date/time`, and the exit status was still `0`. Judging by
status alone turns that into silent partial corruption spread across a batch.

`ExifToolResult::ok` is therefore `status == 0 && !hasSevereWarnings()`, where severe means
any warning ExifTool did not mark `[minor]`. Warnings are parsed out of stderr and kept in
`ExifToolResult::warnings` so the grid can show them per file. Never reintroduce a plain
`status == 0` check.

### Video GPS goes in three different atoms, and they are not the same one

An earlier version of this file claimed `-geotag` cannot write GPS to MP4, reasoning from the
`Geotag` pseudo-tag's `AllowGroup => '(exif|gps|xmp|xmp-exif)'`. **That was wrong.** Measured
on ExifTool 13.59, the atom dump after a `-geotag` run reads:

```
| - Tag 'udta'
| | | - Tag 'ilst'
| | | | GPSCoordinates = -29.688-053.808+116.000/
| | | | - Tag '©xyz', Type='data'
```

It writes `©xyz` in ISO-6709. Second time in this project that a conclusion drawn from
ExifTool's source lost to a measurement — the first was `LargeFileSupport`. **Measure before
asserting.**

The real problem is different: the two write to *different* atoms.

| | Group | Atom |
|---|---|---|
| The Samsung camera in the target library | `UserData:GPSCoordinates` | `moov/udta/©xyz` |
| ExifTool's `-geotag` | `ItemList:GPSCoordinates` | `moov/udta/meta/ilst/©xyz` |

Confirmed on three library videos for the camera side, and by experiment for ExifTool's.

The requirement is that Google Photos, Samsung Gallery and Windows Photos all recognise the
result, and there is no way to learn from source which atom each app consults. So
`GeoTagRecipe` writes **all** of them: `-UserData:GPSCoordinates` (what the camera itself
writes), `-Keys:GPSCoordinates` (the QuickTime Keys variant), plus the `ItemList` and XMP that
`-geotag` produces on its own. A few dozen bytes removes the guess.

ExifTool converts to and from ISO-6709 itself (`ConvertISO6709` / `ConvInvISO6709`), so pass
decimal degrees and never format that string by hand.

Writing all three was confirmed against the real applications: a geotagged MP4 shows its
location in Google Photos, Samsung Gallery and Windows Photos. That is the reason the set
exists - none of the three could be predicted from the ExifTool source, and trimming it to
whichever atom looks redundant would silently break one of them.

**"`-geotag` writes ItemList" only holds when a `-geotag` actually runs.** Phase 6 found
that it often does not. A track produces one; a position interpolated from neighbours or
dropped on the map does not - those reach `GeoTagRecipe` as a bare position with no track
file, so nothing wrote ItemList and the video came out with two atoms of the three. The
phase 5 three-app check passed because it exercised the track path.

`videoGpsTags(includeItemList)` therefore takes ItemList explicitly when there is no track;
`ItemList:GPSCoordinates` is writable by assignment, measured. With a track it stays off, so
`-geotag`'s own value survives - that one carries altitude and an assignment cannot.
`pinnedVideoEndsUpWithAllThreeAtomsOnDisk` checks the file rather than the arguments,
because the argument list was right in the failing case too.

**Two values, never three.** `UserData:GPSCoordinates` accepts `"lat lon"` and rejects
`"lat lon alt"` with `Error converting value ... (PrintConvInv)`, writing nothing, at any
precision. ExifTool does store an altitude in that atom, but only through its own internal
path when `-geotag` fills it - not through a value assignment. `GeoTagRecipe::formatCoordinates`
therefore emits latitude and longitude only, and `videoCoordinatesCarryNoAltitude` pins it.
Nothing is lost: a track carrying elevation still gets it written by `-geotag`.

**Removing** GPS is not `-gps:all=`. On a photo that leaves the XMP copy behind, which still
carries a full position; on a **video it does nothing at all** - measured, 0 files updated
with all three atoms intact. `TagRecipe::gpsRemovalArguments` names the groups per kind.

### QuickTime dates are UTC; XMP and UserData are local

Measured on `20260830_183811.mp4`, shot at 18:38:11 in UTC−3:

| Tag | Value |
|---|---|
| `QuickTime:CreateDate` (mvhd) | 21:38:11 — UTC |
| `Track*` / `Media*` (tkhd/mdhd) | 21:38:11 — UTC |
| `UserData:DateTimeOriginal` | 18:38:11−03:00 — local |
| `XMP-xmp:CreateDate` | 18:38:11 — local |

That three-hour split is the format, not a bug, and `-api QuickTimeUTC=1` is what produces
it from a local time typed by the user. Two consequences:

1. The system timezone is a silent input. The grid must show what will be written, and
   Settings must allow an override.
2. **All QuickTime date tags are written in one pass from one value.** The same file above
   has `QuickTime:ModifyDate` at 18:38:11 — three hours out of step with its own
   `CreateDate`. That is the defect this app must not reproduce.

Because `-api` is per-command, batches are grouped by file type and issued as separate
`-execute` blocks.

### `-TAG<STR` reads STR as a tag name unless it contains a `$`

Renaming was first implemented by substituting the date in C++ and emitting
`-FileName<2026-08-30 - %f.%e`. ExifTool answered `Invalid tag name ... Use '=' not '<' to
assign a tag value` and renamed nothing, while still exiting 0.

The right form is the documented one, and it is what the original tool does: the mask **is**
an ExifTool `-d` date format, passed through verbatim, together with `-FileName<CreateDate`.
`%%f` is ExifTool's own escape for `%f`.

`RenameMask::dateFormat()` therefore returns the mask untouched. Its C++ substitution
survives only in `preview()`, so the grid can show the resulting name before anything runs.
When no date is being written, the name is derived from `MediaFile::captureTimeSource` - the
exact tag the grid displayed - so the preview and the result cannot disagree.

### A QObject member is not a child, and does not follow moveToThread

`MetadataWorker` held its `MetadataReader` by value. `moveToThread` moves an object and its
**children**; a member is neither, so the reader stayed affiliated with the thread that
constructed the worker while its `QProcess` was driven from another. Qt says so plainly -
`QObject: Cannot create children for a parent that is in a different thread` - and nobody
saw it for two phases, because a GUI-subsystem binary discards `qWarning` unless
`QT_FORCE_STDERR_LOGGING=1` is set.

Anything that must live on a worker thread is constructed inside the slot that runs there,
not as a member. And when something behaves oddly around threads, run with that variable
set before theorising.

### A reverse-geocode without a distance cap is a confident lie

ExifTool's Geolocation database always answers with the *nearest* city, and never says the
nearest city is absurd. Measured on 13.59: the middle of the South Atlantic returns a town
1163 km away, Antarctica returns Chile at 4243 km, and the nonsense coordinate `999,999`
returns Chile at 2934 km — all with status 0 and no warning.

`PlaceLookup` therefore always passes `-api GeolocMaxDist`, and a match outside it is an
answer ("nowhere near anywhere"), not a failure. Note the shape of that answer: ExifTool
warns `No suitable location in Geolocation database`, the warning is **not** marked
`[minor]`, so `ExifToolResult::ok` is false for a perfectly correct result. Gate on the
parsed output, not on `ok`.

Anything else that reverse-geocodes later — the map pin in phase 6 — goes through
`PlaceLookup` for this reason rather than calling ExifTool directly.

### A tag that does not exist fails the whole file, so every tag list is measured

`Warning: Sorry, ItemList:Keywords doesn't exist or isn't writable` carries **no `[minor]`
prefix**, so `ExifToolResult::ok` is false and the file is reported as failed - for one
wrong name in a list of twenty. Phase 7 wrote five such names from memory, and each was
caught only by writing it to a real file:

| Invented | Reality |
|---|---|
| `EXIF:BodySerialNumber` | it is `EXIF:SerialNumber` |
| `EXIF:CameraOwnerName` | not in this group |
| `ItemList:Make`, `ItemList:Model` | ItemList has neither |
| `UserData:Software` | UserData has none |
| `UserData:GPSLatitude` | UserData carries only `GPSCoordinates` |

**A removal list is exactly as dangerous as a write list** - `-UserData:GPSLatitude=` fails
the file just as `-UserData:GPSLatitude=x` would. `everyMetadataTagThisAppWritesIsActuallyWritable`
writes *and* deletes every tag in every list against a real file of each kind, which is the
only check that can catch this. Never add a name to those lists from memory.

Video is where they differ most: `Keywords` exists in `Keys` and `QuickTime` but not in
`UserData` or `ItemList`, while `Copyright`, `Artist` and `Description` exist in all of them.

### Deletions are emitted before writes, and the order is load-bearing

ExifTool applies assignments in the order it receives them. Measured on 13.59:

```
-Copyright=kept -all=     ->  nothing survives
-all= -Copyright=kept     ->  the copyright is there
```

So `TagRecipe` emits every `Privacy` deletion first and every `Metadata` write after. Get it
backwards and a batch that strips *and* re-labels silently produces empty files, exiting 0
the whole way. `deletionsAreEmittedBeforeEveryWrite` pins the ordering rather than the
output, because the output looks fine until a user opens a file.

The same ordering is what makes "strip everything but keep the date" work: the file's own
capture time is rewritten after the `-all=`.

**`-all=` does not remove a video's dates.** `mvhd`/`tkhd`/`mdhd` are structure, not
metadata, so `QuickTime:CreateDate` survives it (measured). The Privacy section says so
rather than implying the strip is total.

### QML is compiled at run time, so the build cannot vouch for it

`qsTr("one " "two")` is a C++ idiom — adjacent string literals concatenate there. In
JavaScript they do not, and this shipped in the first commit as a syntax error inside
`LocationSection.qml`. The build succeeded, `ctest` passed all 75 tests, and the app died
with exit `-1` and no window. Use explicit `+`.

The wider point is the process failure, not the typo. Phase 5 was verified with a probe,
which links the libraries directly and never loads a `.qml` file, so nothing exercised the
QML until a clean-build check happened to launch the binary. **A change under `src/ui/qml`
is not verified until the app has been launched and the affected section rendered.** ctest
and probes both bypass the QML engine entirely.

Launching with a folder argument populates the grid without synthesizing a drag, and
`QT_FORCE_STDERR_LOGGING=1` is what makes the engine's errors visible at all — see
[testing-and-verification.md](docs/02-architecture/testing-and-verification.md).

The Mica work produced a sharper example: `TitleBar.qml` used `WindowAgent.Minimize` without
importing `QWindowKit`, so all three `setSystemButton` calls died on a `ReferenceError`. The
window rendered perfectly, every caption button was drawn in the right place and reported
itself correctly to UI Automation, and not one of them did anything. **A rendered window is
not a working one** — an unimported name is a run-time error inside one handler, and the rest
of the file carries on without it.

### Export macros: one explicit export disables all the implicit ones

Shared libraries rely on `WINDOWS_EXPORT_ALL_SYMBOLS`. On **MinGW**, auto-export applies
only while *no* symbol is explicitly exported — adding `__declspec(dllexport)` to a single
class silently unexports everything else in that library. Every public class in a library
therefore carries its `*_EXPORT` macro, or none of them do. Today all five libraries use
the explicit form, so a new public class must get the macro.

MSVC has the mirror-image problem: `WINDOWS_EXPORT_ALL_SYMBOLS` never covers **data**
symbols, so a `Q_OBJECT` class used across a library boundary fails to link on its
`staticMetaObject`.

### MSVC encodes `class` versus `struct`

MSVC puts the class-key in the mangled name; GCC does not. A type defined as
`struct GeoPoint` but forward-declared `class GeoPoint;` links on MinGW and fails on MSVC
with `LNK2019`. Forward declarations must match the definition.

---

## Documentation

| Looking for | Read |
|---|---|
| How to use the app | [docs/01-usage/](docs/01-usage/) |
| How it is built, threads, data model | [docs/02-architecture/](docs/02-architecture/) |
| How to test and verify, including UI automation | [docs/02-architecture/testing-and-verification.md](docs/02-architecture/testing-and-verification.md) |
| ExifTool behaviour this project depends on | [docs/03-exiftool-reference/](docs/03-exiftool-reference/) |
| What is open, planned or deferred | [docs/04-planning/](docs/04-planning/) |

### Maintenance rules

1. **Cite file paths and symbol names, never line numbers.** Line numbers go stale within a
   single commit; `GeoTagRecipe::forVideo` stays findable.
2. **Every document carries a `Last verified:` line** with a date. If you read a document
   while working and it was still accurate, bump it.
3. **Anything deferred goes into
   [docs/04-planning/technical-debt.md](docs/04-planning/technical-debt.md) in the same
   change that defers it**, with the reason.
4. **A change that alters an invariant above must update this file in the same commit.**
   The invariants list is a contract, not a summary.
5. **Mark unverified claims** with `> **To confirm**` instead of asserting them. A confident
   wrong statement costs more than an admitted gap.
6. **Record decisions, not just outcomes**, in
   [docs/04-planning/decisions.md](docs/04-planning/decisions.md).

---

*Last verified: 2026-09-03*
