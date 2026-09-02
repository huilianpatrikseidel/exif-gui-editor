# Technical debt

Things deliberately deferred, with the reason. Anything added here must be added in the
same change that defers it.

## `AppSettings` constructs a `QSettings` per call

`AppSettings.cpp` builds a fresh `QSettings` for every getter and setter. Correct, and the
cost is irrelevant at the current call rate, but it will matter once the file grid reads
settings per row. Cache it behind the singleton when that happens.

## `GeoPoint::interpolate` ignores the antimeridian

Longitude is interpolated linearly, so two anchors straddling ±180° produce a point on the
wrong side of the planet. No photo batch in the target library goes near it, and the
written value comes from ExifTool's own geotag interpolation rather than this function
(see [decisions.md](decisions.md)). Worth fixing if this ever drives a write.

## The thumbnail cache never evicts

`ThumbnailImageProvider` keeps every thumbnail it has produced. Only the tiles QML actually
shows are ever requested, so idle memory stays low, but scrolling a library of nine thousand
files end to end would accumulate hundreds of megabytes and never give them back. Needs an
LRU bound. `clearCache()` exists and is not called by anything yet.

## A scan cannot be cancelled

`FileScanner::scan` accepts a cancellation flag and polls it, but `FileGridModel` never
passes one. Dropping a large tree by mistake means waiting it out. The plumbing is there;
only the wiring and a UI affordance are missing.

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
session — hence the note in [../../CLAUDE.md](../../CLAUDE.md).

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

## A hard kill leaves an ExifTool process behind

Closing the window normally shuts the `-stay_open` session down cleanly - verified as one
`exiftool.exe` while the app runs and none after it exits. Killing the process outright
(Task Manager, a crash, a debugger stop) skips the destructors, and the child survives
reading a stdin nobody will ever write to again. Thirty-five of them accumulated across one
session of UI-automation runs that ended in `Process.Kill()`.

The fix on Windows is a Job Object with `JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE`, which makes
the OS terminate children with the parent regardless of how the parent died. Worth doing
before this ships, since a user force-quitting an app that is rewriting a 9 GB file is not
an exotic scenario.

*Last verified: 2026-09-02*
