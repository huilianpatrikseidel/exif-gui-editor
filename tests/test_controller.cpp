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

    // [ID-21]: Placing a manual pin and switching PinTarget between SelectedOnly (1) and AllFiles (2)
    ctrl.setSelectedFileId(ctrl.fileModel()->tileAtVisibleRow(0).id);
    ctrl.setPin(-30.0346, -51.2177);
    CHECK(ctrl.hasMapEdits());
    ctrl.setPinTarget(1); // SelectedOnly
    CHECK(ctrl.fileModel()->pendingGeoCount() == 1);
    ctrl.setPinTarget(2); // AllFiles
    CHECK(ctrl.fileModel()->pendingGeoCount() == 3);

    // [ID-20]: loadMetadataFromSelected copies existing tags from the selected file
    ctrl.loadMetadataFromSelected();
    CHECK(ctrl.copyright() == "Studio Test");

    ctrl.resetAllEdits();
    ctrl.clearSession();
    CHECK_FALSE(ctrl.hasFiles());

    ege::setAppLocalDataDirOverride({});
}
