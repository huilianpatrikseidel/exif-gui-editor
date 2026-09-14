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

## The title bar and the system scheme

Qt paints the title bar from the **system** scheme, not from the one the app chose. An app
set to dark on a light Windows therefore had a light title bar above a dark window.
`DWMWA_USE_IMMERSIVE_DARK_MODE` fixes it, and Qt wraps neither that nor anything else in DWM.

The app no longer calls DWM itself - the caption is drawn by `TitleBar.qml` and the attribute
is set through the agent, `setWindowAttribute("dark-mode", theme.dark)`, re-applied whenever
the scheme changes because DWM does not follow Qt's palette on its own. The finding still
matters, because it is why that call has to exist at all.

Worth keeping in mind if this is ever done by hand again: **the attribute alone does nothing
on a window that is already showing.** The non-client area is repainted only when the frame is
invalidated, so it needs a nudge:

```cpp
SetWindowPos(handle, nullptr, 0, 0, 0, 0,
             SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
```

Measured with the app dark and Windows light: without the nudge the title bar stayed at
`#FCFCFB`, with it `#202020`.

## Mica, and why it needs QWindowKit

The window uses the Mica backdrop, through a vendored **QWindowKit**. Qt cannot do it alone,
and the reason is structural rather than a missing setting.

### Why Qt alone cannot

Attempted properly first. Everything reported success:

```
MICA backdrop hr=0x00000000        # DWMWA_SYSTEMBACKDROP_TYPE = DWMSBT_MAINWINDOW
MICA window colour rgba(0,0,0,0)   # transparent clear
MICA format alpha=8                # alpha channel requested
```

...and no backdrop appeared. The window styles say why:

| | |
|---|---|
| `WS_EX_LAYERED` | **set** |
| `WS_CAPTION`, `WS_THICKFRAME` | **absent** |

Two facts collide:

1. **Qt Quick's only translucency path on Windows is a layered window**, and it enables it
   only for `Qt::FramelessWindowHint`. Measured with a bare `Window { color: "transparent" }`
   and nothing else in it: framed it stays opaque at `#0C0C0C`; add the frameless hint and the
   desktop shows through.
2. **DWM does not draw a system backdrop on a layered window**, and a window with no caption
   or thick frame has no DWM-managed frame for one to be drawn into.

Also tried and ruled out along the way: all three RHI backends (`d3d11`, `opengl`, `software`
- OpenGL renders correctly but ignores the transparent clear entirely, the other two produce
garbage), `QSurfaceFormat::setAlphaBufferSize(8)`, `DwmExtendFrameIntoClientArea` with a
sheet-of-glass margin, and `ApplicationWindow.background: null`.

### What QWindowKit does instead

The shape Mica actually needs, which is also what WinUI 3 uses: keep `WS_CAPTION |
WS_THICKFRAME` so the window stays an ordinary one, delete the *visual* non-client area by
handling `WM_NCCALCSIZE`, and present the client area through **DirectComposition** so it can
be transparent without being layered. Qt Quick otherwise creates its swap chain with
`CreateSwapChainForHwnd`, where DXGI ignores per-pixel alpha outright.

Three things have to be in place, all before the first window exists
(`src/main.cpp`, `src/ui/qml/Main.qml`):

```cpp
qputenv("QT_QPA_DISABLE_REDIRECTION_SURFACE", "1");  // DirectComposition, not an HWND swap chain
QQuickWindow::setDefaultAlphaBuffer(true);
```
```qml
color: hasWindowKit ? "transparent" : palette.window
```

Because the visual frame is gone, the caption is ours: `TitleBar.qml` and `CaptionButton.qml`.
Nothing there reimplements dragging, snapping or resizing - the strip is handed to the agent
with `setTitleBar`, each button with `setSystemButton`, and Windows still owns the gestures,
including the Snap Layouts flyout on the maximise button.

### Two traps in the wiring

Both cost a full round of measurement, and neither announces itself.

1. **`TitleBar.qml` must `import QWindowKit 1.0`.** Without it `WindowAgent.Minimize` is a
   plain `ReferenceError`, every `setSystemButton` call aborts, and the buttons quietly become
   ordinary title bar: Windows drags the window and Qt never sees the click. The window looks
   completely right and no button does anything.
2. **Registration must happen after `setup()`.** The agent has no context until then, and in
   QML children complete before the root window does - so `Component.onCompleted` on the title
   bar or its buttons is too early. `Main.qml` calls `titleBar.registerWithAgent()` straight
   after `windowAgent.setup(window)` instead.

