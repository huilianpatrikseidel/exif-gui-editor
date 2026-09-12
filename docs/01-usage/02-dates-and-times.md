# Managing Dates and Times

Correcting wrong time zones, unsynchronized camera clocks, or missing timestamps is one of the primary workflows in EXIF GUI Editor.

The **Date and time** panel offers three flexible modes to update media timestamps:

---

## 1. Mode 1: Relative Adjustment ("Adjust by")

Ideal when your camera clock was set incorrectly, was in another time zone during travel, or drifted.

- **Controls:** Specify an offset in **Days**, **Hours**, **Minutes**, and **Seconds**.
- **Negative offsets:** Use negative numbers to shift backwards in time (e.g., subtracting 3 hours for time zone alignment).
- **Proportional shift:** Every file's existing timestamp is shifted by the exact same time duration, preserving relative intervals between shots.

---

## 2. Mode 2: Absolute Date ("Set to")

Ideal for scanned physical photos, old family albums, or files whose original metadata was lost.

- **Controls:** Pick an exact calendar date and hour/minute/second timestamp.
- **Sequence Increment ("Add per file"):**
  When multiple photos were taken during the same event, setting them to an identical second might cause sorting issues in media managers.
  - Enable **Add per file** and specify an increment (e.g., `+1 s` or `+5 s`).
  - The application sequences the files in the order they appear in the grid, spacing each subsequent photo evenly.

---

## 3. Mode 3: Read from Filename

Many smartphones, messaging apps (WhatsApp, Telegram), action cameras (GoPro), and dashcams name files with their capture dates (e.g., `IMG_20260912_143000.jpg` or `VID-2026-09-12-WA0001.mp4`).

- Select **Read from the filename**.
- The parser automatically detects common timestamp formats:
  - `YYYYMMDD_HHMMSS`
  - `YYYYMMDD-HHMMSS`
  - `YYYY-MM-DD HH.MM.SS`
  - `YYYYMMDD` / `YYYY-MM-DD` (date only)
  - 17-digit timestamps with millisecond precision
- The parsed date replaces the EXIF/QuickTime capture tags.

---

## 4. File System Synchronization Options

Standard digital photo viewers read internal EXIF tags, but Windows File Explorer and file managers also display operating system file timestamps:

- **Also set the file's modified date:** Synchronizes the NTFS/file system `Last Modified` timestamp with the new capture date.
- **Also set the file's created date:** Synchronizes the NTFS/file system `Creation Time` timestamp with the new capture date.

---

## 5. Video Container Time Zone Awareness

QuickTime and MP4 video containers store movie header timestamps (`mvhd`, `mdhd`) in UTC, while EXIF user data and XMP store local timestamps. EXIF GUI Editor manages this according to specifications (`-api QuickTimeUTC=1`), ensuring that video capture times remain aligned across Windows, macOS, and iOS devices without timezone jumping.
