# Getting Started with EXIF GUI Editor

**EXIF GUI Editor** is a fast, native Windows desktop application designed to inspect, edit, correct, and batch-process metadata across photos and videos. Powered by the authoritative [ExifTool](https://exiftool.org/) engine and built with modern WinUI 3 Fluent Design (Mica translucent backdrops, system theme integration), it combines professional-grade tag manipulation with an intuitive, non-destructive workflow.

---

## 1. Opening Photos and Videos

There are multiple convenient ways to load media into EXIF GUI Editor:

- **Drag and Drop:** Drag files or entire folders from Windows File Explorer directly onto the application window or empty drop zone.
- **Folder Picker:** Click **Open folder…** to scan an entire directory. All supported sub-folders are recursively scanned in the background.
- **File Picker:** Click **Open files…** to choose specific individual files.
- **File Explorer Context Menu:** You can pass files or folders directly on the command line, enabling Windows **"Open with…"** or **"Send to…"** integration.

### Supported File Formats
EXIF GUI Editor processes images and video containers supported by ExifTool:
- **Images:** JPEG (`.jpg`, `.jpeg`), HEIC (`.heic`), TIFF (`.tif`, `.tiff`), PNG (`.png`), RAW camera formats (Canon `.cr2`/`.cr3`, Nikon `.nef`, Sony `.arw`, Olympus `.orf`, Panasonic `.rw2`, Fujifilm `.raf`, Adobe DNG `.dng`).
- **Videos:** QuickTime MOV (`.mov`), MPEG-4 (`.mp4`, `.m4v`), 3GP (`.3gp`).

---

## 2. The Workspace Overview

The application layout is organized into four primary regions:

1. **Title Bar:** Features native Windows 11 Mica/Acrylic translucent integration, window controls, a quick theme toggle, and a **Settings** button (gear icon) to configure application appearance, language, and window backdrops.
2. **Filter Bar (Top):** A professional Lightroom-style filtering toolbar positioned directly beneath the title bar. Allows instantaneous filtering of loaded media by:
   - **Text search:** Instant search across filenames and extensions.
   - **Media type:** Toggle between all files, photos only, or videos only.
   - **Star rating:** Filter files by minimum star ratings (0 to 5 stars).
   - **Flags:** Filter by triage status (Flagged/Picks, Unflagged, Rejected).
   - **Date:** Quick-filter by specific year, month, or capture date ranges.
3. **Media Grid (Center):** Displays thumbnail tiles for loaded files. Each tile presents:
   - File thumbnail with fast asynchronous LRU-cached loading (including native Windows Media Foundation thumbnailing for video containers).
   - Filename and current capture date/time.
   - Status indicators: changes pending (`→`), GPS pin indicators, read-only or video badges, and validation error warnings.
   - Double-clicking or right-clicking allows opening the file in your default system viewer.
4. **Options Column (Right Sidebar):** Collapsible panels that configure operations:
   - **Output:** Where and how changes are committed.
   - **Date and time:** Adjust, set, or extract dates.
   - **Location:** GPS tracklogs, interpolation, or manual map pin.
   - **Rename:** Pattern-based renaming based on capture timestamps.
   - **Metadata:** Copyright, creator, credit, caption, keywords.
   - **Privacy:** Selective stripping of sensitive device or location data.
   - **Filters:** Isolate specific subsets of files by camera make/model, text, or date range.
   - **Watermark:** Burn visual text watermarks into JPEGs with complete EXIF preservation.

---

## 3. Output Configuration & Safety Guarantees

Before writing changes, select your desired export method in the **Output** panel:

### Option A: Rewrite originals in place
- Modifies files directly in their existing directories.
- To prevent data corruption during power loss or process interruptions, modifications are carried out safely using temporary shadow writes before swapping the files atomically.
- Includes disk space preflight checks to guarantee sufficient headroom for temporary copies.

### Option B: Save copies to a destination folder
- Exports updated media to a designated directory, leaving your original files completely untouched.
- Optionally, enable **"Delete original files after writing"** only if you wish to clean up sources after verification.

---

## 4. Committing Changes

Once your options are configured:
1. The **Export** button at the bottom of the Options Column illuminates when actions are pending.
2. Click **Write changes** / **Export**.
3. A confirmation dialog summarizes the number of files to be rewritten, space calculations, and warning notices.
4. An interactive progress modal tracks progress per file in real time. Processing can be cleanly cancelled at any moment without leaving corrupted state.
