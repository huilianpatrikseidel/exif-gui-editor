# Location and Geotagging

EXIF GUI Editor provides three methods for assigning GPS coordinates (latitude, longitude, altitude) to your photos and videos, plus reverse-geocoded place names without relying on external cloud APIs.

---

## 1. Method 1: GPS Track Logs (GPX, KML, TCX)

If you recorded your journey with a dedicated GPS tracker, handheld navigation device, fitness watch, or smartphone tracking app, you can correlate your track points with your photos:

1. In the **Location** section, select **From GPS track log**.
2. Click **Choose a track log** and select your file (`.gpx`, `.kml`, `.tcx`, etc.).
3. **Threshold settings:**
   - **Max time between photo and track:** Sets the tolerance window (default: 15 minutes). If a photo was taken beyond this window, it will not be falsely tagged.
   - **Allow extrapolation beyond track ends:** Optionally interpolates coordinates when photos were taken shortly before the log started or after it stopped.
4. Each photo’s timestamp is matched against the track log. Coordinates are linearly interpolated between the closest two track fixes.

---

## 2. Method 2: Interpolate from Neighbouring Files

When you have a mixed batch where only some photos possess GPS tags (e.g., photos from a smartphone mixed with photos from a DSLR camera):

1. Select **Interpolate from neighbouring files**.
2. The algorithm identifies files with existing GPS data as anchor points.
3. For any photo without GPS located temporally between two anchors, the app computes its position based on the relative time elapsed between those anchors.
4. Photos that already carry a GPS location are left untouched.

---

## 3. Method 3: Pin a Position on the Map

When you know where photos were taken (e.g., a specific landmark, park, or venue):

1. Select **Placed manually / Pin a position on the map**.
2. Open the built-in map panel by clicking **Show map**.
3. Click anywhere on the map to place a pin marker.
4. All photos in the batch without existing coordinates will receive that exact coordinate. Files that already carry a position are preserved.

---

## 4. Offline Reverse Geocoding & Privacy

When GPS coordinates are assigned, EXIF GUI Editor can show the nearest city and administrative region directly inside the media grid:

- **100% Offline:** Reverse lookups query the offline SQLite GeoNames database bundled with ExifTool.
- **Zero Network Traffic:** No requests are dispatched across the internet, ensuring your travel locations remain private.
- **Display Only:** City names are shown in the grid for user clarity and verification; they are not injected into the image files unless explicitly typed into IPTC caption/credit fields.
