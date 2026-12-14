#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "core/MediaFile.h"
#include "core/MetadataChange.h"
#include "core/PrivacyChange.h"
#include "imaging/WatermarkRenderer.h"
#include "ui/AppLibExport.h"

class FileGridModel;

namespace ege {

/// Cohesive controller handling IPTC/XMP metadata, privacy stripping, and watermark options.
class APPLIB_EXPORT MetadataPrivacyController {
public:
    using SelectedIdFn = std::function<uint64_t()>;
    using TargetsFn = std::function<const std::vector<uint64_t>&()>;
    using RecordFn = std::function<void(std::string desc, uint64_t mergeId, std::function<void()> apply)>;

    MetadataPrivacyController(FileGridModel& model,
                              SelectedIdFn selectedIdFn,
                              TargetsFn targetsFn,
                              RecordFn recordFn);

    void resetDraft();

    // --- Metadata ---
    [[nodiscard]] MetadataChange metadataChange() const;
    [[nodiscard]] bool metadataMixed() const;
    void loadMetadataFromFile(const MediaFile* file);
    void setCopyright(const std::string& text);
    void setCreator(const std::string& text);
    void setCredit(const std::string& text);
    void setCaption(const std::string& text);
    [[nodiscard]] std::string keywords() const;
    void setKeywords(const std::string& text);
    void setTimeZoneOffset(const std::string& tz);
    void setExifOrientation(int orientation);

    // --- Privacy ---
    [[nodiscard]] PrivacyChange privacyChange() const;
    [[nodiscard]] bool privacyMixed() const;
    void setStripAll(bool enabled);
    void setStripCameraIdentity(bool enabled);
    void setStripGps(bool enabled);
    void setKeepDatesWhenStripping(bool enabled);
    [[nodiscard]] std::string privacyWarning() const;

    // --- Watermark ---
    [[nodiscard]] WatermarkRenderer::Options watermarkOptions() const;
    [[nodiscard]] bool watermarkMixed() const;
    void setWatermarkEnabled(bool enabled);
    void setWatermarkText(const std::string& text);
    void setWatermarkPosition(int pos);
    void setWatermarkSizePercent(int size);
    void setWatermarkOpacity(double opacity);
    void setWatermarkDropShadow(bool shadow);

    [[nodiscard]] WatermarkRenderer::Options& draftWatermark() noexcept { return m_draftWatermark; }

private:
    void pushMetadataChange(const MetadataChange& metadata, std::string desc, uint64_t mergeId = 0);
    void pushPrivacyChange(const PrivacyChange& privacy, std::string desc);
    void pushWatermark(const WatermarkRenderer::Options& watermark, std::string desc, uint64_t mergeId = 0);

    FileGridModel& m_model;
    SelectedIdFn m_selectedIdFn;
    TargetsFn m_targetsFn;
    RecordFn m_recordFn;
    WatermarkRenderer::Options m_draftWatermark;
};

}  // namespace ege
