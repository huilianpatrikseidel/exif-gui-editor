#include <catch2/catch_all.hpp>

#include "common/PlatformPaths.h"
#include "common/Utf8.h"
#include "core/AppSettings.h"
#include "exiftool/ExifToolSession.h"
#include "ui/AppController.h"
#include "ui/FileGridModel.h"
#include "ui/UiDispatcher.h"
#include "test_helpers.h"

TEST_CASE("AppController filters hide tiles AND exclude them from buildBatch (invariant #9)", "[controller][integration]") {
    const std::string exe = ege_test::exifToolForTests();
    if (exe.empty()) SKIP("ExifTool binary not available");

    ege_test::TempDir cfgDir;
    ege::setAppLocalDataDirOverride(cfgDir.path);
    AppSettings::instance().reload();
    AppSettings::instance().setExifToolPath(exe);

    ege_test::TempDir mediaDir;
    const std::string p1 = mediaDir.filePath("alpha.jpg");
    const std::string p2 = mediaDir.filePath("beta.mp4");
    REQUIRE(ege_test::writeBlankJpeg(p1));
    REQUIRE(ege_test::writeMinimalMp4(p2));

    ege::ManualUiDispatcher disp;
    AppController ctrl(&disp);
    ctrl.openPaths({mediaDir.path});

    REQUIRE(disp.waitUntil([&]() {
        return ctrl.fileModel()->rowCount() == 2 && !ctrl.loading();
    }, 15000));

    ctrl.setCopyright("Studio Test");
    CHECK(ctrl.fileModel()->visibleRowCount() == 2);
    CHECK(ctrl.fileModel()->plannedChangeCount() == 2);
    // [ID-14]: When only Metadata is active (Date & Rename Off), secondaryChanged must be false!
    CHECK(ctrl.fileModel()->tileAtVisibleRow(0).willChange);
    CHECK_FALSE(ctrl.fileModel()->tileAtVisibleRow(0).secondaryChanged);

    // Filter to PhotosOnly -> hides beta.mp4 from both visibleRows AND buildBatch!
    ctrl.setFilterKinds(static_cast<int>(FileFilter::Kinds::PhotosOnly));
    CHECK(ctrl.fileModel()->visibleRowCount() == 1);
    CHECK(ctrl.fileModel()->plannedChangeCount() == 1);
    const auto batch = ctrl.fileModel()->buildBatch({});
    REQUIRE(batch.size() == 1);
    CHECK(batch[0].path == p1);

    // Export alpha.jpg end-to-end and verify repeat-export warning triggers ONLY on relative shift!
    bool exportDone = false;
    bool hadFailures = true;
    ctrl.onExportFinished.connect([&](const std::string&, bool fail) {
        exportDone = true;
        hadFailures = fail;
    });

    ctrl.setDateMode(DateChange::Mode::Shift);
    ctrl.setDateShift(0, 1, 0, 0);
    ctrl.startExport();
    REQUIRE(disp.waitUntil([&]() { return exportDone && !ctrl.loading(); }, 20000));
    CHECK_FALSE(hadFailures);

    // Relative shift after already writing once -> confirmation MUST carry repeat warning
    const std::string relConfirm = ctrl.exportConfirmation();
    CHECK(relConfirm.find("relative") != std::string::npos);

    // Absolute mode -> NO repeat warning!
    ctrl.setDateMode(DateChange::Mode::Absolute);
    ctrl.setDateAbsolute(ege::Date(2026, 11, 21), ege::Time(15, 0, 0), true, true);
    const std::string absConfirm = ctrl.exportConfirmation();
    CHECK(absConfirm.find("relative") == std::string::npos);

    // Rename presets CRUD
    ctrl.addUserRenamePreset("My Preset", "%Y-%m-%d_%%f.%%e");
    REQUIRE(ctrl.userRenamePresets().size() == 1);
    ctrl.updateUserRenamePreset(0, "Renamed Preset", "%Y_%%f.%%e");
    CHECK(ctrl.userRenamePresets()[0].name == "Renamed Preset");
    ctrl.deleteUserRenamePreset(0);
    CHECK(ctrl.userRenamePresets().empty());

    // Append more files to the active session without losing existing ones (deduplicating duplicates)
    ctrl.clearFilters();
    ege_test::TempDir extraDir;
    const std::string p3 = extraDir.filePath("gamma.jpg");
    REQUIRE(ege_test::writeBlankJpeg(p3));
    ctrl.appendPaths({p1, p3});
    REQUIRE(disp.waitUntil([&]() {
        return ctrl.fileModel()->rowCount() == 3 && !ctrl.loading();
    }, 15000));
    CHECK(ctrl.fileModel()->visibleRowCount() == 3);

    // Export review rows match visible rows and carry planned changes
    const auto review = ctrl.buildExportReviewRows();
    REQUIRE(review.size() == 3);
    CHECK(ctrl.hasGalleryEdits());

    // Reset all edits + verify [ID-15] & [ID-20] & [ID-21]
    ctrl.resetAllEdits();
    CHECK_FALSE(ctrl.hasGalleryEdits());
    CHECK_FALSE(ctrl.hasMapEdits());
    CHECK_FALSE(ctrl.hasWatermarkEdits());
    CHECK_FALSE(ctrl.hasOutputEdits());

    // [ID-15]: Checking file modified date while Date mode is Off must NOT trigger hasGalleryEdits
    ctrl.setDateFileTimestamps(true, true);
    CHECK_FALSE(ctrl.hasGalleryEdits());

    // [ID-15]: Selecting GeoManual without a pin or GeoTrackLog without a track must NOT trigger hasMapEdits
    ctrl.setGeoMode(AppController::GeoManual);
    CHECK_FALSE(ctrl.hasMapEdits());
    ctrl.setGeoMode(AppController::GeoTrackLog);
    CHECK_FALSE(ctrl.hasMapEdits());

    // Starts with 0 selected; edits when 0 selected apply to all visible files, while
    // edits with >=1 selected apply ONLY to the selected files with independent rules!
    CHECK(ctrl.selectedFileCount() == 0);
    const uint64_t id0 = ctrl.fileModel()->tileAtVisibleRow(0).id;
    const uint64_t id1 = ctrl.fileModel()->tileAtVisibleRow(1).id;
    const uint64_t id2 = ctrl.fileModel()->tileAtVisibleRow(2).id;

    // [ID-21]: Placing a manual pin with id0 selected affects ONLY id0
    ctrl.setSelectedFileId(id0);
    ctrl.setPin(-30.0346, -51.2177);
    CHECK(ctrl.hasMapEdits());
    CHECK(ctrl.fileModel()->pendingGeoCount() == 1);

    // Multi-selection applies pin ONLY to selected files, leaving unselected files untouched
    ctrl.setSelectedFileIds({id0, id1});
    CHECK(ctrl.selectedFileCount() == 2);
    ctrl.setPin(-30.0346, -51.2177);
    CHECK(ctrl.fileModel()->pendingGeoCount() == 2);

    // Clearing selection (0 selected) targets all visible files (matching Gallery behavior)
    ctrl.clearFileSelection();
    CHECK(ctrl.selectedFileCount() == 0);
    ctrl.setPin(-29.6883, -53.8069);
    CHECK(ctrl.fileModel()->pendingGeoCount() == 3);

    ctrl.resetAllEdits();

    // Independent per-selection rules: Date X on id0, Date Y on id1, id2 untouched!
    ctrl.setSelectedFileId(id0);
    ctrl.setDateMode(DateChange::Mode::Absolute);
    ctrl.setDateAbsolute(ege::Date(2025, 1, 10), ege::Time(10, 0, 0), true, true);
    ctrl.setCopyright("Group Alpha");
    CHECK(ctrl.fileModel()->plannedChangeCount() == 1);

    ctrl.setSelectedFileId(id1);
    CHECK(ctrl.dateChange().mode == DateChange::Mode::None);
    CHECK(ctrl.copyright().empty());
    ctrl.setDateMode(DateChange::Mode::Absolute);
    ctrl.setDateAbsolute(ege::Date(2026, 6, 20), ege::Time(14, 30, 0), true, true);
    ctrl.setCopyright("Group Beta");
    CHECK(ctrl.fileModel()->plannedChangeCount() == 2);

    // Selecting id0 again reflects id0's independent rule, while id2 remains untouched
    ctrl.setSelectedFileId(id0);
    CHECK(ctrl.copyright() == "Group Alpha");
    CHECK(ctrl.dateChange().date == ege::Date(2025, 1, 10));
    ctrl.setSelectedFileId(id2);
    CHECK(ctrl.copyright().empty());
    CHECK(ctrl.dateChange().mode == DateChange::Mode::None);
    ctrl.clearFileSelection();

    // Date range filter updates both endpoints atomically
    ctrl.setFilterDateRange(ege::Date(2026, 12, 1), ege::Date(2026, 12, 10));
    CHECK(ctrl.filterFrom() == ege::Date(2026, 12, 1));
    CHECK(ctrl.filterTo() == ege::Date(2026, 12, 10));
    ctrl.setFilterDateRange({}, {});
    CHECK(ctrl.filter().isNoop());

    // [ID-20]: loadMetadataFromSelected copies existing tags from the selected file
    ctrl.setSelectedFileId(ctrl.fileModel()->tileAtVisibleRow(0).id);
    ctrl.loadMetadataFromSelected();
    CHECK(ctrl.copyright() == "Studio Test");

    // Appearance JSON persists cleanly through AppSettings
    AppSettings::instance().setAppearanceJson("{\"ui_scale\":1.25}");
    AppSettings::instance().reload();
    CHECK(AppSettings::instance().appearanceJson() == "{\"ui_scale\":1.25}");

    ctrl.resetAllEdits();
    ctrl.clearSession();
    CHECK_FALSE(ctrl.hasFiles());

    ege::setAppLocalDataDirOverride({});
}

