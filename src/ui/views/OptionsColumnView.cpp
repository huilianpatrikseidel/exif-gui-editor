#include "ui/views/OptionsColumnView.h"

#include "common/I18n.h"
#include "common/PlatformPaths.h"
#include "common/Utf8.h"
#include "core/FileFilter.h"
#include "ui/AppController.h"

#include <cmath>

namespace ege {

OptionsColumnView::OptionsColumnView(guik::ApplicationContext& app,
                                     guik::Widget* parent,
                                     AppController& controller,
                                     std::function<void()> onRequestOpenExport,
                                     std::function<void()> onRequestManagePresets)
    : m_app(app)
    , m_ctrl(controller)
    , m_onRequestOpenExport(std::move(onRequestOpenExport))
    , m_onRequestManagePresets(std::move(onRequestManagePresets)) {
    m_root = parent->emplaceChild<guik::Container>(&app);
    m_root->setVariant(guik::ContainerVariant::Surface);
    m_root->style().width = 348.0f;
    m_root->style().direction = guik::FlexDirection::Column;

    m_scroll = m_root->emplaceChild<guik::ScrollView>(&app);
    m_scroll->style().flex_grow = 1.0f;
    m_scroll->style().direction = guik::FlexDirection::Column;
    m_scroll->style().padding = guik::Insets::all(10.0f);
    m_scroll->style().gap = 8.0f;

    buildInspectorSection(m_scroll);
    buildDateSection(m_scroll);
    buildRenameSection(m_scroll);
    buildMetadataSection(m_scroll);
    buildPrivacySection(m_scroll);

    // Clean pinned footer (no duplicate "Open folder..." — that lives in File menu!)
    auto* footer = m_root->emplaceChild<guik::Container>(&app);
    footer->setVariant(guik::ContainerVariant::Elevated);
    footer->style().direction = guik::FlexDirection::Column;
    footer->style().padding = {10.0f, 12.0f, 12.0f, 12.0f};
    footer->style().gap = 8.0f;

    m_summaryLbl = footer->emplaceChild<guik::Label>("", &app);
    m_summaryLbl->setFontSize(12.0f);
    m_summaryLbl->setWordWrap(true);
    m_summaryLbl->setMuted(true);
    m_summaryLbl->style().height = 38.0f;

    m_reviewExportBtn = footer->emplaceChild<guik::Button>("", guik::ButtonVariant::Primary, &app);
    m_reviewExportBtn->onClick.connect([this]() {
        if (m_onRequestOpenExport) m_onRequestOpenExport();
    });

    refreshTexts();
}

void OptionsColumnView::buildInspectorSection(guik::Widget* host) {
    m_secInspector = host->emplaceChild<guik::CollapsibleSection>("", "", true, &m_app);
    auto* c = m_secInspector->content();
    c->style().gap = 4.0f;

    auto makeRow = [&](float fontSize, int weight, bool muted, guik::FontFamilyKind fam = guik::FontFamilyKind::UiSans) {
        auto* lbl = c->emplaceChild<guik::Label>("", &m_app);
        lbl->setFontSize(fontSize);
        lbl->setFontWeight(weight);
        lbl->setMuted(muted);
        lbl->setFontFamily(fam);
        lbl->style().height = 17.0f;
        return lbl;
    };

    m_inspFileLbl = makeRow(12.0f, 600, false);
    m_inspDateLbl = makeRow(11.5f, 400, true, guik::FontFamilyKind::DisplayMono);
    m_inspCameraLbl = makeRow(11.5f, 400, false);
    m_inspExposureLbl = makeRow(11.0f, 400, true, guik::FontFamilyKind::DisplayMono);
    m_inspGpsLbl = makeRow(11.5f, 400, true);
    m_inspMetaLbl = makeRow(11.0f, 400, true);
}

void OptionsColumnView::buildDateSection(guik::Widget* host) {
    m_secDate = host->emplaceChild<guik::CollapsibleSection>("", "", true, &m_app);
    auto* c = m_secDate->content();

    m_dateModeSeg = c->emplaceChild<guik::SegmentedButton>(&m_app);
    m_dateModeSeg->style().height = 30.0f;
    m_dateModeSeg->onSelectionChanged.connect([this](size_t idx) {
        if (m_syncing) return;
        m_ctrl.setDateMode(static_cast<DateChange::Mode>(idx));
    });

    // Shift subpane
    m_shiftPane = c->emplaceChild<guik::Widget>(&m_app);
    m_shiftPane->style().direction = guik::FlexDirection::Column;
    m_shiftPane->style().gap = 6.0f;
    auto pushShift = [this](double, double) {
        if (m_syncing) return;
        m_ctrl.setDateShift(
            static_cast<int>(std::round(m_shiftDays->value())),
            static_cast<int>(std::round(m_shiftHours->value())),
            static_cast<int>(std::round(m_shiftMins->value())),
            static_cast<int>(std::round(m_shiftSecs->value())));
    };
    auto* shiftRow1 = m_shiftPane->emplaceChild<guik::Widget>(&m_app);
    shiftRow1->style().direction = guik::FlexDirection::Row;
    shiftRow1->style().gap = 8.0f;
    m_shiftDays = shiftRow1->emplaceChild<guik::InputStepper>(&m_app);
    m_shiftDays->setRange(-36500.0, 36500.0, 1.0); m_shiftDays->setValue(0.0, false); m_shiftDays->setSuffix(" d");
    m_shiftDays->style().flex_grow = 1.0f;
    m_shiftDays->onValueChanged.connect(pushShift);
    m_shiftHours = shiftRow1->emplaceChild<guik::InputStepper>(&m_app);
    m_shiftHours->setRange(-2400.0, 2400.0, 1.0); m_shiftHours->setValue(0.0, false); m_shiftHours->setSuffix(" h");
    m_shiftHours->style().flex_grow = 1.0f;
    m_shiftHours->onValueChanged.connect(pushShift);

    auto* shiftRow2 = m_shiftPane->emplaceChild<guik::Widget>(&m_app);
    shiftRow2->style().direction = guik::FlexDirection::Row;
    shiftRow2->style().gap = 8.0f;
    m_shiftMins = shiftRow2->emplaceChild<guik::InputStepper>(&m_app);
    m_shiftMins->setRange(-14400.0, 14400.0, 1.0); m_shiftMins->setValue(0.0, false); m_shiftMins->setSuffix(" m");
    m_shiftMins->style().flex_grow = 1.0f;
    m_shiftMins->onValueChanged.connect(pushShift);
    m_shiftSecs = shiftRow2->emplaceChild<guik::InputStepper>(&m_app);
    m_shiftSecs->setRange(-86400.0, 86400.0, 1.0); m_shiftSecs->setValue(0.0, false); m_shiftSecs->setSuffix(" s");
    m_shiftSecs->style().flex_grow = 1.0f;
    m_shiftSecs->onValueChanged.connect(pushShift);

    // Absolute subpane
    m_absPane = c->emplaceChild<guik::Widget>(&m_app);
    m_absPane->style().direction = guik::FlexDirection::Column;
    m_absPane->style().gap = 6.0f;
    auto pushAbs = [this]() {
        if (m_syncing) return;
        const Date d(m_absCalendar->year(), m_absCalendar->month(), m_absCalendar->day());
        const Time t(static_cast<int>(std::round(m_absHour->value())),
                     static_cast<int>(std::round(m_absMin->value())),
                     static_cast<int>(std::round(m_absSec->value())));
        m_ctrl.setDateAbsolute(d, t,
                               m_chkApplyDate->checkState() == guik::CheckState::Checked,
                               m_chkApplyTime->checkState() == guik::CheckState::Checked);
    };
    m_chkApplyDate = m_absPane->emplaceChild<guik::Checkbox>("", &m_app);
    m_chkApplyDate->setCheckState(guik::CheckState::Checked, false);
    m_chkApplyDate->onValueChanged.connect([pushAbs](guik::CheckState) { pushAbs(); });

    m_absCalendar = m_absPane->emplaceChild<guik::CalendarPicker>(&m_app);
    m_absCalendar->style().height = 224.0f;
    m_absCalendar->onDateSelected.connect([pushAbs](int, int, int) { pushAbs(); });

    m_chkApplyTime = m_absPane->emplaceChild<guik::Checkbox>("", &m_app);
    m_chkApplyTime->setCheckState(guik::CheckState::Checked, false);
    m_chkApplyTime->onValueChanged.connect([pushAbs](guik::CheckState) { pushAbs(); });

    auto* timeRow = m_absPane->emplaceChild<guik::Widget>(&m_app);
    timeRow->style().direction = guik::FlexDirection::Row;
    timeRow->style().gap = 6.0f;
    m_absHour = timeRow->emplaceChild<guik::InputStepper>(&m_app);
    m_absHour->setRange(0.0, 23.0, 1.0); m_absHour->setValue(12.0, false); m_absHour->setSuffix(" h");
    m_absHour->style().flex_grow = 1.0f;
    m_absHour->onValueChanged.connect([pushAbs](double, double) { pushAbs(); });
    m_absMin = timeRow->emplaceChild<guik::InputStepper>(&m_app);
    m_absMin->setRange(0.0, 59.0, 1.0); m_absMin->setValue(0.0, false); m_absMin->setSuffix(" m");
    m_absMin->style().flex_grow = 1.0f;
    m_absMin->onValueChanged.connect([pushAbs](double, double) { pushAbs(); });
    m_absSec = timeRow->emplaceChild<guik::InputStepper>(&m_app);
    m_absSec->setRange(0.0, 59.0, 1.0); m_absSec->setValue(0.0, false); m_absSec->setSuffix(" s");
    m_absSec->style().flex_grow = 1.0f;
    m_absSec->onValueChanged.connect([pushAbs](double, double) { pushAbs(); });

    // FromFilename hint
    m_fromNameHint = c->emplaceChild<guik::Label>("", &m_app);
    m_fromNameHint->setFontSize(11.0f);
    m_fromNameHint->setMuted(true);
    m_fromNameHint->setWordWrap(true);
    m_fromNameHint->style().height = 42.0f;

    // Sequence increment & file timestamps
    m_incStepper = c->emplaceChild<guik::InputStepper>(&m_app);
    m_incStepper->setRange(-3600.0, 3600.0, 1.0);
    m_incStepper->setValue(0.0, false);
    m_incStepper->setSuffix(" s/file");
    m_incStepper->style().width = 168.0f;
    m_incStepper->onValueChanged.connect([this](double v, double) {
        if (!m_syncing) m_ctrl.setDateIncrementSeconds(static_cast<int>(std::round(v)));
    });

    m_chkSetMod = c->emplaceChild<guik::Checkbox>("", &m_app);
    m_chkSetMod->onValueChanged.connect([this](guik::CheckState st) {
        if (!m_syncing) {
            m_ctrl.setDateFileTimestamps(st == guik::CheckState::Checked,
                                         m_chkSetCreated->checkState() == guik::CheckState::Checked);
        }
    });
    m_chkSetCreated = c->emplaceChild<guik::Checkbox>("", &m_app);
    m_chkSetCreated->onValueChanged.connect([this](guik::CheckState st) {
        if (!m_syncing) {
            m_ctrl.setDateFileTimestamps(m_chkSetMod->checkState() == guik::CheckState::Checked,
                                         st == guik::CheckState::Checked);
        }
    });
}

void OptionsColumnView::buildRenameSection(guik::Widget* host) {
    m_secRename = host->emplaceChild<guik::CollapsibleSection>("", "", false, &m_app);
    auto* c = m_secRename->content();

    auto* presetRow = c->emplaceChild<guik::Widget>(&m_app);
    presetRow->style().direction = guik::FlexDirection::Row;
    presetRow->style().gap = 6.0f;

    m_presetDrop = presetRow->emplaceChild<guik::DropdownList>(&m_app);
    m_presetDrop->style().flex_grow = 1.0f;
    m_presetDrop->onSelectionChanged.connect([this](size_t idx, std::string_view) {
        if (m_syncing || idx >= m_presetMasks.size()) return;
        if (m_presetMasks[idx] == "__custom__") {
            if (m_ctrl.renameMask().empty()) {
                m_ctrl.setRenameMask(m_ctrl.defaultRenameMask());
            }
            return;
        }
        m_ctrl.setRenameMask(m_presetMasks[idx]);
    });

    m_managePresetsBtn = presetRow->emplaceChild<guik::Button>("", guik::ButtonVariant::Outline, &m_app);
    m_managePresetsBtn->setLeadingIcon("edit");
    m_managePresetsBtn->style().width = 94.0f;
    m_managePresetsBtn->onClick.connect([this]() {
        if (m_onRequestManagePresets) m_onRequestManagePresets();
    });

    m_renameMaskBox = c->emplaceChild<guik::Textbox>("", &m_app);
    m_renameMaskBox->setMonospace(true);
    m_renameMaskBox->setClearable(true);
    m_renameMaskBox->onValueChanged.connect([this](std::string_view t) {
        if (!m_syncing) m_ctrl.setRenameMask(std::string(t));
    });
    m_renameMaskBox->onClear.connect([this]() { m_ctrl.setRenameMask({}); });

    m_renameErrLbl = c->emplaceChild<guik::Label>("", &m_app);
    m_renameErrLbl->setFontSize(11.5f);
    m_renameErrLbl->setWordWrap(true);
    m_renameErrLbl->setVisible(false);

    m_renameTokensLbl = c->emplaceChild<guik::Label>("", &m_app);
    m_renameTokensLbl->setFontSize(11.0f);
    m_renameTokensLbl->setMuted(true);
    m_renameTokensLbl->setWordWrap(true);
    m_renameTokensLbl->style().height = 54.0f;
}

void OptionsColumnView::buildMetadataSection(guik::Widget* host) {
    m_secMeta = host->emplaceChild<guik::CollapsibleSection>("", "", false, &m_app);
    auto* c = m_secMeta->content();
    c->style().gap = 4.0f;

    m_loadMetaBtn = c->emplaceChild<guik::Button>("", guik::ButtonVariant::Secondary, &m_app);
    m_loadMetaBtn->style().height = 26.0f;
    m_loadMetaBtn->onClick.connect([this]() {
        m_ctrl.loadMetadataFromSelected();
    });

    auto makeField = [&](guik::Label*& outLbl, auto setter) {
        outLbl = c->emplaceChild<guik::Label>("", &m_app);
        outLbl->setFontSize(11.0f);
        outLbl->setFontWeight(500);
        outLbl->setMuted(true);
        outLbl->style().height = 15.0f;

        auto* tb = c->emplaceChild<guik::Textbox>("", &m_app);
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
}

void OptionsColumnView::buildPrivacySection(guik::Widget* host) {
    m_secPrivacy = host->emplaceChild<guik::CollapsibleSection>("", "", false, &m_app);
    auto* c = m_secPrivacy->content();

    m_chkStripAll = c->emplaceChild<guik::Checkbox>("", &m_app);
    m_chkStripAll->onValueChanged.connect([this](guik::CheckState st) {
        if (!m_syncing) m_ctrl.setStripAll(st == guik::CheckState::Checked);
    });
    m_chkKeepDates = c->emplaceChild<guik::Checkbox>("", &m_app);
    m_chkKeepDates->onValueChanged.connect([this](guik::CheckState st) {
        if (!m_syncing) m_ctrl.setKeepDatesWhenStripping(st == guik::CheckState::Checked);
    });
    m_chkStripCam = c->emplaceChild<guik::Checkbox>("", &m_app);
    m_chkStripCam->onValueChanged.connect([this](guik::CheckState st) {
        if (!m_syncing) m_ctrl.setStripCameraIdentity(st == guik::CheckState::Checked);
    });
    m_chkStripGps = c->emplaceChild<guik::Checkbox>("", &m_app);
    m_chkStripGps->onValueChanged.connect([this](guik::CheckState st) {
        if (!m_syncing) m_ctrl.setStripGps(st == guik::CheckState::Checked);
    });

    m_privacyWarnLbl = c->emplaceChild<guik::Label>("", &m_app);
    m_privacyWarnLbl->setFontSize(11.5f);
    m_privacyWarnLbl->setMuted(true);
    m_privacyWarnLbl->setWordWrap(true);
    m_privacyWarnLbl->style().height = 42.0f;
    m_privacyWarnLbl->setVisible(false);
}

void OptionsColumnView::rebuildPresetDropdown() {
    std::vector<std::string> names;
    m_presetMasks.clear();
    names.push_back(tr("RenameSection", "Off (keep original names)"));
    m_presetMasks.push_back("");

    for (const auto& p : m_ctrl.factoryRenamePresets()) {
        names.push_back(p.name);
        m_presetMasks.push_back(p.mask);
    }
    for (const auto& p : m_ctrl.userRenamePresets()) {
        names.push_back("★ " + p.name);
        m_presetMasks.push_back(p.mask);
    }
    names.push_back(tr("RenameSection", "Custom pattern"));
    m_presetMasks.push_back("__custom__");

    m_presetDrop->setOptions(std::move(names));
    const std::string cur = m_ctrl.renameMask();
    size_t match = 0;
    if (!cur.empty()) {
        match = m_presetMasks.size() - 1; // default to "Custom pattern" if non-empty and not in presets
        for (size_t i = 1; i + 1 < m_presetMasks.size(); ++i) {
            if (m_presetMasks[i] == cur) { match = i; break; }
        }
    }
    m_presetDrop->setSelectedIndex(match, false);
}

void OptionsColumnView::syncInspectorFromSelected() {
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
        return;
    }

    m_secInspector->setSubtitle(f->fileName());

    // 1. Filename + Dimensions + Size
    std::string fileInfo = f->fileName();
    if (f->imageWidth > 0 && f->imageHeight > 0) {
        fileInfo += "  ·  " + std::to_string(f->imageWidth) + "×" + std::to_string(f->imageHeight);
    }
    fileInfo += "  ·  " + formatDataSize(f->sizeBytes, 1);
    m_inspFileLbl->setText(fileInfo);

    // 2. Capture Date
    m_inspDateLbl->setVisible(true);
    if (f->captureTime.isValid()) {
        m_inspDateLbl->setText(tr("InspectorSection", "Date: ") + f->captureTime.toLongDisplayString());
    } else {
        m_inspDateLbl->setText(tr("InspectorSection", "Date: ") + tr("FileGridModel", "no date"));
    }

    // 3. Camera & Lens
    m_inspCameraLbl->setVisible(true);
    std::string cam = FileFilter::cameraOf(*f);
    if (!f->lensModel.empty()) {
        cam = cam.empty() ? f->lensModel : (cam + " · " + f->lensModel);
    }
    m_inspCameraLbl->setText(tr("InspectorSection", "Camera: ") + (cam.empty() ? "—" : cam));

    // 4. Exposure specs (Focal length · Aperture · Shutter · ISO)
    std::vector<std::string> specs;
    if (!f->focalLength.empty()) specs.push_back(f->focalLength);
    if (!f->aperture.empty()) specs.push_back("f/" + f->aperture);
    if (!f->exposureTime.empty()) specs.push_back(f->exposureTime + "s");
    if (!f->iso.empty()) specs.push_back("ISO " + f->iso);
    m_inspExposureLbl->setVisible(!specs.empty());
    if (!specs.empty()) {
        m_inspExposureLbl->setText(join(specs, "  ·  "));
    }

    // 5. GPS Coordinates + Place
    m_inspGpsLbl->setVisible(true);
    if (f->position.isValid()) {
        const std::string place = m_ctrl.selectedFilePlaceName();
        const std::string coords = f->position.toDisplayString();
        m_inspGpsLbl->setText("GPS: " + (place.empty() ? coords : (place + " (" + coords + ")")));
    } else {
        m_inspGpsLbl->setText("GPS: —");
    }

    // 6. Existing descriptive tags (Copyright / Creator / Caption / Keywords)
    std::vector<std::string> descTags;
    if (!f->copyright.empty()) descTags.push_back("© " + f->copyright);
    if (!f->creator.empty()) descTags.push_back(f->creator);
    if (!f->caption.empty()) descTags.push_back("\"" + f->caption + "\"");
    if (!f->keywords.empty()) descTags.push_back("[" + join(f->keywords, ", ") + "]");
    m_inspMetaLbl->setVisible(!descTags.empty());
    if (!descTags.empty()) {
        m_inspMetaLbl->setText(join(descTags, "  ·  "));
    }

    // Dynamic placeholders in Metadata section showing selected file's existing values when edit boxes are empty
    m_copyrightBox->setPlaceholder(!f->copyright.empty() ? f->copyright : tr("MetadataSection", "© 2026 Your Name"));
    m_creatorBox->setPlaceholder(!f->creator.empty() ? f->creator : tr("MetadataSection", "Creator / Photographer"));
    m_creditBox->setPlaceholder(!f->credit.empty() ? f->credit : tr("MetadataSection", "Credit"));
    m_captionBox->setPlaceholder(!f->caption.empty() ? f->caption : tr("MetadataSection", "Caption / Description"));
    const std::string kwJoined = join(f->keywords, ", ");
    m_keywordsBox->setPlaceholder(!kwJoined.empty() ? kwJoined : tr("MetadataSection", "Keywords (comma separated)"));
    const bool hasAnyExistingMeta = !f->copyright.empty() || !f->creator.empty() ||
                                    !f->credit.empty() || !f->caption.empty() || !f->keywords.empty();
    m_loadMetaBtn->setEnabled(hasAnyExistingMeta);
}

void OptionsColumnView::refreshTexts() {
    m_syncing = true;

    m_secInspector->setTitle(tr("OptionsColumn", "File details"));

    m_secDate->setTitle(tr("OptionsColumn", "Date & time"));
    m_dateModeSeg->setSegments({
        tr("DateSection", "Off"),
        tr("DateSection", "Adjust by"),
        tr("DateSection", "Set to"),
        tr("DateSection", "Filename"),
    });
    m_shiftDays->setSuffix(tr("DateSection", " d"));
    m_shiftHours->setSuffix(tr("DateSection", " h"));
    m_shiftMins->setSuffix(tr("DateSection", " m"));
    m_shiftSecs->setSuffix(tr("DateSection", " s"));
    m_absHour->setSuffix(tr("DateSection", " h"));
    m_absMin->setSuffix(tr("DateSection", " m"));
    m_absSec->setSuffix(tr("DateSection", " s"));
    m_incStepper->setSuffix(tr("DateSection", " s/file"));
    m_chkApplyDate->setLabel(tr("DateSection", "Date"));
    m_chkApplyTime->setLabel(tr("DateSection", "Time"));
    m_fromNameHint->setText(arg1(tr("DateSection", "Recognises: %1"),
                                 join(m_ctrl.knownFilenamePatterns(), ", ")));
    m_chkSetMod->setLabel(tr("DateSection", "Also set the file's modified date"));
    m_chkSetCreated->setLabel(tr("DateSection", "Also set the file's created date"));

    m_secRename->setTitle(tr("OptionsColumn", "Rename"));
    m_managePresetsBtn->setLabel(tr("RenameSection", "Presets"));
    m_renameMaskBox->setPlaceholder(m_ctrl.defaultRenameMask());
    m_renameTokensLbl->setText(join(m_ctrl.renameTokens(), "  ·  "));
    rebuildPresetDropdown();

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

    m_secPrivacy->setTitle(tr("OptionsColumn", "Privacy"));
    m_chkStripAll->setLabel(tr("PrivacySection", "Strip all metadata (-all=)"));
    m_chkKeepDates->setLabel(tr("PrivacySection", "Keep capture dates when stripping"));
    m_chkStripCam->setLabel(tr("PrivacySection", "Strip camera & lens identity"));
    m_chkStripGps->setLabel(tr("PrivacySection", "Strip GPS location"));

    m_reviewExportBtn->setLabel(tr("OptionsColumn", "Review & Export →"));

    m_syncing = false;
    syncFromController();
}

void OptionsColumnView::syncFromController() {
    m_syncing = true;

    // 0. Selected File Details (EXIF Inspector)
    syncInspectorFromSelected();

    // 1. Date
    const auto& dc = m_ctrl.dateChange();
    const bool dateModeActive = (dc.mode != DateChange::Mode::None);
    m_dateModeSeg->setSelectedIndex(static_cast<size_t>(dc.mode), false);
    m_shiftPane->setVisible(dc.mode == DateChange::Mode::Shift);
    m_absPane->setVisible(dc.mode == DateChange::Mode::Absolute);
    m_fromNameHint->setVisible(dc.mode == DateChange::Mode::FromFilename);
    m_incStepper->setVisible(dateModeActive);
    m_chkSetMod->setVisible(dateModeActive);
    m_chkSetCreated->setVisible(dateModeActive);
    m_chkSetMod->setCheckState(dc.setFileModified ? guik::CheckState::Checked : guik::CheckState::Unchecked, false);
    m_chkSetCreated->setCheckState(dc.setFileCreated ? guik::CheckState::Checked : guik::CheckState::Unchecked, false);
    if (dc.date.isValid()) {
        m_absCalendar->setYearMonthDay(dc.date.year, dc.date.month, dc.date.day, false);
    }
    m_secDate->setSubtitle(dc.isNoop() ? "" : tr("OptionsColumn", "Active"));

    // 2. Rename
    rebuildPresetDropdown();
    const bool renameOn = !m_ctrl.renameMask().empty();
    if (m_renameMaskBox->text() != m_ctrl.renameMask()) {
        m_renameMaskBox->setText(m_ctrl.renameMask(), false);
    }
    m_renameMaskBox->setVisible(renameOn);
    m_renameTokensLbl->setVisible(renameOn);
    const std::string rErr = renameOn ? m_ctrl.renameMaskError() : std::string{};
    m_renameErrLbl->setText(rErr);
    m_renameErrLbl->setVisible(!rErr.empty());
    m_secRename->setSubtitle(renameOn ? tr("OptionsColumn", "Active") : "");

    // 3. Metadata
    if (m_copyrightBox->text() != m_ctrl.copyright()) m_copyrightBox->setText(m_ctrl.copyright(), false);
    if (m_creatorBox->text() != m_ctrl.creator()) m_creatorBox->setText(m_ctrl.creator(), false);
    if (m_creditBox->text() != m_ctrl.credit()) m_creditBox->setText(m_ctrl.credit(), false);
    if (m_captionBox->text() != m_ctrl.caption()) m_captionBox->setText(m_ctrl.caption(), false);
    if (m_keywordsBox->text() != m_ctrl.keywords()) m_keywordsBox->setText(m_ctrl.keywords(), false);
    const bool metaActive = !m_ctrl.copyright().empty() || !m_ctrl.creator().empty() ||
                            !m_ctrl.credit().empty() || !m_ctrl.caption().empty() ||
                            !m_ctrl.keywords().empty();
    m_secMeta->setSubtitle(metaActive ? tr("OptionsColumn", "Active") : "");

    // 4. Privacy
    m_chkStripAll->setCheckState(m_ctrl.stripAll() ? guik::CheckState::Checked : guik::CheckState::Unchecked, false);
    m_chkKeepDates->setVisible(m_ctrl.stripAll());
    m_chkKeepDates->setCheckState(m_ctrl.keepDatesWhenStripping() ? guik::CheckState::Checked : guik::CheckState::Unchecked, false);
    m_chkStripCam->setCheckState(m_ctrl.stripCameraIdentity() ? guik::CheckState::Checked : guik::CheckState::Unchecked, false);
    m_chkStripGps->setCheckState(m_ctrl.stripGps() ? guik::CheckState::Checked : guik::CheckState::Unchecked, false);
    const std::string pWarn = m_ctrl.privacyWarning();
    m_privacyWarnLbl->setText(pWarn);
    m_privacyWarnLbl->setVisible(!pWarn.empty());
    const bool privActive = m_ctrl.stripAll() || m_ctrl.stripCameraIdentity() || m_ctrl.stripGps();
    m_secPrivacy->setSubtitle(privActive ? tr("OptionsColumn", "Active") : "");

    // Footer
    m_summaryLbl->setText(m_ctrl.summaryText());
    m_reviewExportBtn->setEnabled(m_ctrl.hasFiles());

    m_syncing = false;
}

}  // namespace ege
