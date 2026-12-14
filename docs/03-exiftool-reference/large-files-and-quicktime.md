# ExifTool behaviour this project depends on

Findings measured against ExifTool **13.59** on Windows. Every claim here was checked
against the shipped Perl source or a real file, not against documentation.

## Files larger than 4 GB

`WriteQuickTime.pl` reads an extended (64-bit) atom header and refuses to continue unless
the option is set:

```perl
} elsif (not $et->Options('LargeFileSupport')) {
    $et->Error('End of processing at large atom (LargeFileSupport not enabled)');
    last;
}
```

`QuickTime.pm` has the mirror check on the read path.

**The default changed between the versions that matter.** In 13.59 the Options table reads
`[ 'LargeFileSupport', 1, 'flag indicating support of 64-bit file offsets' ]`; through the
12.x series it was `0`.

Measured, not inferred. A synthetic 4.3 GB MP4 was built by appending a second `mdat` with
a 64-bit extended header to a real 1.4 MB Samsung clip, leaving `moov` and the original
`mdat` byte-identical so chunk offsets stayed valid (a sparse file, so the padding cost no
disk until written):

| ExifTool | Writing `QuickTime:CreateDate` |
|---|---|
| 12.52 | `Error: End of processing at large atom (LargeFileSupport not enabled)` |
| 13.59 | `1 image files updated`, and the value reads back correctly |

So passing `-api LargeFileSupport=1` on 13.59 changes nothing. It is kept as version
pinning — see the invariant in [CONTRIBUTING.md](../../CONTRIBUTING.md) — not as a fix.

### Verified on the real file

`carnavalia-extendido.mp4`, 9,765,989,938 bytes: `ftyp` → `moov` (4.48 MB) → a 64-bit
`mdat` of 9,761,503,856 bytes, two `co64` boxes and one small `stco`. 4K, 23.976 fps,
1:34:38.

Driven through the app's own `ExifToolSession` on a copy, writing every QuickTime date tag
from a single value with `-api QuickTimeUTC=1`:

- **42.6 s**, exit status 0, no warnings.
- All `QuickTime`, `Track*` and `Media*` dates landed on `23:30:10` UTC from a typed local
  `20:30:10` (UTC−3); `UserData` got `20:30:10-03:00`, XMP got `20:30:10`.
- `QuickTime:ModifyDate` came out **consistent with `CreateDate`**. In the source file it
  was three hours out of step — the defect described in [CONTRIBUTING.md](../../CONTRIBUTING.md).
- Output size byte-identical to the input, so `moov` did not grow and nothing shifted. The
  `stco` promotion hazard therefore never triggered; it remains a pre-flight case for files
  where `moov` does grow.
- Three 32 MB samples across `mdat` (start, middle, end) hash identically to the original,
  while `moov` differs. The media data was not touched.

Duration, resolution, frame rate and audio format all still read back correctly afterwards.

### Atoms other than `mdat` cannot be rewritten past a size limit

The first attempt at the synthetic file appended a giant `free` atom instead of an `mdat`,
and 13.59 refused it outright:

```
Error: 'free' atom is too large for rewriting (4403 MB)
```

That is a different gate (`$size > $maxReadLen` in `WriteQuickTime.pl`), and it is not
about `LargeFileSupport`. ExifTool streams `mdat` past its buffer but reads every other
atom into memory, so an oversized `free`, `skip` or `uuid` blocks the whole rewrite
regardless of version or options. `PreflightCheck` needs to cover it.

### The other case that still fails

If a file above 4 GB uses 32-bit `stco` offsets and the edit pushes them past the 4 GB
mark, ExifTool gives up rather than promoting the box:

```perl
$et->Error("Can't yet promote $tag offset to 64 bits");
```

`PreflightCheck` detects `stco` in a large file and reports it before the batch starts.
Muxers generally emit `co64` for files this size, so it is rare — but silent failure
halfway through a multi-GB rewrite is not an acceptable way to discover it.

`moof`/`mfra` (fragmented MP4) and `sidx`/`saio` are refused outright by
`WriteQuickTime.pl`; pre-flight covers those too.

## Dates

QuickTime stores `mvhd`, `tkhd` and `mdhd` times as UTC per the specification. XMP and the
`UserData` atoms carry local time. See the invariant in [CONTRIBUTING.md](../../CONTRIBUTING.md) for
the measured example and what the app must do about it.

API options that matter: `QuickTimeUTC` (default off), `WindowsLongPath` (default on when
`Win32::API` is available, and it is in the Windows build), `WindowsWideFile`.

## Geotagging

`-geotag` accepts GPX, NMEA RMC/GGA/GLL, KML, IGC, Garmin XML and TCX, Magellan PMGNTRK,
Honeywell PTNTHPR, Winplus Beacon text, Bramor gEO, Google Takeout JSON and CSV.

Interpolation and extrapolation are tunable through the API: `GeoMaxIntSecs` (default
1800), `GeoMaxExtSecs` (1800), `GeoMaxHDOP`, `GeoMaxPDOP`, `GeoMinSats`.

**`-geotag` does write QuickTime GPS.** An earlier version of this page said it did not,
reasoning from the `Geotag` pseudo-tag being declared
`AllowGroup => '(exif|gps|xmp|xmp-exif)'` in `ExifTool.pm`. The measurement disagrees — the
atom dump after a `-geotag` run on a real MP4:

```
| - Tag 'udta'
| | | - Tag 'ilst'
| | | | GPSCoordinates = -29.688-053.808+116.000/
| | | | - Tag '©xyz', Type='data'
```

