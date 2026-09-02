# UI styling

Qt Quick with the **FluentWinUI3** style, set once in `main.cpp`:

```cpp
QQuickStyle::setStyle("FluentWinUI3");
```

Unlike a native style, FluentWinUI3 renders identically on every platform. Qt's own
documentation is explicit: it "is not a native style and can be run on all supported
platforms, looking more or less identical everywhere." That uniformity is the reason the UI
moved off QWidgets.

## Why the UI moved from widgets to QML

The widget build used whatever style Qt considered native — `windows11` here, `macOS` on a
Mac, `Fusion` on Linux. That looks *right* on each platform but **different** across them,
and FluentWinUI3 is a Qt Quick Controls style that cannot be applied to widgets at all.

The migration was done at phase 3 rather than later because the cost grows with every phase:
phases 4 to 8 are almost entirely new UI. At the time of the move it was about 1,200 lines.

What made it bounded is the layering. `ExifToolLib`, `CoreLib`, `GeoLib` and `ImagingLib`
were **not touched** — the 46 tests passed unchanged before and after, which is the evidence
that the boundary held. `FileGridModel` survived too: a `QAbstractListModel` is consumed by a
QML `GridView` directly, needing only `roleNames()`.

The parts that were rewritten: the shell, the drop view, the tile delegate, the options
column, the collapsible section and the date section.

## Layout of the QML side

| File | Role |
|---|---|
| `src/ui/AppController.{h,cpp}` | The only new C++ layer. Turns model state into bindable properties and QML calls into the operations the widget shell performed. Also holds `DateChangeController`. |
| `src/ui/ThumbnailImageProvider.{h,cpp}` | Serves `image://thumbnails/<path>`. Replaces the hand-written `QThreadPool`. |
| `src/ui/UiTheme.{h,cpp}` | The WinUI 3 design tokens, as the context property `theme`. See below. |
| `src/ui/qml/` | `Main`, `EmptyDropView`, `FileGrid`, `FileTile`, `MapPanel`, `OptionsColumn`, `CollapsibleSection`, and `sections/` — `Output`, `Date`, `Location`, `Rename`, `Metadata`, `Privacy`, `Filters`, `OffsetBox`. |

`AppController` is exposed as a single context property named `app`, so no QML type
registration is needed anywhere. `fileModel` is typed `QAbstractListModel*` and
`dateChange` is a plain `QObject*`; QML reaches their properties through the meta-object
system.

## Traps found during the migration

**The image provider receives the id still percent-encoded.** `QQuickImageProvider` does not
decode it, contrary to the obvious assumption. `ThumbnailImageProvider` calls
`QUrl::fromPercentEncoding` itself. Encoding is still worth doing at the model end, so a `#`
in a filename cannot truncate the URL.

**Thumbnail scheduling is now free.** QML's `Image` with `asynchronous: true` calls the
provider on a worker thread and only for delegates on screen, which is what the deleted
`ThumbnailLoader` did by hand.

**A GUI-subsystem binary swallows `qWarning`.** Set `QT_FORCE_STDERR_LOGGING=1` to see QML
errors and Qt warnings at all. Without it the app appears silent even when QML is failing to
load — and it hid a real threading bug for two phases (see CLAUDE.md).

**Qt Quick does not name controls for accessibility the way widgets do.** A widget spin box
inherits a name from its buddy label; a QML one is an anonymous spinner. `OffsetBox` takes a
`label` and sets `Accessible.name` from it. Setting `Accessible.role` as well *breaks* the
name on a Control, because Qt Quick Controls already manage the role.

**`SelectionItemPattern.Select()` does not work on a QML RadioButton** through UI Automation,
though it does on the widget one. Anything driving the UI has to click the element's
`BoundingRectangle` instead.

## Deployment

`windeployqt` needs `--qmldir src/ui/qml` or none of the Qt Quick modules or the
FluentWinUI3 assets are copied — the app then starts and shows nothing. `--no-virtualkeyboard`
trims a module the import scan pulls in but this app has no use for.

`Deploy` is about 153 MB: 40 MB of that is the vendored ExifTool, 20 MB is
`opengl32sw.dll`, and 13 MB is the QML runtime plus the style's image assets.

## Design tokens

`UiTheme` (`src/ui/UiTheme.{h,cpp}`) is exposed to QML as the context property `theme`,
beside `app`. It carries the published WinUI 3 values, because the FluentWinUI3 style draws
the *controls* and nothing else — every tile, badge, separator and map overlay in this app is
painted by hand, and those were using invented numbers.

| Token | Value |
|---|---|
| `captionSize` / `bodySize` / `bodyLargeSize` / `subtitleSize` / `titleSize` | 12 / 14 / 18 / 20 / 28 |
| `controlRadius` / `surfaceRadius` | 4 / 8 |
| `spacingXs` … `spacingXl` | 4, 8, 12, 16, 20 |
| `critical` / `caution` / `success` / `attention` | the system fill colours, per scheme |
| `textOnAccent` | white on light, black on dark |
| `divider` / `cardStroke` | DividerStrokeColorDefault / CardStrokeColorDefault |
| `textSecondaryOpacity` / `textTertiaryOpacity` | 0.77 / 0.53 dark, 0.61 / 0.45 light |

A C++ object rather than a QML singleton: a singleton inside a `.qrc` needs a `qmldir` and an
import path, and the light/dark half of this is worth a test.

**Nothing in QML may name a colour, a font size or a radius directly.** Before this pass
there were eight hex literals, six font sizes (10, 11, 12, 13, 14, 22 — four of them off the
ramp) and five radii (3, 4, 6, 8, 10).

## Colours in painted code

Anything drawn by hand comes from `theme` or from `palette.text` / `palette.highlight` with
one of the theme's opacities — never from `palette.mid`. Mid resolves to a near-background
grey under the dark scheme; it made the drop-zone subtitle and then the grid's date line
invisible, twice. Two uses had crept back in by phase 7 despite this note, which is why
`divider` and `cardStroke` now exist as tokens: a rule is easier to keep when there is
something correct to reach for instead.

## The title bar, and the Mica that was not

Qt paints the title bar from the **system** scheme, not from the one the app chose. An app
set to dark on a light Windows therefore had a light title bar above a dark window.
`DwmSetWindowAttribute(hwnd, 20, ...)` — `DWMWA_USE_IMMERSIVE_DARK_MODE` — fixes it, and Qt
wraps neither that nor anything else in DWM.

**The attribute alone does nothing on a window that is already showing.** The non-client area
is repainted only when the frame is invalidated, so it needs a nudge:

```cpp
SetWindowPos(handle, nullptr, 0, 0, 0, 0,
             SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
```

Measured with the app dark and Windows light: without the nudge the title bar stayed at
`#FCFCFB`, with it `#202020`.

**Mica was tried and removed.** `DWMWA_SYSTEMBACKDROP_TYPE` needs a transparent window for
the backdrop to show, and Qt Quick paints no background of its own — so the result was a
window with no background at all and light text on white. Mica assumes an app that draws its
content on explicit layered surfaces; this one is flat panels. Reinstating it is a layout
change, not a styling one.

**`PrintWindow` cannot verify any of this.** It does not render the DWM-drawn non-client
area, so a screenshot shows dark where the title bar simply was not drawn — which is exactly
how "the title bar is already dark" got believed for three phases. Use a real screen capture
and sample a pixel:

```powershell
$g.CopyFromScreen($r.L, $r.T, 0, 0, (New-Object System.Drawing.Size($w, 32)))
$px = $bmp.GetPixel([int]($w / 2), 10)
```

*Last verified: 2026-09-02*
