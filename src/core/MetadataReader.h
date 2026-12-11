#pragma once

#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include "common/DateTime.h"
#include "core/CoreLibExport.h"
#include "core/MediaFile.h"
#include "geo/GeoPlace.h"
#include "geo/GeoPoint.h"

class ExifToolSession;
class PlaceLookup;

struct CORELIB_EXPORT MediaMetadata {
    ege::DateTime captureTime;
    std::string captureTimeSource;
    GeoPoint position;
    std::string cameraMake;
    std::string cameraModel;

    int imageWidth = 0;
    int imageHeight = 0;
    std::string lensModel;
    std::string focalLength;
    std::string aperture;
    std::string exposureTime;
    std::string iso;

    std::string copyright;
    std::string creator;
    std::string credit;
    std::string caption;
    std::vector<std::string> keywords;

    bool hasSidecar = false;
    std::string sidecarPath;
    std::string error;

    void applyTo(MediaFile& file) const;
};

// Reads capture time, camera, GPS, and descriptive tags through one persistent
// ExifToolSession, honoring MWG sidecar precedence.
class CORELIB_EXPORT MetadataReader {
public:
    MetadataReader();
    ~MetadataReader();

    MetadataReader(const MetadataReader&) = delete;
    MetadataReader& operator=(const MetadataReader&) = delete;

    bool start(const std::string& exifToolPath, std::string* error = nullptr);
    void stop();
    [[nodiscard]] bool isRunning() const;

    std::unordered_map<std::string, MediaMetadata> read(
        const std::vector<std::string>& paths,
        const std::unordered_map<std::string, std::string>& sidecars = {});

    std::unordered_map<std::string, GeoPlace> resolvePlaces(
        const std::vector<GeoPoint>& points);

    static int batchSize();
    static std::vector<std::string> tagsToRequest();

    static ege::DateTime parseDateTime(const std::string& value);
    static ege::DateTime pickCaptureTime(
        const std::unordered_map<std::string, std::string>& tags,
        MediaFile::Kind kind,
        std::string* sourceTag = nullptr);

private:
    PlaceLookup* placeLookup();

    std::unique_ptr<ExifToolSession> m_session;
    std::unique_ptr<PlaceLookup> m_placeLookup;
};