That `AllowGroup` governs which group names may qualify the pseudo-tag, not where the result
lands. Second claim on this page overturned by measurement, after `LargeFileSupport`.

**The real constraint is which atom.** `©xyz` (`GPSCoordinates`) lives in more than one
QuickTime table, and the two writers disagree:

| | Group | Atom |
|---|---|---|
| The Samsung camera in the target library | `UserData` | `moov/udta/©xyz` |
| ExifTool's `-geotag` | `ItemList` | `moov/udta/meta/ilst/©xyz` |

`GeoTagRecipe` writes `UserData`, `Keys` and `ItemList`, which was confirmed against Google
Photos, Samsung Gallery and Windows Photos — all three recognise the result. See the
invariant in [CONTRIBUTING.md](../../CONTRIBUTING.md).

ISO-6709 conversion is handled by `ConvertISO6709` / `ConvInvISO6709`, so pass decimal
degrees. **Two values only**: `"lat lon alt"` is rejected with
`Error converting value ... (PrintConvInv)` and writes nothing.

## Offline reverse geocoding

`Geolocation.dat` (3.15 MB) ships inside the standard Windows ExifTool distribution, so
city, region, country and — usefully — `GeolocationTimeZone` resolve with no network access.
That last one is the only way the app can know a file's real timezone rather than assuming
the machine's.

Four things about the invocation, each measured against 13.59 after an assumption failed:

**The tags are in group `ExifTool`, not `Geolocation`.** So `-Geolocation:all` matches
nothing and returns silently with status 0 — the first attempt looked like the feature was
absent. Ask for the tags by name, or use `-ExifTool:all`.

**`-api Geolocation` enables it, with or without `=1`.** The value is optional here; it was
the group name above that was wrong, not the option.

**A coordinate can be resolved with no file at all**, which is what lets one class serve both
positions read from files and positions the app interpolated:

```
exiftool -api geolocation=-29.6883,-53.8083 -p "$GeolocationCity|$GeolocationCountry" -f
```

`-f` prints `-` for each tag with no value, which is what separates "no match" from "the
command failed". Note that when the file *does* carry GPS, the file's own position wins over
the one in the option — so the file-less form is the only one that answers the question
actually being asked.

**`-api GeolocMaxDist` is not optional.** The database always answers with the nearest city,
however far away that is:

| Coordinate | Answer | Distance |
|---|---|---|
| `-35.0,-25.0` (mid-Atlantic) | Edinburgh of the Seven Seas, Saint Helena | 1163 km |
| `-82.0,40.0` (Antarctica) | Puerto Williams, Chile | 4243 km |
| `999,999` (nonsense) | Puerto Williams, Chile | 2934 km |

With `-api GeolocMaxDist=100` those become `Warning: No suitable location in Geolocation
database` and `-` for every tag. `PlaceLookup` sets the cap and treats that warning as a
result rather than a failure — note it is *not* marked `[minor]`, so `ExifToolResult::ok` is
false for a perfectly correct "nowhere near anywhere" answer.

`-api GeolocMinPop` filters by population instead, which reaches past the cap: at
`GeolocMinPop=1000000` the same Santa Maria coordinate answers Porto Alegre, 252 km away.

**Cost.** Adding `-api Geolocation` to a per-file metadata read costs about 20% (600 files:
5.1 s → 6.2 s) and resolves the same town once per file. Resolving coordinates separately
with a cache keyed on the rounded position is cheaper for any batch shot in one place, which
is why `MetadataReader` does not ask for the tags at all.

## Descriptive tags, per kind

Measured by writing each tag to a real file of that kind and reading it back. A name that
does not exist is a warning with **no `[minor]` prefix**, so it fails the whole file.

| Field | Photo | Video |
|---|---|---|
| Copyright | `EXIF:Copyright`, `XMP-dc:Rights`, `IPTC:CopyrightNotice` | `UserData:`, `Keys:`, `ItemList:Copyright`, `XMP-dc:Rights` |
| Creator | `EXIF:Artist`, `XMP-dc:Creator`, `IPTC:By-line` | `UserData:`, `Keys:`, `ItemList:Artist`, `XMP-dc:Creator` |
| Caption | `EXIF:ImageDescription`, `XMP-dc:Description`, `IPTC:Caption-Abstract` | `UserData:`, `Keys:`, `ItemList:Description`, `XMP-dc:Description` |
| Keywords | `IPTC:Keywords`, `XMP-dc:Subject` | **`Keys:Keywords` only**, plus `XMP-dc:Subject` |

`UserData:Keywords` and `ItemList:Keywords` do not exist. Neither do `ItemList:Make`,
`ItemList:Model`, `UserData:Software`, `UserData:GPSLatitude`, `EXIF:BodySerialNumber` or
`EXIF:CameraOwnerName` — all six were written from memory during phase 7 and caught by the
test that writes them for real.

**List tags**: several assignments of the same tag *within one command* accumulate, while
the command as a whole replaces what the file held. So a set of keywords is written as one
`-XMP-dc:Subject=` per keyword, and no explicit clear is needed.

## Order of operations

ExifTool applies assignments in the order given:

```
-Copyright=kept -all=     ->  nothing survives
-all= -Copyright=kept     ->  the copyright is there
```

Deletions therefore come first in every command this app builds. `-all=` on a video removes
the Keys, UserData, ItemList and XMP metadata but **not** `QuickTime:CreateDate`: mvhd is
structure, not metadata.

## Formats

Read/write for JPEG, TIFF, HEIC, most raw formats, MP4, MOV, M4V, 3GP.
**Read-only** for MKV/WebM, AVI and WMV — the grid must show this as a badge rather than
letting a batch discover it midway.

*Last verified: 2026-09-02*
