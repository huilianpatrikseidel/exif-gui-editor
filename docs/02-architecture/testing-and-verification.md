# Testing and verification

Three levels, in the order to reach for them.

## 1. ctest — the default

```bash
ctest --test-dir build --output-on-failure
```

One QtTest binary, console subsystem, no PATH setup needed. It links every library
including `AppLib`, so the controller layer is testable headlessly: `AppController` can be
driven through a whole export — scan, read, plan, write — against real files in a
`QTemporaryDir` and the real ExifTool.

That is the reason `AppLib` exists at all. Anything that can be tested here should be.
Tests that need an event loop use `QTRY_VERIFY_WITH_TIMEOUT` and `QSignalSpy`; the
controller-level ones are a worked example.

## 2. Probes — for real files too big or too personal to commit

A small `.cpp` compiled against the built DLLs, run by hand:

```bash
g++ -std=c++17 -O2 -o probe.exe probe.cpp \
  -I<repo>/src -I$QT/include -I$QT/include/QtCore -I$QT/include/QtGui \
  -L$QT/lib -L<repo>/build \
  -lQt6Core -lQt6Gui -legeApp -legeCore -legeExifTool -legeGeo -legeImaging
```

Used for the acceptance runs that cannot live in ctest: the 9.8 GB video, the 8976-file
load, geotagging a real MP4. They exercise the same classes the UI does, so a probe passing
means the pipeline works even before the UI is wired.

**Convention for real files:** copy to the root of `D:` first, never operate on the library,
and delete the copy afterwards. Every acceptance run in this project has followed it.

## 3. UI automation — for the parts only the UI can prove

Qt Quick exposes a UI Automation tree on Windows, so the app can be driven from PowerShell.
This is how the export flow, the repeat-export warning and the rename were verified end to
end. It is also the most fragile level; everything below is a trap that cost time.

### Clicking

**`SelectionItemPattern.Select()` does nothing on a QML `RadioButton`.** It works on the
widget equivalent, which is why the technique appeared to work before the migration and then
silently stopped: the call returns successfully and the radio stays unselected. Click the
element's `BoundingRectangle` with a synthesized mouse event instead:

```powershell
$r = $element.Current.BoundingRectangle
[W]::Click([int]($r.X + $r.Width/2), [int]($r.Y + $r.Height/2))
```

**Several elements share a name.** A section header and its label are both "Rename"; a
`FindFirst` by name returns whichever comes first in tree order, and clicking a plain label
does nothing. Filter by control type — `ListItem` for a `CollapsibleSection` header,
`CheckBox`, `Button`.

**Dialogs are descendants of the main window**, not separate top-level windows. Searching
the desktop's children for the confirmation dialog finds nothing; search the main window's
descendants.

**A control scrolled out of the options panel still appears in the tree, with a plausible
rectangle.** UIA reports where a clipped QML item *would* be, and Qt Quick does not offer
`ScrollItemPattern`, so `ScrollIntoView()` is not available and a click on that rectangle
lands on whatever is actually drawn there. Nothing errors; the test simply reads as "the
setting had no effect", which is indistinguishable from a real bug — it cost a round of
debugging a feature that was working. Scroll the panel the way a person would, then re-find
the element, and assert on `TogglePattern.ToggleState` before and after so a click that did
not land cannot be mistaken for one that did:

```powershell
[W]::Wheel($panelX, $panelY, -3)     # MOUSEEVENTF_WHEEL, negative scrolls down
$el = FindByName $root $name $type   # rectangles are stale after scrolling
$state = $el.GetCurrentPropertyValue([System.Windows.Automation.TogglePattern]::ToggleStateProperty)
```

Checking the rectangle against the *window* is not enough — it is the panel's viewport that
clips, and a control below it can still be inside the window.

**But that guard then rejects the footer.** Export is pinned below the scrolling panel, so a
"is it inside the panel viewport" check refuses it and no amount of scrolling helps. Pinned
controls need their own click path that checks only that the rectangle exists. Two clicking
helpers, not one.

### Wait for the window handle; never sleep a fixed time

`MainWindowHandle` stays `0` while the binary is being scanned after a build, and a fixed
`Start-Sleep` then reports a handle of zero — which reads exactly like "the UI is broken".
Poll instead:

```powershell
for ($i = 0; $i -lt 45; $i++) {
    Start-Sleep -Seconds 2
    $p.Refresh()
    if ($p.HasExited) { "died: $($p.ExitCode)"; exit 1 }
    if ($p.MainWindowHandle -ne 0) { break }
}
```

### Naming

**Qt Quick does not name controls for accessibility the way widgets do.** A widget spin box
inherits a name from its buddy label; a QML one is an anonymous spinner, indistinguishable
from the next. `OffsetBox` takes a `label` and sets `Accessible.name` from it — which serves
screen readers too, so it is not test-only scaffolding.

**Do not also set `Accessible.role`.** Qt Quick Controls manage the role themselves, and
overriding it discards the name. This looked like `Accessible.name` not working at all.

### Capturing

`PrintWindow` with `PW_RENDERFULLCONTENT` (flag `2`) captures the window without it being
foreground, which matters because `SetForegroundWindow` is unreliable under Windows'
foreground lock. Screen-coordinate capture grabs whatever is on top instead — once it
produced a screenshot of Explorer.

**Keep `System.Drawing` out of the `Add-Type` source.** On .NET 10, `Bitmap`, `Graphics`,
`Size` and `ImageFormat` are spread across `System.Drawing.Common`,
`System.Drawing.Primitives`, `System.Private.Windows.GdiPlus` and
`System.Private.Windows.Core`; `Add-Type -ReferencedAssemblies` has to name all four or the
compile fails with a cascade of CS0012/CS1069. Compile only the P/Invoke declarations —
which touch nothing but `IntPtr` and `int` — and do the bitmap work in PowerShell, where the
runtime resolves the assemblies itself:

```powershell
$bmp = New-Object System.Drawing.Bitmap($w, $h)
$g   = [System.Drawing.Graphics]::FromImage($bmp)
$hdc = $g.GetHdc()
[void][W]::PrintWindow($hwnd, $hdc, 2)
$g.ReleaseHdc($hdc)
$bmp.Save($path, [System.Drawing.Imaging.ImageFormat]::Png)
```

### Loading files without dragging

`main.cpp` passes `app.arguments().mid(1)` to `AppController::openPaths`, so a folder can be
handed over on the command line. That is there for Explorer's "Open with", but it also means
automation never has to synthesize a drag: launch with the path and the grid is populated by
the time the window is up.

### Quoting arguments to ExifTool from PowerShell

`-GPSLatitude=-29.6883` is split at the second `-` and arrives as two arguments; ExifTool
then reports `File not found - .6883` and writes nothing. Quote the whole argument:

```powershell
& $et "-GPSLatitude=-29.6883" "-GPSLatitudeRef=S" -overwrite_original $file
```

The same slip once truncated a timestamp and produced the run that revealed exit status 0 is
not success — see the invariant in [CLAUDE.md](../../CLAUDE.md).

### Seeing errors at all

```powershell
$env:QT_FORCE_STDERR_LOGGING = "1"
```

**A GUI-subsystem binary discards `qWarning` and QML errors.** Without this the app appears
silent even when QML is failing to load. It hid a real cross-thread bug for two phases and a
dead `QMetaObject::invokeMethod` for one more. Set it before theorising about any odd
behaviour.

### PowerShell returns everything, not just what you returned

A helper that ends with `return $found` still emits anything else the function wrote to the
output stream, so an uncaptured `ClickElement $h` inside it turns the result into an array —
and the caller gets a `Boolean` where it expected an element (`[System.Boolean] does not
contain a method named 'TryGetCurrentPattern'`). Wrap calls whose value you do not want in
`[void](...)`.

### Process lifetime

The app does not survive between PowerShell tool invocations — each is its own session.
Drive the whole flow in a single script: launch, act, verify, kill.

Killing the app hard leaves the `-stay_open` ExifTool child running. Closing the window
normally does not. See technical-debt for the Job Object fix.

## Antivirus

On this machine the first execution after a build can take minutes and may fail outright
while the binary is scanned. A second run of the same file is fast. Kaspersky has also
quarantined `ExifGuiEditorTests.exe` outright as a false positive. Do not chase a first-run
failure before repeating it, and see technical-debt for why code signing is a phase 9
requirement rather than a nicety.

*Last verified: 2026-09-01*