### How it was verified

Attributes and styles, read back from the live window:

| | |
|---|---|
| `WS_EX_LAYERED` | **false** - the blocker is gone |
| `WS_CAPTION`, `WS_THICKFRAME` | **true** - native snap, resize and shadow |
| `DWMWA_SYSTEMBACKDROP_TYPE` | **2** (`DWMSBT_MAINWINDOW`) |
| `DWMWA_IMMERSIVE_DARK_MODE` | follows the app's scheme |

The pixel alone proves nothing here, because DWM's Mica fallback solids and FluentWinUI3's
`palette.window` are the same two colours - `#202020` dark, `#F3F3F3` light. What separates
them is flipping `DWMWA_SYSTEMBACKDROP_TYPE` on the live window from outside the process:

| backdrop | title bar pixel |
|---|---|
| `DWMSBT_NONE` | `230,168,129` - the wallpaper, through a transparent client area |
| `DWMSBT_MAINWINDOW` (Mica) | `243,243,243` |
| `DWMSBT_TRANSIENTWINDOW` (Acrylic) | `211,211,211` |
| `DWMSBT_TABBEDWINDOW` (Mica Alt) | `232,232,232` |

Every type renders differently, so the client area really is transparent and DWM really is
compositing behind it.

**The tint is flat on this machine**, at any window position and in both schemes, even though
the wallpaper is a bright photograph. That is DWM, not the app: File Explorer - a Mica window
shipped by Windows - reads `232,232,232` flat at two very different screen positions too, which
is exactly the Mica Alt value in the table above. The app renders what the system renders.

Caption buttons are exercised through UI Automation, found by the accessible names they
publish: maximise reaches `IsZoomed` with the glyph swapping to Restore, restore returns the
original size, minimise reaches `IsIconic`, close ends the process.

**`PrintWindow` cannot verify any of this.** It does not render the DWM-drawn non-client
area, so a screenshot shows dark where the title bar simply was not drawn - which is exactly
how "the title bar is already dark" got believed for three phases. Use a real screen capture
and sample a pixel:

```powershell
$g.CopyFromScreen($r.L, $r.T, 0, 0, (New-Object System.Drawing.Size($w, 32)))
$px = $bmp.GetPixel([int]($w / 2), 10)
```

**Activation matters when measuring.** `SetForegroundWindow` from a background shell is
refused by the foreground lock, and a click on an inactive window is spent waking it up rather
than pressing what is under the pointer - which is how the caption buttons were judged broken
after they had already been fixed. Activate with a real click on the empty part of the title
bar, then check `GetForegroundWindow` before believing anything.

*Last verified: 2026-09-03*

---

## Modern UI Enhancements & Components

### 1. Acrylic Frosted-Glass Backdrop
- The application standardizes on **Acrylic blur** (`DWMSBT_TRANSIENTWINDOW`) on Windows 11 with custom fallback on Windows 10.
- A subtle midnight-slate tint (`#161B22` / `#0D1117` at 85% opacity in dark mode) is blended above the DWM frosted glass layer to guarantee legibility, contrast, and high readability of text and controls against complex, bright, or colorful desktop wallpapers.

### 2. Lightroom-Style Top FilterBar (`FilterBar.qml`)
- Positioned immediately beneath the translucent custom title bar.
- Implements multi-attribute filtering (text, photo/video media type, 1-5 star ratings, triage pick/reject flags, and date hierarchies).
- Designed with compact Fluent pill buttons, hover micro-interactions, and instant reactive updates across `FileGridModel`.

### 3. Embedded Local Typography & Vector Iconography
- **Noto Sans Font Family:** Bundled directly in application resources (`:/fonts/NotoSans-*.ttf`) and loaded via `QFontDatabase` to ensure identical, crisp typography across all machines without system font dependencies.
- **`SvgIcon.qml` Component:** Dedicated vector rendering component using Qt Quick's `Image` with SVG color tinting (`MultiEffect` / `ColorOverlay`), enabling sharp DPI-independent iconography across all theme modes.

### 4. Settings Dialog (`SettingsDialog.qml`)
- Modal window with frosted glass styling and tabbed navigation for application preferences (Theme Mode: Dark/Light/System; Window Backdrop; Language selection).
- Accessible via the title bar gear icon, integrated with QWindowKit non-client hit testing.