TEST_CASE("Filename mode fallback time and Filename -> Set to date persistence", "[controller][date]") {
    const std::string exe = ege_test::exifToolForTests();
    if (exe.empty()) SKIP("ExifTool binary not available");

    ege_test::TempDir cfgDir;
    ege::setAppLocalDataDirOverride(cfgDir.path);
    AppSettings::instance().reload();
    AppSettings::instance().setExifToolPath(exe);

    ege_test::TempDir mediaDir;
    const std::string pDateOnly = mediaDir.filePath("IMG-20250331-WA0046.jpg");
    const std::string pFull = mediaDir.filePath("IMG_20240501_091500.jpg");
    REQUIRE(ege_test::writeBlankJpeg(pDateOnly));
    REQUIRE(ege_test::writeBlankJpeg(pFull));

    ege::ManualUiDispatcher disp;
    AppController ctrl(&disp);
    ctrl.openPaths({mediaDir.path});
    REQUIRE(disp.waitUntil([&]() {
        return ctrl.fileModel()->rowCount() == 2 && !ctrl.loading();
    }, 15000));

    uint64_t waId = 0;
    uint64_t fullId = 0;
    for (size_t i = 0; i < ctrl.fileModel()->visibleRowCount(); ++i) {
        const auto td = ctrl.fileModel()->tileAtVisibleRow(i);
        if (td.fileName.find("WA0046") != std::string::npos) waId = td.id;
        else fullId = td.id;
    }
    REQUIRE(waId != 0);
    REQUIRE(fullId != 0);

    // 1. Filename mode with fallback time applies to date-only filename, while full filename keeps its own time
    ctrl.setSelectedFileIds({waId, fullId}, waId);
    ctrl.setDateMode(DateChange::Mode::FromFilename);
    ctrl.setDateFilenameFallbackTime(true, ege::Time(19, 45, 30));

    for (size_t i = 0; i < ctrl.fileModel()->visibleRowCount(); ++i) {
        const auto td = ctrl.fileModel()->tileAtVisibleRow(i);
        if (td.id == waId) {
            CHECK(td.secondaryText.find("2025-03-31 19:45") != std::string::npos);
        } else {
            CHECK(td.secondaryText.find("2024-05-01 09:15") != std::string::npos);
        }
    }

    // 2. Switching FromFilename -> Absolute preserves EACH file's own extracted date + time
    ctrl.setDateMode(DateChange::Mode::Absolute);
    CHECK(ctrl.dateChange().mode == DateChange::Mode::Absolute);
    CHECK(ctrl.dateChange().date == ege::Date(2025, 3, 31));
    CHECK(ctrl.dateChange().time == ege::Time(19, 45, 30));
    CHECK(ctrl.fileModel()->editStateForId(fullId)->date.date == ege::Date(2024, 5, 1));
    CHECK(ctrl.fileModel()->editStateForId(fullId)->date.time == ege::Time(9, 15, 0));

    // 3. Changing ONLY Time in Set to preserves each selected file's own date!
    ctrl.setDateAbsoluteTime(ege::Time(18, 30, 0));
    CHECK(ctrl.fileModel()->editStateForId(waId)->date.date == ege::Date(2025, 3, 31));
    CHECK(ctrl.fileModel()->editStateForId(waId)->date.time == ege::Time(18, 30, 0));
    CHECK(ctrl.fileModel()->editStateForId(fullId)->date.date == ege::Date(2024, 5, 1));
    CHECK(ctrl.fileModel()->editStateForId(fullId)->date.time == ege::Time(18, 30, 0));

    // 4. Ctrl+A + Set to + applyFilenameDateToAbsolute() assigns EACH file its OWN filename date!
    ctrl.selectAllVisibleFiles();
    ctrl.setDateMode(DateChange::Mode::None);
    ctrl.setDateMode(DateChange::Mode::Absolute);
    REQUIRE(ctrl.hasFilenameDateInTargets());
    REQUIRE(ctrl.applyFilenameDateToAbsolute());
    CHECK(ctrl.fileModel()->editStateForId(waId)->date.mode == DateChange::Mode::Absolute);
    CHECK(ctrl.fileModel()->editStateForId(waId)->date.date == ege::Date(2025, 3, 31));
    CHECK(ctrl.fileModel()->editStateForId(fullId)->date.mode == DateChange::Mode::Absolute);
    CHECK(ctrl.fileModel()->editStateForId(fullId)->date.date == ege::Date(2024, 5, 1));
    CHECK(ctrl.fileModel()->editStateForId(fullId)->date.time == ege::Time(9, 15, 0));

    ege::setAppLocalDataDirOverride({});
}

