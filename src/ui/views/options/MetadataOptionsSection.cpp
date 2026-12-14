#include "ui/views/options/MetadataOptionsSection.h"

#include <algorithm>

#include "common/I18n.h"
#include "common/Utf8.h"
#include "core/MediaFile.h"
#include "ui/AppController.h"

namespace ege {

MetadataOptionsSection::MetadataOptionsSection(guik::ApplicationContext& app,
                                               guik::Widget* host,
                                               AppController& controller)
    : m_ctrl(controller) {
    m_secMeta = host->emplaceChild<guik::CollapsibleSection>("", "", false, &app);
    auto* c = m_secMeta->content();
    c->style().gap = 4.0f;

    m_loadMetaBtn = c->emplaceChild<guik::Button>("", guik::ButtonVariant::Secondary, &app);
    m_loadMetaBtn->style().height = 26.0f;
    m_loadMetaBtn->onClick.connect([this]() {
        m_ctrl.loadMetadataFromSelected();
    });

    auto makeField = [&](guik::Label*& outLbl, auto setter) {
        outLbl = c->emplaceChild<guik::Label>("", &app);
        outLbl->setRole(guik::TextRole::FieldLabel);
        outLbl->setMuted(true);
        outLbl->style().height = 17.0f;

        auto* tb = c->emplaceChild<guik::Textbox>("", &app);
        tb->setClearable(true);
        tb->onValueChanged.connect([this, setter](std::string_view t) {
            if (!m_syncing) (m_ctrl.*setter)(std::string(t));
        });
        tb->onClear.connect([this, setter]() { (m_ctrl.*setter)({}); });
        return tb;
    };

    m_copyrightBox = makeField(m_copyrightLbl, &AppController::setCopyright);
    m_creatorBox = makeField(m_creatorLbl, &AppController::setCreator);
    m_creditBox = makeField(m_creditLbl, &AppController::setCredit);
    m_captionBox = makeField(m_captionLbl, &AppController::setCaption);
    m_keywordsBox = makeField(m_keywordsLbl, &AppController::setKeywords);

    m_tzLbl = c->emplaceChild<guik::Label>("", &app);
    m_tzLbl->setRole(guik::TextRole::FieldLabel);
    m_tzLbl->setMuted(true);
    m_tzLbl->style().height = 17.0f;
    m_tzBox = c->emplaceChild<guik::Textbox>("", &app);
    m_tzBox->setMonospace(true);
    m_tzBox->setClearable(true);
    m_tzBox->onValueChanged.connect([this](std::string_view t) {
        if (!m_syncing) m_ctrl.setTimeZoneOffset(std::string(t));
    });
    m_tzBox->onClear.connect([this]() { m_ctrl.setTimeZoneOffset({}); });

    m_orientationLbl = c->emplaceChild<guik::Label>("", &app);
    m_orientationLbl->setRole(guik::TextRole::FieldLabel);
    m_orientationLbl->setMuted(true);
    m_orientationLbl->style().height = 17.0f;
    m_orientationDrop = c->emplaceChild<guik::DropdownList>(&app);
    m_orientationDrop->style().height = 30.0f;
    m_orientationDrop->onSelectionChanged.connect([this](size_t idx, std::string_view) {
        if (!m_syncing) m_ctrl.setExifOrientation(static_cast<int>(idx));
    });
}

void MetadataOptionsSection::refreshTexts() {
    m_syncing = true;
    m_secMeta->setTitle(tr("OptionsColumn", "Metadata"));
    m_loadMetaBtn->setLabel(tr("MetadataSection", "Load from selected"));
    m_copyrightLbl->setText(tr("MetadataSection", "Copyright"));
    m_creatorLbl->setText(tr("MetadataSection", "Creator"));
    m_creditLbl->setText(tr("MetadataSection", "Credit"));
    m_captionLbl->setText(tr("MetadataSection", "Caption"));
    m_keywordsLbl->setText(tr("MetadataSection", "Keywords"));
    m_copyrightBox->setPlaceholder(tr("MetadataSection", "© 2026 Your Name"));
    m_creatorBox->setPlaceholder(tr("MetadataSection", "Creator / Photographer"));
    m_creditBox->setPlaceholder(tr("MetadataSection", "Credit"));
    m_captionBox->setPlaceholder(tr("MetadataSection", "Caption / Description"));
    m_keywordsBox->setPlaceholder(tr("MetadataSection", "Keywords (comma separated)"));
    m_tzLbl->setText(tr("MetadataSection", "Time zone offset"));
    m_tzBox->setPlaceholder(tr("MetadataSection", "e.g. -03:00 or +02:00"));
    m_orientationLbl->setText(tr("MetadataSection", "EXIF Orientation"));
    m_orientationDrop->setOptions({
        tr("MetadataSection", "Keep original"),
        tr("MetadataSection", "1 — Normal (0°)"),
        tr("MetadataSection", "2 — Mirror horizontal"),
        tr("MetadataSection", "3 — Rotate 180°"),
        tr("MetadataSection", "4 — Mirror vertical"),
        tr("MetadataSection", "5 — Mirror horizontal & 270°"),
        tr("MetadataSection", "6 — Rotate 90° CW"),
        tr("MetadataSection", "7 — Mirror horizontal & 90°"),
        tr("MetadataSection", "8 — Rotate 270° CW"),
    });
    m_syncing = false;
}

void MetadataOptionsSection::syncFromController() {
    m_syncing = true;
    if (const MediaFile* f = m_ctrl.selectedFile()) {
        m_copyrightBox->setPlaceholder(!f->copyright.empty() ? f->copyright : tr("MetadataSection", "© 2026 Your Name"));
        m_creatorBox->setPlaceholder(!f->creator.empty() ? f->creator : tr("MetadataSection", "Creator / Photographer"));
        m_creditBox->setPlaceholder(!f->credit.empty() ? f->credit : tr("MetadataSection", "Credit"));
        m_captionBox->setPlaceholder(!f->caption.empty() ? f->caption : tr("MetadataSection", "Caption / Description"));
        const std::string kwJoined = join(f->keywords, ", ");
        m_keywordsBox->setPlaceholder(!kwJoined.empty() ? kwJoined : tr("MetadataSection", "Keywords (comma separated)"));
        const bool hasAnyExistingMeta = !f->copyright.empty() || !f->creator.empty() ||
                                        !f->credit.empty() || !f->caption.empty() || !f->keywords.empty();
        m_loadMetaBtn->setEnabled(hasAnyExistingMeta);
    } else {
        m_loadMetaBtn->setEnabled(false);
    }

    if (m_copyrightBox->text() != m_ctrl.copyright()) m_copyrightBox->setText(m_ctrl.copyright(), false);
    if (m_creatorBox->text() != m_ctrl.creator()) m_creatorBox->setText(m_ctrl.creator(), false);
    if (m_creditBox->text() != m_ctrl.credit()) m_creditBox->setText(m_ctrl.credit(), false);
    if (m_captionBox->text() != m_ctrl.caption()) m_captionBox->setText(m_ctrl.caption(), false);
    if (m_keywordsBox->text() != m_ctrl.keywords()) m_keywordsBox->setText(m_ctrl.keywords(), false);
    if (m_tzBox->text() != m_ctrl.timeZoneOffset()) m_tzBox->setText(m_ctrl.timeZoneOffset(), false);
    m_orientationDrop->setSelectedIndex(static_cast<size_t>(std::clamp(m_ctrl.exifOrientation(), 0, 8)), false);
    const bool metaActive = !m_ctrl.copyright().empty() || !m_ctrl.creator().empty() ||
                            !m_ctrl.credit().empty() || !m_ctrl.caption().empty() ||
                            !m_ctrl.keywords().empty() || !m_ctrl.timeZoneOffset().empty() ||
                            m_ctrl.exifOrientation() > 0;
    m_secMeta->setSubtitle(
        m_ctrl.metadataMixed()
            ? tr("OptionsColumn", "Mixed")
            : (metaActive ? tr("OptionsColumn", "Active") : ""));
    m_syncing = false;
}

}  // namespace ege
