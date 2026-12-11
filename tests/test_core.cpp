#include <catch2/catch_all.hpp>

#include "common/DateTime.h"
#include "common/PlatformPaths.h"
#include "common/Utf8.h"
#include "core/AppSettings.h"
#include "core/BatchRunner.h"
#include "core/DateChange.h"
#include "core/DatePlanner.h"
#include "core/FileFilter.h"
#include "core/FileScanner.h"
#include "core/FileUtils.h"
#include "core/FilenameDateParser.h"
#include "core/MediaFile.h"
#include "core/MetadataReader.h"
#include "core/PreflightCheck.h"
#include "core/RenameMask.h"
#include "core/TagRecipe.h"
#include "exiftool/ExifToolSession.h"
#include "test_helpers.h"

#include <algorithm>

TEST_CASE("FilenameDateParser handles all 5 camera patterns and ignores folder dates", "[core]") {
    auto r1 = FilenameDateParser::parse("2026-01-01/PXL_20230624_194503123.jpg");
    REQUIRE(r1.ok());
    CHECK(r1.hasTime);
    CHECK(r1.dateTime.date == ege::Date(2023, 6, 24));
    CHECK(r1.dateTime.time == ege::Time(19, 45, 3));

    auto r2 = FilenameDateParser::parse("Screenshot_20230624-19.45.03.png");
    REQUIRE(r2.ok());
    CHECK(r2.dateTime.time == ege::Time(19, 45, 3));

    auto r3 = FilenameDateParser::parse("2023-06-24 19-45-03.mov");
    REQUIRE(r3.ok());

    auto r4 = FilenameDateParser::parse("IMG-20230624-WA0001.jpg");
    REQUIRE(r4.ok());
    CHECK_FALSE(r4.hasTime);

    auto r5 = FilenameDateParser::parse("IMG_1234_5678.jpg");
    CHECK_FALSE(r5.ok());
}

TEST_CASE("DatePlanner shifts dates, applies sequence increment only on changed files", "[core]") {
    MediaFile f1; f1.path = "a.jpg"; f1.kind = MediaFile::Kind::Photo;
    f1.captureTime = ege::DateTime(ege::Date(2026, 6, 1), ege::Time(10, 0, 0));

    MediaFile f2; f2.path = "b.mkv"; f2.kind = MediaFile::Kind::ReadOnly;
    f2.captureTime = f1.captureTime;

    MediaFile f3; f3.path = "c.jpg"; f3.kind = MediaFile::Kind::Photo;
    f3.captureTime = f1.captureTime;

    DateChange dc;
    dc.mode = DateChange::Mode::Shift;
    dc.hours = 2;
    dc.incrementSeconds = 10;

    const auto plans = DatePlanner::plan({f1, f2, f3}, dc);
    REQUIRE(plans.size() == 3);
    CHECK(plans[0].willChange);
    CHECK(plans[0].newTime.time == ege::Time(12, 0, 0));
    CHECK_FALSE(plans[1].willChange);
    CHECK(plans[2].willChange);
    // f2 was skipped, so f3 gets +10s (not +20s!)
    CHECK(plans[2].newTime.time == ege::Time(12, 0, 10));
}

TEST_CASE("FileFilter deduplicates camera make/model and filters strictly", "[core]") {
    MediaFile f;
    f.path = "/photos/IMG_001.JPG";
    f.kind = MediaFile::Kind::Photo;
    f.cameraMake = "Canon";
    f.cameraModel = "Canon EOS R5";
    f.captureTime = ege::DateTime(ege::Date(2026, 5, 10), ege::Time(14, 0, 0));

    CHECK(FileFilter::cameraOf(f) == "Canon EOS R5");

    FileFilter flt;
    flt.kinds = FileFilter::Kinds::PhotosOnly;
    flt.camera = "Canon EOS R5";
    flt.nameContains = "img_001";
    flt.from = ege::Date(2026, 5, 1);
    flt.to = ege::Date(2026, 5, 31);
    CHECK(flt.accepts(f));

    flt.kinds = FileFilter::Kinds::VideosOnly;
    CHECK_FALSE(flt.accepts(f));
}