TEST_CASE("Manual pins persist as anchors when switching to Neighbours using effective dates", "[controller][geo]") {
    const std::string exe = ege_test::exifToolForTests();
    if (exe.empty()) SKIP("ExifTool binary not available");

    ege_test::TempDir cfgDir;
    ege::setAppLocalDataDirOverride(cfgDir.path);
    AppSettings::instance().reload();
    AppSettings::instance().setExifToolPath(exe);

    ege_test::TempDir mediaDir;
    const std::string p0 = mediaDir.filePath("IMG-20250331-WA0001.jpg");
    const std::string p1 = mediaDir.filePath("IMG-20250331-WA0002.jpg");
    const std::string p2 = mediaDir.filePath("IMG-20250331-WA0003.jpg");
    const std::string p3 = mediaDir.filePath("IMG-20250331-WA0004.jpg");
    REQUIRE(ege_test::writeBlankJpeg(p0));
    REQUIRE(ege_test::writeBlankJpeg(p1));
    REQUIRE(ege_test::writeBlankJpeg(p2));
    REQUIRE(ege_test::writeBlankJpeg(p3));

    ege::ManualUiDispatcher disp;
    AppController ctrl(&disp);
    ctrl.openPaths({mediaDir.path});
    REQUIRE(disp.waitUntil([&]() {
        return ctrl.fileModel()->rowCount() == 4 && !ctrl.loading();
    }, 15000));

    const uint64_t id0 = ctrl.fileModel()->tileAtVisibleRow(0).id;
    const uint64_t id1 = ctrl.fileModel()->tileAtVisibleRow(1).id;
    const uint64_t id2 = ctrl.fileModel()->tileAtVisibleRow(2).id;
    const uint64_t id3 = ctrl.fileModel()->tileAtVisibleRow(3).id;

    // Assign a 3-hour stepped Date & time plan in Gallery (no EXIF timestamps in blank JPEGs!).
    ctrl.setDateMode(DateChange::Mode::Absolute);
    ctrl.setDateAbsolute(ege::Date(2025, 3, 31), ege::Time(10, 0, 0), true, true);
    ctrl.setDateIncrementSeconds(3600);  // 10:00, 11:00, 12:00, 13:00 (3h total > old 30 min cap)

    // Pin first and last photos manually (~630m apart inside same 0.01 deg PlaceLookup cell)
    ctrl.setSelectedFileId(id0);
    ctrl.setPin(-29.71784, -53.71270);
    ctrl.setSelectedFileId(id3);
    ctrl.setPin(-29.71945, -53.71898);

    // Clear selection and activate Neighbours: pins must persist as anchors and fill middle photos!
    ctrl.clearFileSelection();
    ctrl.setGeoMode(AppController::GeoNeighbours);
    CHECK(ctrl.geoMode() == AppController::GeoNeighbours);
    CHECK(ctrl.geoUnlimitedTime());
    CHECK(ctrl.fileModel()->editStateForId(id0)->geo.mode == GeoChange::Mode::Manual);
    CHECK(ctrl.fileModel()->editStateForId(id3)->geo.mode == GeoChange::Mode::Manual);
    CHECK(ctrl.fileModel()->editStateForId(id1)->geo.mode == GeoChange::Mode::Neighbours);
    CHECK(ctrl.fileModel()->editStateForId(id2)->geo.mode == GeoChange::Mode::Neighbours);
    CHECK(ctrl.fileModel()->pendingGeoCount() == 4);

    // Selecting an interpolated photo must NOT show stale manual pin
    ctrl.setSelectedFileId(id1);
    CHECK(ctrl.geoMode() == AppController::GeoNeighbours);
    CHECK_FALSE(ctrl.hasPin());
    ctrl.clearFileSelection();

    const auto pos1 = ctrl.fileModel()->effectivePositionForId(id1);
    const auto pos2 = ctrl.fileModel()->effectivePositionForId(id2);
    REQUIRE(pos1.has_value());
    REQUIRE(pos2.has_value());
    CHECK(pos1->latitude == Catch::Approx(-29.718377).margin(1e-4));
    CHECK(pos1->longitude == Catch::Approx(-53.714793).margin(1e-4));
    CHECK(pos2->latitude == Catch::Approx(-29.718913).margin(1e-4));
    CHECK(pos2->longitude == Catch::Approx(-53.716887).margin(1e-4));

    // All 4 positions must render as 4 distinct map markers (not collapsed by 0.01 deg PlaceLookup key!)
    CHECK(ctrl.mapMarkers().size() == 4);

    // Toggling unlimited time window off enforces maxInterpolationSecs without erasing pins
    ctrl.setGeoMaxInterpolationSecs(1800);
    ctrl.setGeoUnlimitedTime(false);
    CHECK(ctrl.fileModel()->editStateForId(id0)->geo.mode == GeoChange::Mode::Manual);
    CHECK(ctrl.fileModel()->editStateForId(id3)->geo.mode == GeoChange::Mode::Manual);
    CHECK(ctrl.fileModel()->pendingGeoCount() == 2);  // only the 2 pinned anchors keep positions

    // Re-enabling unlimited restores Neighbours across the 3-hour span
    ctrl.setGeoUnlimitedTime(true);
    CHECK(ctrl.fileModel()->pendingGeoCount() == 4);

    // Switching to Off clears all geo edits
    ctrl.setGeoMode(AppController::GeoNone);
    CHECK_FALSE(ctrl.hasMapEdits());
    CHECK(ctrl.fileModel()->pendingGeoCount() == 0);

    ege::setAppLocalDataDirOverride({});
}

