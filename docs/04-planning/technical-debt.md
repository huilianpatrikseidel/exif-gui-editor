# Technical debt

Things deliberately deferred, with the reason. Anything added here must be added in the
same change that defers it.

## `AppSettings` constructs a `QSettings` per call [RESOLVED]

Cached behind a function-static `s_settings` in `AppSettings::instance()`.

## `GeoPoint::interpolate` ignores the antimeridian

Longitudes are interpolated linearly, so two anchors straddling ±180° produce a point on the
wrong side of the planet. No photo batch in the target library goes near it, and the
written value comes from ExifTool's own geotag interpolation rather than this function
(see [decisions.md](decisions.md)). Worth fixing if this ever drives a write.

## The thumbnail cache never evicts [RESOLVED]

Converted from an unbounded `QHash` to a `QCache<QString, QImage>` with an LRU bound of
1,000 thumbnails (~70 MB maximum footprint). Eviction is handled automatically by Qt.

## A scan cannot be cancelled [RESOLVED]

Added `m_scanCancelled` (`std::atomic_bool`) and `cancelScan()` to `FileGridModel`, wired into
`FileScanner::scan(..., &m_scanCancelled)`, and exposed to QML via `AppController::cancelScan()`.

## Video thumbnails depend on the platform's codecs

The Windows shell returns a generic per-type icon rather than a frame when it cannot decode
the video - HEVC without the optional extension installed, most commonly. The grid marks
these as `Source::ShellIcon` and they are rendered as such, so nothing is misleading, but
they are also not useful. The cross-platform `QMediaPlayer` fallback promised in the phase 2
plan was not needed on Windows and has not been written.

## First run after a build is unreliable on the dev machine

Freshly written binaries are scanned by the antivirus on first execution: a run that
normally takes one second can take four minutes and can fail outright during loader init.
Not a code problem and not fixable from here, but it has already cost one debugging
session — hence the note in [../../CONTRIBUTING.md](../../CONTRIBUTING.md).

## Pre-flight tolerates a mixed stco/co64 file

`PreflightCheck` flags a file over 4 GB only when it has `stco` and **no** `co64`. A file
carrying both is let through, on the reasoning that the 32-bit table belongs to a short
audio or timecode track whose data sits below the 4 GB mark - which is what the real 9.8 GB
video in the target library looks like.

That reasoning is not airtight: a mixed file whose 32-bit track genuinely crosses the
boundary would pass pre-flight and then fail in ExifTool with `Can't yet promote offset to
64 bits`. Deciding properly means reading the chunk offsets themselves rather than just the
box types. The current behaviour errs toward letting work through rather than blocking files
that are fine, which is the right way round for a false positive nobody could act on.

## Antivirus heuristics flag the built binaries

Kaspersky quarantined `build/ExifGuiEditorTests.exe` as `VHO:Trojan.Win32.Agent.gen` - a
heuristic verdict, not a signature match. The behavioural profile is genuinely the one
malware has: an **unsigned** binary that **spawns a packed interpreter** (exiftool.exe is a
Perl runtime wrapped in an executable) and then **rewrites large numbers of files across the
user's disk**. Nothing about that is wrong here, and nothing about it looks innocent from
outside.

This retroactively explains the phase 0 symptom recorded below as "the first run after a
build is slow": it was never only scanning. Active heuristic analysis was holding the file.

Two separate consequences:

- **For development**: the project's `build/` and `Deploy/` folders need an exclusion in
  whatever scanner is running. That is the machine owner's decision to make, in their own
  security software - not something this project should work around.
- **For distribution**: an unsigned installer doing this will be flagged on other people's
  machines too. **Code signing belongs in phase 9 with the installer**, and submitting the
  binary to the vendor as a false positive is the follow-up. Shipping unsigned is not viable
  for software whose whole job is bulk-rewriting someone's photo library.

## A hard kill leaves an ExifTool process behind [RESOLVED]

Fixed on Windows by creating a Job Object configured with
`JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE` in `ege::Subprocess` (`src/exiftool/Subprocess.cpp`) and `PR_SET_PDEATHSIG` on Linux. Any child `exiftool` process is automatically terminated if the parent crashes or is force-killed.

## Non-Windows graphics/chrome/thumbnail backends (macOS & Linux)

The domain, subprocess, HTTP (`HttpClient_mac.mm` / `HttpClient_linux.cpp`), and UI layers compile cross-platform on C++20. Platform-specific `guik` GPU/chrome backends (Metal/Cocoa on macOS, OpenGL/Wayland/X11 on Linux) and `ThumbnailProvider` native macOS/Linux video frame extractors are being delivered in parallel as part of the post-Windows-MVP milestone.

*Last verified: 2026-11-21*
