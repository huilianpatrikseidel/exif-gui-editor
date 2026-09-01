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

### Seeing errors at all

```powershell
$env:QT_FORCE_STDERR_LOGGING = "1"
```

**A GUI-subsystem binary discards `qWarning` and QML errors.** Without this the app appears
silent even when QML is failing to load. It hid a real cross-thread bug for two phases and a
dead `QMetaObject::invokeMethod` for one more. Set it before theorising about any odd
behaviour.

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