TEST_CASE("AppController Undo/Redo, jumpToHistory, sorting, GPS filter, presets, copy, and map routes", "[controller]") {
    ege_test::TempDir cfgDir;
    ege::setAppLocalDataDirOverride(cfgDir.path);
    AppSettings::instance().reload();
    AppSettings::instance().setExifToolPath({});

    ege_test::TempDir mediaDir;
    const std::string p1 = mediaDir.filePath("IMG_001.jpg");
    const std::string p2 = mediaDir.filePath("IMG_002.jpg");
    const std::string p3 = mediaDir.filePath("IMG_003.jpg");
    REQUIRE(ege_test::writeBlankJpeg(p1));
    REQUIRE(ege_test::writeBlankJpeg(p2));
    REQUIRE(ege_test::writeBlankJpeg(p3));

    ege::ManualUiDispatcher disp;
    AppController ctrl(&disp);
    ctrl.openPaths({mediaDir.path});
    REQUIRE(disp.waitUntil([&]() {
        return ctrl.fileModel()->rowCount() == 3 && !ctrl.loading();
    }, 5000));

    // 1. Sort & GPS filter
    ctrl.setSortOrder(FileSortOrder::Field::Name, false);
    REQUIRE(ctrl.fileModel()->visibleRowCount() == 3);
    CHECK(ctrl.fileModel()->tileAtVisibleRow(0).fileName == "IMG_003.jpg");
    CHECK(ctrl.fileModel()->tileAtVisibleRow(2).fileName == "IMG_001.jpg");
    ctrl.setSortOrder(FileSortOrder::Field::Name, true);
    CHECK(ctrl.fileModel()->tileAtVisibleRow(0).fileName == "IMG_001.jpg");

    ctrl.setFilterGps(2); // MissingGps -> all 3 lack GPS initially
    CHECK(ctrl.fileModel()->visibleRowCount() == 3);
    ctrl.setFilterGps(1); // WithGps -> 0 match
    CHECK(ctrl.fileModel()->visibleRowCount() == 0);
    ctrl.setFilterGps(0);
    CHECK(ctrl.fileModel()->visibleRowCount() == 3);

    // 2. Undo / Redo / jumpToHistory
    ctrl.setCopyright("© Gauderio");
    ctrl.setCreator("Alice");
    ctrl.setTimeZoneOffset("-03:00");
    ctrl.setExifOrientation(6);
    REQUIRE(ctrl.historyDescriptions().size() == 4);
    CHECK(ctrl.historyCursor() == 4);
    CHECK(ctrl.exifOrientation() == 6);

    REQUIRE(ctrl.undo());
    CHECK(ctrl.historyCursor() == 3);
    CHECK(ctrl.exifOrientation() == 0);
    CHECK(ctrl.timeZoneOffset() == "-03:00");

    REQUIRE(ctrl.redo());
    CHECK(ctrl.historyCursor() == 4);
    CHECK(ctrl.exifOrientation() == 6);

    REQUIRE(ctrl.jumpToHistory(2));
    CHECK(ctrl.historyCursor() == 2);
    CHECK(ctrl.copyright() == "© Gauderio");
    CHECK(ctrl.creator() == "Alice");
    CHECK(ctrl.timeZoneOffset().empty());
    CHECK(ctrl.exifOrientation() == 0);

    REQUIRE(ctrl.jumpToHistory(0));
    CHECK(ctrl.historyCursor() == 0);
    CHECK_FALSE(ctrl.canUndo());
    CHECK(ctrl.copyright().empty());

    // 3. Pin drag coalescing + selectFilesAtMarker + Neighbours route + stripGpsFromMap
    const uint64_t id0 = ctrl.fileModel()->tileAtVisibleRow(0).id;
    const uint64_t id1 = ctrl.fileModel()->tileAtVisibleRow(1).id;
    const uint64_t id2 = ctrl.fileModel()->tileAtVisibleRow(2).id;
    ctrl.setSelectedFileId(id0);
    ctrl.setPin(-29.7000, -53.8000, true);
    ctrl.setPin(-29.7100, -53.8100, true);
    CHECK(ctrl.historyDescriptions().size() == 1); // Coalesced pin drag!

    ctrl.setSelectedFileId(id2);
    ctrl.setPin(-29.7200, -53.8200, false);

    ctrl.setSelectedFileId(id1);
    ctrl.setGeoUnlimitedTime(true);
    ctrl.setGeoMode(AppController::GeoNeighbours);
    CHECK(ctrl.mapRoutePoints().size() == 3);
    CHECK(ctrl.mapRouteDashed());

    ctrl.selectFilesAtMarker(-29.7100, -53.8100);
    CHECK(ctrl.selectedFileCount() == 1);
    CHECK(ctrl.selectedFileId() == id0);

    ctrl.stripGpsFromMap();
    CHECK(ctrl.stripGps());

    // 4. Copy attributes from photo & WorkflowPreset
    ctrl.jumpToHistory(0);
    ctrl.setSelectedFileId(id0);
    ctrl.setCopyright("© CopySource");
    ctrl.setTimeZoneOffset("-03:00");
    ctrl.setSelectedFileIds({id0, id1}, id0);
    ctrl.copyAttributesFromFile(id0, false, false, true);
    ctrl.setSelectedFileId(id1);
    CHECK(ctrl.copyright() == "© CopySource");
    CHECK(ctrl.timeZoneOffset() == "-03:00");

    ctrl.setWatermarkEnabled(true);
    ctrl.saveCurrentAsWorkflowPreset("Preset One", false, true, false, true);
    ctrl.resetAllEdits();
    CHECK(ctrl.copyright().empty());
    CHECK_FALSE(ctrl.watermarkEnabled());
    REQUIRE(ctrl.applyWorkflowPreset(0));
    CHECK(ctrl.copyright() == "© CopySource");
    CHECK(ctrl.watermarkEnabled());

    ege::setAppLocalDataDirOverride({});
}