TEST_CASE("RenameMask validates single and double percent tokens, rejects forbidden chars, and previews accurately", "[core]") {
    CHECK_FALSE(RenameMask("").isValid());
    CHECK_FALSE(RenameMask("bad:name.%e").isValid());
    CHECK_FALSE(RenameMask("%Y-%m-%d").isValid());  // drops extension
    CHECK_FALSE(RenameMask("%Z.%e").isValid());     // unknown token

    RenameMask mask(RenameMask::defaultMask());
    REQUIRE(mask.isValid());
    CHECK(mask.dateFormat() == "%Y-%m-%d %H-%M-%S - %f%-c.%e");
    CHECK(mask.exifToolDateFormat() == "%Y-%m-%d %H-%M-%S - %%f%%-c.%%e");
    const ege::DateTime dt(ege::Date(2026, 11, 21), ege::Time(9, 5, 3));
    CHECK(mask.preview(dt, "IMG_42.JPG") == "2026-11-21 09-05-03 - IMG_42.JPG");

    // Legacy double-percent preset compatibility
    RenameMask legacy("%Y-%m-%d %H-%M-%S - %%f%%-c.%%e");
    REQUIRE(legacy.isValid());
    CHECK(legacy.exifToolDateFormat() == "%Y-%m-%d %H-%M-%S - %%f%%-c.%%e");
    CHECK(legacy.preview(dt, "IMG_42.JPG") == "2026-11-21 09-05-03 - IMG_42.JPG");

    // DateChange::isNoop() must remain true when mode is None even if file timestamps are checked
    DateChange dc;
    dc.mode = DateChange::Mode::None;
    dc.setFileModified = true;
    dc.setFileCreated = true;
    CHECK(dc.isNoop());
}

TEST_CASE("FileScanner discovers media files and matches compound/classic XMP sidecars in O(1)", "[core]") {
    ege_test::TempDir tmp;
    REQUIRE(ege_test::writeBlankJpeg(tmp.filePath("a.jpg")));
    REQUIRE(ege_test::writeFileBytes(tmp.filePath("a.jpg.xmp"), "<x:xmpmeta/>"));
    REQUIRE(ege_test::writeFileBytes(tmp.filePath("a.xmp"), "<x:xmpmeta/>"));
    REQUIRE(ege_test::writeBlankJpeg(tmp.filePath("sub/b.jpg")));
    REQUIRE(ege_test::writeFileBytes(tmp.filePath("sub/b.xmp"), "<x:xmpmeta/>"));

    FileScanner::Options opts;
    opts.recursive = true;
    const auto found = FileScanner::scan({tmp.path}, opts);
    REQUIRE(found.size() == 2);
    CHECK(found[0].hasSidecar);
    CHECK(ege::endsWithIgnoreCase(found[0].sidecarPath, "a.jpg.xmp"));  // compound beats classic
    CHECK(found[1].hasSidecar);
    CHECK(ege::endsWithIgnoreCase(found[1].sidecarPath, "b.xmp"));
}

TEST_CASE("PreflightCheck flags fragmented MP4 and missing files", "[core]") {
    ege_test::TempDir tmp;
    const std::string frag = tmp.filePath("frag.mp4");
    const std::string data = ege_test::mp4Atom("ftyp", "isom\0\0\0\0isom") +
                             ege_test::mp4Atom("moof", "12345678");
    REQUIRE(ege_test::writeFileBytes(frag, data));

    MediaFile mf;
    mf.path = frag;
    mf.kind = MediaFile::Kind::Video;
    const auto res = PreflightCheck::inspect(mf);
    CHECK(res.verdict == PreflightCheck::Verdict::FragmentedContainer);

    mf.path = tmp.filePath("nonexistent.mp4");
    CHECK(PreflightCheck::inspect(mf).verdict == PreflightCheck::Verdict::Missing);
}

TEST_CASE("FileUtils atomicReplaceFile and pristine .bak backup policy", "[core]") {
    ege_test::TempDir tmp;
    const std::string orig = tmp.filePath("photo.jpg");
    const std::string rep = tmp.filePath("photo.tmp.jpg");
    REQUIRE(ege_test::writeFileBytes(orig, "ORIGINAL"));
    REQUIRE(ege_test::writeFileBytes(rep, "UPDATED"));

    REQUIRE(FileUtils::createBackupFile(orig));
    CHECK(ege_test::readFileBytes(orig + ".bak") == "ORIGINAL");

    REQUIRE(FileUtils::atomicReplaceFile(rep, orig));
    CHECK(ege_test::readFileBytes(orig) == "UPDATED");
    CHECK_FALSE(ege::fileExists(rep));

    // Second backup call MUST preserve pristine .bak!
    REQUIRE(FileUtils::createBackupFile(orig));
    CHECK(ege_test::readFileBytes(orig + ".bak") == "ORIGINAL");
}

TEST_CASE("AppSettings migrates legacy config.ini to config.json cleanly", "[core]") {
    ege_test::TempDir tmp;
    ege::setAppLocalDataDirOverride(tmp.path);
    REQUIRE(ege_test::writeFileBytes(
        tmp.filePath("config.ini"),
        "[ui]\ntheme=light\nlanguage=pt_BR\n[output]\ncreateBackup=true\n"));

    AppSettings::instance().reload();
    CHECK(AppSettings::instance().theme() == "light");
    CHECK(AppSettings::instance().language() == "pt_BR");
    CHECK(AppSettings::instance().createBackup());
    CHECK(ege::fileExists(tmp.filePath("config.json")));

    AppSettings::instance().setTheme("dark");
    AppSettings::instance().reload();
    CHECK(AppSettings::instance().theme() == "dark");
    ege::setAppLocalDataDirOverride({});
}

