#include "ui/MetadataPrivacyController.h"

#include <cmath>

#include "common/I18n.h"
#include "common/Utf8.h"
#include "ui/EditHistoryController.h"
#include "ui/FileEditState.h"
#include "ui/FileGridModel.h"

namespace ege {

namespace {

enum MetaMergeId : uint64_t {
    kMergeCopyright = 4,
    kMergeCreator   = 5,
    kMergeCredit    = 6,
    kMergeCaption   = 7,
    kMergeKeywords  = 8,
    kMergeTimeZone  = 9,
    kMergeWmText    = 10,
    kMergeWmSize    = 11,
    kMergeWmOpacity = 12,
};

}  // namespace

MetadataPrivacyController::MetadataPrivacyController(FileGridModel& model,
                                                     SelectedIdFn selectedIdFn,
                                                     TargetsFn targetsFn,
                                                     RecordFn recordFn)
    : m_model(model)
    , m_selectedIdFn(std::move(selectedIdFn))
    , m_targetsFn(std::move(targetsFn))
    , m_recordFn(std::move(recordFn)) {}

void MetadataPrivacyController::resetDraft() {
    m_draftWatermark = WatermarkRenderer::Options{};
}

// --- Metadata ---------------------------------------------------------------

MetadataChange MetadataPrivacyController::metadataChange() const {
    return inspectEditField(
        &m_model, m_selectedIdFn(), MetadataChange{},
        [](const FileEditState& s) { return s.metadata; },
        EditHistoryController::sameMetadata).first;
}

bool MetadataPrivacyController::metadataMixed() const {
    return inspectEditField(
        &m_model, m_selectedIdFn(), MetadataChange{},
        [](const FileEditState& s) { return s.metadata; },
        EditHistoryController::sameMetadata).second;
}

void MetadataPrivacyController::loadMetadataFromFile(const MediaFile* f) {
    if (!f) return;
    MetadataChange md = metadataChange();
    md.copyright = f->copyright;
    md.creator = f->creator;
    md.credit = f->credit;
    md.caption = f->caption;
    md.keywords = f->keywords;
    pushMetadataChange(md, tr("History", "Load metadata from file"));
}

void MetadataPrivacyController::setCopyright(const std::string& text) {
    MetadataChange md = metadataChange();
    if (!metadataMixed() && md.copyright == text) return;
    md.copyright = text;
    pushMetadataChange(md, tr("History", "Edit copyright"), kMergeCopyright);
}

void MetadataPrivacyController::setCreator(const std::string& text) {
    MetadataChange md = metadataChange();
    if (!metadataMixed() && md.creator == text) return;
    md.creator = text;
    pushMetadataChange(md, tr("History", "Edit creator"), kMergeCreator);
}

void MetadataPrivacyController::setCredit(const std::string& text) {
    MetadataChange md = metadataChange();
    if (!metadataMixed() && md.credit == text) return;
    md.credit = text;
    pushMetadataChange(md, tr("History", "Edit credit"), kMergeCredit);
}

void MetadataPrivacyController::setCaption(const std::string& text) {
    MetadataChange md = metadataChange();
    if (!metadataMixed() && md.caption == text) return;
    md.caption = text;
    pushMetadataChange(md, tr("History", "Edit caption"), kMergeCaption);
}

std::string MetadataPrivacyController::keywords() const {
    return join(metadataChange().keywords, ", ");
}

void MetadataPrivacyController::setKeywords(const std::string& text) {
    std::vector<std::string> parsed;
    for (const std::string& part : split(text, ',', true)) {
        const std::string trimmed = trim(part);
        if (!trimmed.empty()) parsed.push_back(trimmed);
    }
    MetadataChange md = metadataChange();
    if (!metadataMixed() && md.keywords == parsed) return;
    md.keywords = std::move(parsed);
    pushMetadataChange(md, tr("History", "Edit keywords"), kMergeKeywords);
}

void MetadataPrivacyController::setTimeZoneOffset(const std::string& tz) {
    const std::string trimmed = trim(tz);
    MetadataChange md = metadataChange();
    if (!metadataMixed() && md.timeZoneOffset == trimmed) return;
    md.timeZoneOffset = trimmed;
    pushMetadataChange(md, tr("History", "Set time zone offset"), kMergeTimeZone);
}

void MetadataPrivacyController::setExifOrientation(int orientation) {
    const int clamped = (orientation >= 1 && orientation <= 8) ? orientation : 0;
    MetadataChange md = metadataChange();
    if (!metadataMixed() && md.exifOrientation == clamped) return;
    md.exifOrientation = clamped;
    pushMetadataChange(md, tr("History", "Set EXIF orientation"));
}

void MetadataPrivacyController::pushMetadataChange(const MetadataChange& metadata,
                                                   std::string desc,
                                                   uint64_t mergeId) {
    const auto targets = m_targetsFn();
    m_recordFn(std::move(desc), mergeId, [this, metadata, targets]() {
        m_model.setMetadataChangeForTargets(metadata, targets);
    });
}

// --- Privacy ----------------------------------------------------------------

PrivacyChange MetadataPrivacyController::privacyChange() const {
    return inspectEditField(
        &m_model, m_selectedIdFn(), PrivacyChange{},
        [](const FileEditState& s) { return s.privacy; },
        EditHistoryController::samePrivacy).first;
}

bool MetadataPrivacyController::privacyMixed() const {
    return inspectEditField(
        &m_model, m_selectedIdFn(), PrivacyChange{},
        [](const FileEditState& s) { return s.privacy; },
        EditHistoryController::samePrivacy).second;
}

void MetadataPrivacyController::setStripAll(bool enabled) {
    PrivacyChange pr = privacyChange();
    if (!privacyMixed() && pr.stripAll == enabled) return;
    pr.stripAll = enabled;
    pushPrivacyChange(pr, tr("History", "Toggle strip all metadata"));
}

void MetadataPrivacyController::setStripCameraIdentity(bool enabled) {
    PrivacyChange pr = privacyChange();
    if (!privacyMixed() && pr.stripCameraIdentity == enabled) return;
    pr.stripCameraIdentity = enabled;
    pushPrivacyChange(pr, tr("History", "Toggle strip camera info"));
}

void MetadataPrivacyController::setStripGps(bool enabled) {
    PrivacyChange pr = privacyChange();
    if (!privacyMixed() && pr.stripGps == enabled) return;
    pr.stripGps = enabled;
    pushPrivacyChange(pr, tr("History", "Toggle strip GPS"));
}

void MetadataPrivacyController::setKeepDatesWhenStripping(bool enabled) {
    PrivacyChange pr = privacyChange();
    if (!privacyMixed() && pr.keepDates == enabled) return;
    pr.keepDates = enabled;
    pushPrivacyChange(pr, tr("History", "Toggle keep capture dates"));
}

std::string MetadataPrivacyController::privacyWarning() const {
    const PrivacyChange pr = privacyChange();
    if (!pr.stripAll) return {};
    if (!pr.keepDates) {
        return tr("AppController",
                  "Every date will be removed as well. Photos will no longer know "
                  "when they were taken.");
    }
    return tr("AppController",
              "A video keeps its QuickTime creation date either way - it is part "
              "of the file's structure, not metadata.");
}

void MetadataPrivacyController::pushPrivacyChange(const PrivacyChange& privacy, std::string desc) {
    const auto targets = m_targetsFn();
    m_recordFn(std::move(desc), 0, [this, privacy, targets]() {
        m_model.setPrivacyChangeForTargets(privacy, targets);
    });
}

// --- Watermark --------------------------------------------------------------

WatermarkRenderer::Options MetadataPrivacyController::watermarkOptions() const {
    return inspectEditField(
        &m_model, m_selectedIdFn(), m_draftWatermark,
        [](const FileEditState& s) { return s.watermark; },
        EditHistoryController::sameWatermark).first;
}

bool MetadataPrivacyController::watermarkMixed() const {
    return inspectEditField(
        &m_model, m_selectedIdFn(), m_draftWatermark,
        [](const FileEditState& s) { return s.watermark; },
        EditHistoryController::sameWatermark).second;
}

void MetadataPrivacyController::setWatermarkEnabled(bool enabled) {
    WatermarkRenderer::Options wm = watermarkOptions();
    if (!watermarkMixed() && wm.enabled == enabled) return;
    wm.enabled = enabled;
    pushWatermark(wm, tr("History", "Toggle watermark"));
}

void MetadataPrivacyController::setWatermarkText(const std::string& text) {
    WatermarkRenderer::Options wm = watermarkOptions();
    if (!watermarkMixed() && wm.text == text) return;
    wm.text = text;
    pushWatermark(wm, tr("History", "Edit watermark text"), kMergeWmText);
}

void MetadataPrivacyController::setWatermarkPosition(int pos) {
    WatermarkRenderer::Options wm = watermarkOptions();
    const auto p = static_cast<WatermarkRenderer::Position>(pos);
    if (!watermarkMixed() && wm.position == p) return;
    wm.position = p;
    pushWatermark(wm, tr("History", "Set watermark position"));
}

void MetadataPrivacyController::setWatermarkSizePercent(int size) {
    WatermarkRenderer::Options wm = watermarkOptions();
    if (!watermarkMixed() && wm.sizePercent == size) return;
    wm.sizePercent = size;
    pushWatermark(wm, tr("History", "Resize watermark"), kMergeWmSize);
}

void MetadataPrivacyController::setWatermarkOpacity(double opacity) {
    WatermarkRenderer::Options wm = watermarkOptions();
    if (!watermarkMixed() && std::abs(wm.opacity - opacity) < 1e-6) return;
    wm.opacity = opacity;
    pushWatermark(wm, tr("History", "Adjust watermark opacity"), kMergeWmOpacity);
}

void MetadataPrivacyController::setWatermarkDropShadow(bool shadow) {
    WatermarkRenderer::Options wm = watermarkOptions();
    if (!watermarkMixed() && wm.dropShadow == shadow) return;
    wm.dropShadow = shadow;
    pushWatermark(wm, tr("History", "Toggle watermark shadow"));
}

void MetadataPrivacyController::pushWatermark(const WatermarkRenderer::Options& watermark,
                                              std::string desc,
                                              uint64_t mergeId) {
    const auto targets = m_targetsFn();
    m_recordFn(std::move(desc), mergeId, [this, watermark, targets]() {
        m_draftWatermark = watermark;
        m_model.setWatermarkOptionsForTargets(watermark, targets);
    });
}

}  // namespace ege
