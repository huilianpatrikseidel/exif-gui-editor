#include "ui/views/options/FileInspectorSection.h"

#include <optional>
#include <vector>

#include "common/I18n.h"
#include "common/Utf8.h"
#include "core/FileFilter.h"
#include "ui/AppController.h"
#include "ui/FileGridModel.h"

namespace ege {

FileInspectorSection::FileInspectorSection(guik::ApplicationContext& app,
                                           guik::Widget* host,
                                           AppController& controller)
    : m_ctrl(controller) {
    m_secInspector = host->emplaceChild<guik::CollapsibleSection>("", "", true, &app);
    auto* c = m_secInspector->content();
    c->style().gap = 4.0f;

    auto makeRow = [&](guik::TextRole role, bool muted,
                       guik::FontFamilyKind fam = guik::FontFamilyKind::UiSans,
                       std::optional<int> weight = std::nullopt) {
        auto* lbl = c->emplaceChild<guik::Label>("", &app);
        lbl->setRole(role);
        if (weight.has_value()) lbl->setFontWeight(*weight);
        lbl->setMuted(muted);
        if (fam != guik::FontFamilyKind::UiSans) lbl->setFontFamily(fam);
        lbl->style().height = 18.0f;
        return lbl;
    };

    m_inspFileLbl = makeRow(guik::TextRole::FieldLabel, false, guik::FontFamilyKind::UiSans, 600);
    m_inspDateLbl = makeRow(guik::TextRole::Body, true, guik::FontFamilyKind::DisplayMono);
    m_inspCameraLbl = makeRow(guik::TextRole::Body, false);
    m_inspExposureLbl = makeRow(guik::TextRole::Body, true, guik::FontFamilyKind::DisplayMono);
    m_inspGpsLbl = makeRow(guik::TextRole::Body, true);
    m_inspMetaLbl = makeRow(guik::TextRole::Body, true);

    m_copyLbl = c->emplaceChild<guik::Label>("", &app);
    m_copyLbl->setRole(guik::TextRole::FieldLabel);
    m_copyLbl->setMuted(true);
    m_copyLbl->style().height = 17.0f;

    m_copyRow = c->emplaceChild<guik::Widget>(&app);
    m_copyRow->style().direction = guik::FlexDirection::Row;
    m_copyRow->style().gap = 6.0f;
    m_copyRow->style().height = 26.0f;

    auto makeCopyBtn = [&](bool d, bool g, bool m) {
        auto* btn = m_copyRow->emplaceChild<guik::Button>("", guik::ButtonVariant::Outline, &app);
        btn->style().flex_grow = 1.0f;
        btn->style().height = 26.0f;
        btn->onClick.connect([this, d, g, m]() {
            const uint64_t srcId = (m_ctrl.selectedFileId() != 0)
                ? m_ctrl.selectedFileId()
                : (m_ctrl.fileModel() && m_ctrl.fileModel()->visibleRowCount() > 0
                       ? m_ctrl.fileModel()->tileAtVisibleRow(0).id
                       : 0);
            if (srcId != 0) {
                m_ctrl.copyAttributesFromFile(srcId, d, g, m);
            }
        });
        return btn;
    };
    m_copyDateBtn = makeCopyBtn(true, false, false);
    m_copyGpsBtn = makeCopyBtn(false, true, false);
    m_copyMetaBtn = makeCopyBtn(false, false, true);
}

void FileInspectorSection::refreshTexts() {
    m_secInspector->setTitle(tr("OptionsColumn", "File details"));
    m_copyLbl->setText(tr("InspectorSection", "Copy attributes to other targets:"));
    m_copyDateBtn->setLabel(tr("InspectorSection", "Date"));
    m_copyGpsBtn->setLabel(tr("InspectorSection", "GPS"));
    m_copyMetaBtn->setLabel(tr("InspectorSection", "Meta"));
}

void FileInspectorSection::syncFromController() {
    if (!m_secInspector) return;
    const MediaFile* f = m_ctrl.selectedFile();
    if (!f) {
        m_secInspector->setSubtitle("");
        m_inspFileLbl->setText(tr("AppController", "No files loaded."));
        m_inspDateLbl->setVisible(false);
        m_inspCameraLbl->setVisible(false);
        m_inspExposureLbl->setVisible(false);
        m_inspGpsLbl->setVisible(false);
        m_inspMetaLbl->setVisible(false);
        m_copyLbl->setVisible(false);
        m_copyRow->setVisible(false);
        return;
    }

    m_secInspector->setSubtitle(
        m_ctrl.selectedFileCount() == 0
            ? tr("OptionsColumn", "All visible")
            : (m_ctrl.selectedFileCount() > 1
                   ? trn("AppController", "%n selected", static_cast<int>(m_ctrl.selectedFileCount()))
                   : f->fileName()));

    std::string fileInfo = f->fileName();
    if (f->imageWidth > 0 && f->imageHeight > 0) {
        fileInfo += "  ·  " + std::to_string(f->imageWidth) + "×" + std::to_string(f->imageHeight);
    }
    fileInfo += "  ·  " + formatDataSize(f->sizeBytes, 1);
    m_inspFileLbl->setText(fileInfo);

    m_inspDateLbl->setVisible(true);
    if (f->captureTime.isValid()) {
        m_inspDateLbl->setText(tr("InspectorSection", "Date: ") + f->captureTime.toLongDisplayString());
    } else {
        m_inspDateLbl->setText(tr("InspectorSection", "Date: ") + tr("FileGridModel", "no date"));
    }

    m_inspCameraLbl->setVisible(true);
    std::string cam = FileFilter::cameraOf(*f);
    if (!f->lensModel.empty()) {
        cam = cam.empty() ? f->lensModel : (cam + " · " + f->lensModel);
    }
    m_inspCameraLbl->setText(tr("InspectorSection", "Camera: ") + (cam.empty() ? "—" : cam));

    std::vector<std::string> specs;
    if (!f->focalLength.empty()) specs.push_back(f->focalLength);
    if (!f->aperture.empty()) specs.push_back("f/" + f->aperture);
    if (!f->exposureTime.empty()) specs.push_back(f->exposureTime + "s");
    if (!f->iso.empty()) specs.push_back("ISO " + f->iso);
    m_inspExposureLbl->setVisible(!specs.empty());
    if (!specs.empty()) {
        m_inspExposureLbl->setText(join(specs, "  ·  "));
    }

    m_inspGpsLbl->setVisible(true);
    if (f->position.isValid()) {
        const std::string place = m_ctrl.selectedFilePlaceName();
        const std::string coords = f->position.toDisplayString();
        m_inspGpsLbl->setText("GPS: " + (place.empty() ? coords : (place + " (" + coords + ")")));
    } else {
        m_inspGpsLbl->setText("GPS: —");
    }

    std::vector<std::string> descTags;
    if (!f->copyright.empty()) descTags.push_back("© " + f->copyright);
    if (!f->creator.empty()) descTags.push_back(f->creator);
    if (!f->caption.empty()) descTags.push_back("\"" + f->caption + "\"");
    if (!f->keywords.empty()) descTags.push_back("[" + join(f->keywords, ", ") + "]");
    m_inspMetaLbl->setVisible(!descTags.empty());
    if (!descTags.empty()) {
        m_inspMetaLbl->setText(join(descTags, "  ·  "));
    }

    const bool hasAnyExistingMeta = !f->copyright.empty() || !f->creator.empty() ||
                                    !f->credit.empty() || !f->caption.empty() || !f->keywords.empty();
    const bool canCopyToOthers = (m_ctrl.selectedFileCount() != 1) &&
                                 (m_ctrl.fileModel() && m_ctrl.fileModel()->visibleRowCount() > 1);
    m_copyLbl->setVisible(canCopyToOthers);
    m_copyRow->setVisible(canCopyToOthers);
    if (canCopyToOthers) {
        const uint64_t srcId = (m_ctrl.selectedFileId() != 0)
            ? m_ctrl.selectedFileId()
            : (m_ctrl.fileModel() && m_ctrl.fileModel()->visibleRowCount() > 0
                   ? m_ctrl.fileModel()->tileAtVisibleRow(0).id
                   : 0);
        const auto* st = (srcId != 0) ? m_ctrl.editStateForId(srcId) : nullptr;
        const bool hasEffDate = f->captureTime.isValid() ||
            (st && st->date.mode == DateChange::Mode::Absolute && st->date.date.isValid());
        const bool hasEffGps = f->position.isValid() ||
            (srcId != 0 && m_ctrl.fileModel() && m_ctrl.fileModel()->effectivePositionForId(srcId).has_value());
        const bool hasEffMeta = hasAnyExistingMeta || (st && !st->metadata.isNoop());
        m_copyDateBtn->setEnabled(hasEffDate);
        m_copyGpsBtn->setEnabled(hasEffGps);
        m_copyMetaBtn->setEnabled(hasEffMeta);
    }
}

}  // namespace ege
