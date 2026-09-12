# Privacy and Metadata Editing

Photos and videos recorded on modern devices often contain sensitive personal information: exact residential GPS coordinates, camera serial numbers that link disparate online accounts to the same physical owner, or embedded thumbnail histories.

EXIF GUI Editor provides granular tools to both add professional authorship information and strip privacy-compromising tags.

---

## 1. Professional Metadata Authoring

The **Metadata** section allows authoring standard IPTC Core and XMP fields recognized across photo management systems (Lightroom, Adobe Bridge, Apple Photos):

- **Copyright:** Legal copyright declaration (e.g., `© 2026 Author Name`).
- **Creator / Artist:** Full name of photographer or studio.
- **Credit:** Sponsoring agency, publication, or distributor.
- **Caption / Description:** Contextual explanation or narrative of the shot.
- **Keywords:** Comma-separated descriptors for tagging and asset search (e.g., `nature, landscape, mountains`).

> **Note on Blank Fields:** An empty field leaves that tag unchanged on the target files. To actively remove existing metadata, use the **Privacy** section.

---

## 2. Privacy Cleaning & Sanitization

The **Privacy** panel provides one-click sanitization profiles:

### A. Remove GPS location
- Strips GPS latitude, longitude, altitude, speed, track direction, and positioning accuracy tags.
- Removes secondary XMP geolocation fields.
- On video files (QuickTime `.mov` and `.mp4`), cleans all three QuickTime location atoms:
  - `UserData:GPSCoordinates`
  - `ItemList:GPSCoordinates`
  - `Keys:GPSCoordinates`

### B. Remove camera identification
- Strips camera make, model, lens model, firmware versions, and hardware serial numbers.
- Prevents tracking physical gear across anonymous image uploads.

### C. Remove all metadata (Clean Slate)
- Wipes all EXIF, IPTC, XMP, and MakerNote tags from the file.
- **Optional: "Keep capture dates":**
  When cleaning all metadata, users often still want their photos to appear in correct chronological order in timelines. Enabling this option strips all metadata, then restores the original capture date into the clean file.

---

## 3. Renaming Files by Date

The **Rename** section renames files based on their capture timestamp:

- Choose from preset templates or construct custom patterns using ExifTool date and sequence tokens:
  - `%Y`: 4-digit year (e.g. `2026`)
  - `%y`: 2-digit year (e.g. `26`)
  - `%m`: Month (`01`–`12`)
  - `%d`: Day (`01`–`31`)
  - `%H`: Hour (`00`–`23`)
  - `%M`: Minute (`00`–`59`)
  - `%S`: Second (`00`–`59`)
  - `%%f`: Original filename
  - `%%e`: Extension
  - `%%-c`: Numerical copy index (e.g., `-1`, `-2`) to prevent name collisions
- Real-time preview confirms the resulting filename before writing.