TEST_CASE("TagRecipe emits deletions BEFORE writes and writes all measured tags cleanly", "[core][integration]") {
    MediaFile photo;
    photo.path = "test.jpg";
    photo.kind = MediaFile::Kind::Photo;

    TagRecipe::Options opts;
    opts.privacy.stripAll = true;
    opts.privacy.keepDates = true;
    opts.metadata.copyright = "Copyright 2026";
    opts.preserveFileModified = true;

    const auto cmd = TagRecipe::forFile(photo, ege::DateTime(ege::Date(2026, 11, 21), ege::Time(10, 0, 0)), opts);
    const auto args = cmd.arguments();
    const auto posAll = std::find(args.begin(), args.end(), "-all=");
    const auto posCopy = std::find(args.begin(), args.end(), "-EXIF:Copyright=Copyright 2026");
    REQUIRE(posAll != args.end());
    REQUIRE(posCopy != args.end());
    // Invariant #8: deletions strictly before writes
    CHECK(posAll < posCopy);
    CHECK(std::find(args.begin(), args.end(), "-P") != args.end());

    const std::string exe = ege_test::exifToolForTests();
    if (exe.empty()) SKIP("ExifTool binary not available");

    ege_test::TempDir tmp;
    const std::string jpgPath = tmp.filePath("sample.jpg");
    const std::string mp4Path = tmp.filePath("sample.mp4");
    REQUIRE(ege_test::writeBlankJpeg(jpgPath));
    REQUIRE(ege_test::writeMinimalMp4(mp4Path));

    ExifToolSession session;
    REQUIRE(session.start(exe));

    // Verify all photo & video date/metadata/privacy tags write with ZERO severe warnings!
    TagRecipe::Options fullOpts;
    fullOpts.metadata.copyright = "Studio";
    fullOpts.metadata.creator = "Huilian";
    fullOpts.metadata.credit = "Credit";
    fullOpts.metadata.caption = "Caption";
    fullOpts.metadata.keywords = {"alpha", "beta"};
    fullOpts.privacy.stripCameraIdentity = true;
    fullOpts.privacy.stripGps = true;

    photo.path = jpgPath;
    const auto photoRes = session.run(
        TagRecipe::forFile(photo, ege::DateTime(ege::Date(2026, 11, 21), ege::Time(12, 30, 0)), fullOpts));
    INFO("photo stderr: " << photoRes.stdErr);
    REQUIRE(photoRes.ok);

    MediaFile video;
    video.path = mp4Path;
    video.kind = MediaFile::Kind::Video;
    const auto videoRes = session.run(
        TagRecipe::forFile(video, ege::DateTime(ege::Date(2026, 11, 21), ege::Time(12, 30, 0)), fullOpts));
    INFO("video stderr: " << videoRes.stdErr);
    REQUIRE(videoRes.ok);

    // Sidecar write preserves original JPEG bytes bit-for-bit!
    const std::string origBytes = ege_test::readFileBytes(jpgPath);
    TagRecipe::Options scOpts;
    scOpts.writeToSidecar = true;
    scOpts.metadata.caption = "Sidecar Caption";
    const auto scRes = session.run(
        TagRecipe::forFile(photo, ege::DateTime(ege::Date(2025, 1, 2), ege::Time(8, 0, 0)), scOpts));
    INFO("sidecar stderr: " << scRes.stdErr);
    REQUIRE(scRes.ok);
    CHECK(ege_test::readFileBytes(jpgPath) == origBytes);
    CHECK(ege::fileExists(tmp.filePath("sample.xmp")));

    // MetadataReader honors MWG sidecar precedence
    MetadataReader reader;
    REQUIRE(reader.start(exe));
    const auto readBack = reader.read({jpgPath});
    REQUIRE(readBack.contains(jpgPath));
    CHECK(readBack.at(jpgPath).hasSidecar);
    CHECK(readBack.at(jpgPath).caption == "Sidecar Caption");
    CHECK(readBack.at(jpgPath).captureTime.date == ege::Date(2025, 1, 2));
    CHECK(readBack.at(jpgPath).imageWidth > 0);
    CHECK(readBack.at(jpgPath).imageHeight > 0);
}

TEST_CASE("BatchRunner cleans up temporary files via RAII on failure", "[core]") {
    ege_test::TempDir tmp;
    const std::string tempFile = tmp.filePath("transient.tmp");
    REQUIRE(ege_test::writeFileBytes(tempFile, "TEMP"));

    BatchRunner::Item item;
    item.path = tmp.filePath("photo.jpg");
    item.preAction = [](std::string* err) {
        if (err) *err = "simulated pre failure";
        return false;
    };
    item.cleanupAction = [&]() { ege::removeFile(tempFile); };

    BatchRunner runner;
    int fails = 0;
    BatchRunner::Callbacks cbs;
    cbs.onBatchFinished = [&](int, int f, bool) { fails = f; };
    runner.run({item}, cbs);

    CHECK(fails == 1);
    CHECK_FALSE(ege::fileExists(tempFile));
}