TEST_CASE("Custom gallery order drives DatePlanner increment, RenameMask sequence tokens, BatchRunner order, and Undo/Redo", "[controller][order][rename][dates]") {
    ege_test::TempDir cfgDir;
    ege::setAppLocalDataDirOverride(cfgDir.path);
    AppSettings::instance().reload();
    AppSettings::instance().setExifToolPath({});

    ege_test::TempDir mediaDir;
    const std::string p1 = mediaDir.filePath("Alpha.jpg");
    const std::string p2 = mediaDir.filePath("Beta.jpg");
    const std::string p3 = mediaDir.filePath("Gamma.jpg");
    REQUIRE(ege_test::writeBlankJpeg(p1));
    REQUIRE(ege_test::writeBlankJpeg(p2));
    REQUIRE(ege_test::writeBlankJpeg(p3));

    ege::ManualUiDispatcher disp;
    AppController ctrl(&disp);
    ctrl.openPaths({mediaDir.path});
    REQUIRE(disp.waitUntil([&]() {
        return ctrl.fileModel()->rowCount() == 3 && !ctrl.loading();
    }, 5000));

    // Reorder Gamma (index 2) to slot 0 -> auto-switches to Sort::Custom
    ctrl.setSortOrder(FileSortOrder::Field::Name, true);
    const uint64_t idAlpha = ctrl.fileModel()->tileAtVisibleRow(0).id;
    const uint64_t idBeta = ctrl.fileModel()->tileAtVisibleRow(1).id;
    const uint64_t idGamma = ctrl.fileModel()->tileAtVisibleRow(2).id;

    ctrl.reorderFiles({idGamma}, 0);
    CHECK(ctrl.sortOrder().field == FileSortOrder::Field::Custom);
    REQUIRE(ctrl.fileModel()->visibleRowCount() == 3);
    CHECK(ctrl.fileModel()->tileAtVisibleRow(0).id == idGamma);
    CHECK(ctrl.fileModel()->tileAtVisibleRow(1).id == idAlpha);
    CHECK(ctrl.fileModel()->tileAtVisibleRow(2).id == idBeta);

    // Date increment (+10 s/file) must follow visual Custom order: Gamma(+0s), Alpha(+10s), Beta(+20s)
    ctrl.setDateMode(DateChange::Mode::Absolute);
    ctrl.setDateAbsolute(ege::Date(2026, 6, 1), ege::Time(10, 0, 0), true, true);
    ctrl.setDateIncrementSeconds(10);
    CHECK(ctrl.fileModel()->tileAtVisibleRow(0).tooltip.find("10:00:00") != std::string::npos);
    CHECK(ctrl.fileModel()->tileAtVisibleRow(1).tooltip.find("10:00:10") != std::string::npos);
    CHECK(ctrl.fileModel()->tileAtVisibleRow(2).tooltip.find("10:00:20") != std::string::npos);

    // RenameMask %03n sequence numbers follow visual Custom order both in preview and BatchRunner!
    RenameMask seqOnly("%03n - %f.%e");
    REQUIRE(seqOnly.isValid());
    CHECK_FALSE(seqOnly.requiresDate());
    CHECK(seqOnly.usesSequence());
    ctrl.setRenameMask("%03n - %f.%e");
    CHECK(ctrl.fileModel()->tileAtVisibleRow(0).newFileName == "001 - Gamma.jpg");
    CHECK(ctrl.fileModel()->tileAtVisibleRow(1).newFileName == "002 - Alpha.jpg");
    CHECK(ctrl.fileModel()->tileAtVisibleRow(2).newFileName == "003 - Beta.jpg");

    const auto batch = ctrl.fileModel()->buildBatch(TagRecipe::Options{});
    REQUIRE(batch.size() == 3);
    CHECK(batch[0].path == p3);
    CHECK(batch[1].path == p1);
    CHECK(batch[2].path == p2);
    const std::string joinedCmd0 = ege::join(batch[0].command.arguments(), " ");
    CHECK(joinedCmd0.find("001 - ") != std::string::npos);

    // Undo / Redo preserves Custom order & Sort field cleanly
    REQUIRE(ctrl.undo()); // Undo rename mask
    REQUIRE(ctrl.undo()); // Undo date increment
    REQUIRE(ctrl.undo()); // Undo setDateAbsolute
    REQUIRE(ctrl.undo()); // Undo setDateMode
    REQUIRE(ctrl.undo()); // Undo reorderFiles
    CHECK(ctrl.sortOrder().field == FileSortOrder::Field::Name);
    CHECK(ctrl.fileModel()->tileAtVisibleRow(0).id == idAlpha);

    REQUIRE(ctrl.redo());
    CHECK(ctrl.sortOrder().field == FileSortOrder::Field::Custom);
    CHECK(ctrl.fileModel()->tileAtVisibleRow(0).id == idGamma);

    ege::setAppLocalDataDirOverride({});
}

