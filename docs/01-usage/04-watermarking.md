# Watermarking JPEGs

The **Watermark** tool stamps visual text captions directly onto JPEG image pixels while preserving 100% of the image's original EXIF, IPTC, XMP, and MakerNotes metadata.

---

## 1. Why EXIF Preservation Matters

In typical image editors or basic image libraries, opening and saving a JPEG discards proprietary MakerNotes (lens profiles, focus point information, serial numbers, camera calibration curves) and can reset EXIF orientation tags.

EXIF GUI Editor solves this through a dedicated two-stage rendering and metadata pipeline:
1. The text watermark is rendered into the image bitmap with proportional scaling, opacity blending, and an anti-bleed drop shadow.
2. The image is saved temporarily with optimal JPEG quality (92%).
3. ExifTool copies all original metadata from the source file (`-tagsFromFile <original> -all:all`) and standardizes `-Orientation#=1`, ensuring pristine visual presentation and zero metadata loss.

---

## 2. Watermark Configuration

### Text Templates and Placeholders
You can enter arbitrary text and combine it with dynamic placeholders evaluated per photo:
- `{date}`: Formatted capture date (`YYYY-MM-DD`).
- `{time}`: Formatted capture time (`HH:MM:SS`).
- `{filename}`: File basename (without extension).
- `{artist}`: Photographer or creator name from metadata.
- `{copyright}`: Copyright notice from metadata.
- `{caption}`: Image caption or title.

*Example:* `© 2026 {artist} • {date}`

### Positioning
Choose where the text is placed on each photo:
- **Bottom-Right** (default)
- **Bottom-Left**
- **Top-Right**
- **Top-Left**
- **Center**

Safe margins are automatically maintained relative to the image dimensions.

### Appearance and Styling
- **Size:** Adjustable from 1% to 10% of the image's shortest dimension. Because scaling is calculated relative to resolution, the text appears identically proportioned on a 12 MP phone shot and a 60 MP mirrorless RAW-converted JPEG.
- **Opacity:** Variable alpha blending from 10% (subtle, translucent) to 100% (opaque).
- **Contrast Shadow:** When enabled, renders a high-contrast dark drop shadow / outline behind the text, ensuring text remains legible against pure white snow, vibrant skies, or busy backgrounds.