TEST_CASE("Meta-filter EditStatusFilter (Modified/Unchanged) keeps sticky selection during live edits", "[controller][filter]") {
    ege_test::TempDir cfgDir;
    ege::setAppLocalDataDirOverride(cfgDir.path);
    AppSettings::instance().reload();
    AppSettings::instance().setExifToolPath({});

    ege_test::TempDir mediaDir;
    REQUIRE(ege_test::writeBlankJpeg(mediaDir.filePath("One.jpg")));
    REQUIRE(ege_test::writeBlankJpeg(mediaDir.filePath("Two.jpg")));

    ege::ManualUiDispatcher disp;
    AppController ctrl(&disp);
    ctrl.openPaths({mediaDir.path});
    REQUIRE(disp.waitUntil([&]() {
        return ctrl.fileModel()->rowCount() == 2 && !ctrl.loading();
    }, 5000));

    const uint64_t id1 = ctrl.fileModel()->tileAtVisibleRow(0).id;
    const uint64_t id2 = ctrl.fileModel()->tileAtVisibleRow(1).id;

    // Filter UnchangedOnly (2) and edit selected id1 -> remains sticky visible while selected!
    ctrl.setFilterEditStatus(static_cast<int>(FileFilter::EditStatusFilter::UnchangedOnly));
    REQUIRE(ctrl.fileModel()->visibleRowCount() == 2);
    ctrl.setSelectedFileId(id1);
    ctrl.setCopyright("© Photographer");
    CHECK(ctrl.fileModel()->visibleRowCount() == 2); // Sticky keep while still selected!

    // Clear selection -> id1 leaves UnchangedOnly, yet Export batch still includes id1!
    ctrl.clearFileSelection();
    REQUIRE(ctrl.fileModel()->visibleRowCount() == 1);
    CHECK(ctrl.fileModel()->tileAtVisibleRow(0).id == id2);
    CHECK(ctrl.fileModel()->plannedChangeCount() == 1);
    CHECK(ctrl.fileModel()->buildBatch(TagRecipe::Options{}).size() == 1);

    // Filter ModifiedOnly (1) -> shows only id1
    ctrl.setFilterEditStatus(static_cast<int>(FileFilter::EditStatusFilter::ModifiedOnly));
    REQUIRE(ctrl.fileModel()->visibleRowCount() == 1);
    CHECK(ctrl.fileModel()->tileAtVisibleRow(0).id == id1);

    ctrl.clearFilters();
    CHECK(ctrl.fileModel()->visibleRowCount() == 2);

    ege::setAppLocalDataDirOverride({});
}
