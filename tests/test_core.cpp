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
#include "exiftool/ExifToolLocator.h"
#include "exiftool/ExifToolSession.h"
#include "exiftool/Subprocess.h"
#include "test_helpers.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <fstream>
#include <thread>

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

    const std::string defaultDataDir = ege::appLocalDataDir();
    CHECK(ege::endsWithIgnoreCase(defaultDataDir, "/EXIF GUI Editor"));
    CHECK(defaultDataDir.find("HPS Softwares") == std::string::npos);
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

TEST_CASE("FileFilter::GpsFilter, MetadataChange technical fields, TagRecipe, and WorkflowPreset", "[core]") {
    // 1. GpsFilter
    MediaFile withGps;
    withGps.path = "gps.jpg";
    withGps.kind = MediaFile::Kind::Photo;
    withGps.position = GeoPoint(-29.7, -53.8);

    MediaFile noGps;
    noGps.path = "nogps.jpg";
    noGps.kind = MediaFile::Kind::Photo;

    FileFilter filter;
    filter.gps = FileFilter::GpsFilter::WithGps;
    CHECK(filter.accepts(withGps));
    CHECK_FALSE(filter.accepts(noGps));
    filter.gps = FileFilter::GpsFilter::MissingGps;
    CHECK_FALSE(filter.accepts(withGps));
    CHECK(filter.accepts(noGps));

    // 2. MetadataChange TZ & Orientation validation + TagRecipe emission
    CHECK(MetadataChange::isValidTimeZoneOffset("-03:00"));
    CHECK(MetadataChange::isValidTimeZoneOffset("+05:30"));
    CHECK(MetadataChange::isValidTimeZoneOffset("Z"));
    CHECK(MetadataChange::normalizeTimeZoneOffset("z") == "+00:00");
    CHECK_FALSE(MetadataChange::isValidTimeZoneOffset("+25:00"));
    CHECK_FALSE(MetadataChange::isValidTimeZoneOffset("-03"));

    TagRecipe::Options opts;
    opts.metadata.timeZoneOffset = "-03:00";
    opts.metadata.exifOrientation = 6;
    const auto cmd = TagRecipe::forFile(withGps, ege::DateTime{}, opts);
    const auto args = cmd.arguments();
    CHECK(std::find(args.begin(), args.end(), "-EXIF:OffsetTimeOriginal=-03:00") != args.end());
    CHECK(std::find(args.begin(), args.end(), "-EXIF:OffsetTimeDigitized=-03:00") != args.end());
    CHECK(std::find(args.begin(), args.end(), "-EXIF:OffsetTime=-03:00") != args.end());
    CHECK(std::find(args.begin(), args.end(), "-Orientation#=6") != args.end());

    opts.writeToSidecar = true;
    const auto scArgs = TagRecipe::forFile(withGps, ege::DateTime{}, opts).arguments();
    CHECK(std::find(scArgs.begin(), scArgs.end(), "-XMP-exif:OffsetTimeOriginal=-03:00") != scArgs.end());
    CHECK(std::find(scArgs.begin(), scArgs.end(), "-XMP-tiff:Orientation#=6") != scArgs.end());

    // 3. WorkflowPreset persistence
    ege_test::TempDir cfgDir;
    ege::setAppLocalDataDirOverride(cfgDir.path);
    AppSettings::instance().reload();
    WorkflowPreset wp;
    wp.name = "Trip Preset";
    wp.applyRename = true;
    wp.renameMask = "%Y-%m-%d_%f.%e";
    wp.applyMetadata = true;
    wp.metadata.copyright = "© Gauderio";
    wp.metadata.timeZoneOffset = "-03:00";
    wp.metadata.exifOrientation = 6;
    wp.applyPrivacy = true;
    wp.privacy.stripCameraIdentity = true;
    wp.applyWatermark = true;
    wp.watermarkText = "STUDIO";
    AppSettings::instance().setUserWorkflowPresets({wp});
    AppSettings::instance().reload();
    const auto loaded = AppSettings::instance().userWorkflowPresets();
    REQUIRE(loaded.size() == 1);
    CHECK(loaded[0].name == "Trip Preset");
    CHECK(loaded[0].applyRename);
    CHECK(loaded[0].renameMask == "%Y-%m-%d_%f.%e");
    CHECK(loaded[0].applyMetadata);
    CHECK(loaded[0].metadata.copyright == "© Gauderio");
    CHECK(loaded[0].metadata.timeZoneOffset == "-03:00");
    CHECK(loaded[0].metadata.exifOrientation == 6);
    CHECK(loaded[0].applyPrivacy);
    CHECK(loaded[0].privacy.stripCameraIdentity);
    CHECK(loaded[0].applyWatermark);
    CHECK(loaded[0].watermarkText == "STUDIO");
    ege::setAppLocalDataDirOverride({});
}

TEST_CASE("FileUtils chunked backup reports progress, aborts cleanly, and removes temp files", "[core][backup]") {
    ege_test::TempDir tmp;
    const std::string bigFile = tmp.filePath("video_sample.bin");
    // 9 MiB guarantees at least 3 chunks of 4 MiB in createBackupFile
    constexpr size_t kSize = 9u * 1024u * 1024u;
    {
        std::ofstream os(ege::pathFromUtf8(bigFile), std::ios::binary);
        REQUIRE(os.good());
        std::vector<char> block(1024u * 1024u, 'Z');
        for (int i = 0; i < 9; ++i) os.write(block.data(), static_cast<std::streamsize>(block.size()));
    }
    REQUIRE(ege::fileSize(bigFile) == static_cast<int64_t>(kSize));

    // 1. Mid-transfer cancellation leaves neither .bak nor .bak.ege_tmp
    std::atomic_bool cancel{false};
    int progressHits = 0;
    std::string cancelErr;
    const bool cancelledOk = FileUtils::createBackupFile(
        bigFile, &cancelErr,
        [&](int64_t copied, int64_t total) {
            CHECK(total == static_cast<int64_t>(kSize));
            if (copied > 0) {
                ++progressHits;
                cancel.store(true);
            }
        },
        &cancel);
    CHECK_FALSE(cancelledOk);
    CHECK(progressHits >= 1);
    CHECK_FALSE(ege::fileExists(bigFile + ".bak"));
    CHECK_FALSE(ege::fileExists(bigFile + ".bak.ege_tmp"));

    // 2. Uncancelled run completes cleanly and reports full byte total
    int64_t lastCopied = 0;
    std::atomic_bool noCancel{false};
    std::string okErr;
    REQUIRE(FileUtils::createBackupFile(
        bigFile, &okErr,
        [&](int64_t copied, int64_t) { lastCopied = copied; },
        &noCancel));
    CHECK(lastCopied == static_cast<int64_t>(kSize));
    CHECK(ege::fileExists(bigFile + ".bak"));
    CHECK(ege::fileSize(bigFile + ".bak") == static_cast<int64_t>(kSize));
    CHECK_FALSE(ege::fileExists(bigFile + ".bak.ege_tmp"));
}

TEST_CASE("activeFileWrittenBytes, BatchRunner timeoutForSize, and Subprocess requestAbort", "[core][largefile]") {
    ege_test::TempDir tmp;
    const std::string livePath = tmp.filePath("growing.tmp");
    {
        std::ofstream live(ege::pathFromUtf8(livePath), std::ios::binary);
        REQUIRE(live.good());
        std::vector<char> chunk(128u * 1024u, 'A');
        live.write(chunk.data(), static_cast<std::streamsize>(chunk.size()));
        live.flush();
        CHECK(ege::activeFileWrittenBytes(livePath) >= static_cast<int64_t>(chunk.size()));
    }

    // Timeout scales smoothly above the old 1-hour ceiling for 160 GiB videos
    CHECK(BatchRunner::timeoutForSize(160LL * 1024 * 1024 * 1024) > 3600000);

    // PreflightCheck with includeBackups accounts for backup + rewrite overhead
    MediaFile bigMf;
    bigMf.path = tmp.filePath("big.mp4");
    bigMf.sizeBytes = 2LL << 30;
    const auto scNoBak = PreflightCheck::checkSpace({bigMf}, "", false);
    const auto scBak = PreflightCheck::checkSpace({bigMf}, "", true);
    CHECK(scNoBak.required == (2LL << 30));
    CHECK(scBak.required == (4LL << 30));

    // Subprocess::requestAbort terminates a long-running child immediately from another thread
    ege::Subprocess proc;
#if defined(_WIN32)
    const char* comspec = std::getenv("COMSPEC");
    const std::string shellExe = (comspec && *comspec) ? comspec : "C:\\Windows\\System32\\cmd.exe";
    REQUIRE(proc.start(shellExe, {"/c", "ping", "-n", "15", "127.0.0.1"}));
#else
    REQUIRE(proc.start("/bin/sleep", {"15"}));
#endif
    REQUIRE(proc.isRunning());
    const auto t0 = std::chrono::steady_clock::now();
    std::thread killer([&]() {
        std::this_thread::sleep_for(std::chrono::milliseconds(60));
        proc.requestAbort();
    });
    const bool finishedQuickly = proc.waitForFinished(3000);
    killer.join();
    const auto elapsedMs = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - t0).count();
    CHECK(finishedQuickly);
    CHECK(proc.isAbortRequested());
    CHECK(elapsedMs < 2500);
}

TEST_CASE("Large video temporary-copy write, live NTFS progress, and instant abort verification", "[.largevideo]") {
    namespace fs = std::filesystem;
    const std::string srcDir = "D:/videos-teste-exif";
    if (!ege::isDirectory(srcDir)) {
        SKIP("D:/videos-teste-exif not present");
    }

    const std::string tempDir = "D:/temp-exif-test";
    std::error_code ec;
    fs::remove_all(ege::pathFromUtf8(tempDir), ec);
    REQUIRE(ege::createDirectories(tempDir));
    struct Cleanup {
        std::string dir;
        ~Cleanup() {
            std::error_code e;
            fs::remove_all(ege::pathFromUtf8(dir), e);
        }
    } cleanup{tempDir};

    const auto located = ExifToolLocator::locate({});
    REQUIRE(located.ok());
    INFO("ExifTool: " << located.executable);

    // 1. Round-trip write & readback on temporary copy of WA MP4
    const std::string srcSmall = ege::joinPath(srcDir, "VID-20261021-WA0040.mp4");
    REQUIRE(ege::isRegularFile(srcSmall));
    const std::string dstSmall = ege::joinPath(tempDir, "wa_sample.mp4");
    REQUIRE(ege::copyFile(srcSmall, dstSmall, true));
    REQUIRE(ege::fileSize(dstSmall) == ege::fileSize(srcSmall));

    MediaFile mfSmall;
    mfSmall.path = dstSmall;
    mfSmall.sizeBytes = ege::fileSize(dstSmall);
    mfSmall.kind = MediaFile::Kind::Video;

    TagRecipe::Options optsSmall;
    optsSmall.quickTimeUtc = true;
    optsSmall.createBackup = true;
    optsSmall.geoPosition = GeoPoint{-29.71360, -53.71690, 0.0, false, {}};
    const ege::DateTime newDt(ege::Date(2026, 12, 14), ege::Time(10, 30, 0));

    BatchRunner::Item itemSmall;
    itemSmall.path = dstSmall;
    itemSmall.sizeBytes = mfSmall.sizeBytes;
    itemSmall.backupSourcePath = dstSmall;
    itemSmall.activeTempPath = dstSmall + "_exiftool_tmp";
    itemSmall.command = TagRecipe::forFile(mfSmall, newDt, optsSmall);

    BatchRunner runner;
    REQUIRE(runner.start(located.executable));

    int smallBackupUpdates = 0;
    double smallBackupLastFrac = 0.0;
    int smallSucceeded = 0;
    int smallFailed = 0;
    BatchRunner::Callbacks smallCbs;
    smallCbs.onSubProgress = [&](const std::string& phase, double frac) {
        if (phase == "backup") {
            ++smallBackupUpdates;
            smallBackupLastFrac = frac;
        }
    };
    smallCbs.onBatchFinished = [&](int s, int f, bool) {
        smallSucceeded = s;
        smallFailed = f;
    };
    runner.run({itemSmall}, smallCbs);
    CHECK(smallSucceeded == 1);
    CHECK(smallFailed == 0);
    CHECK(smallBackupUpdates >= 2);
    CHECK(smallBackupLastFrac == Catch::Approx(1.0));
    CHECK(ege::fileExists(dstSmall + ".bak"));
    CHECK(ege::fileSize(dstSmall + ".bak") == mfSmall.sizeBytes);

    // Read back written metadata from temporary WA copy via ExifToolSession
    {
        ExifToolSession readerSession;
        REQUIRE(readerSession.start(located.executable));
        ExifToolCommand readCmd;
        readCmd.json(true).numeric(true).add("-a").add("-G1");
        readCmd.tags({"QuickTime:CreateDate", "Keys:GPSCoordinates", "QuickTime:GPSCoordinates"});
        readCmd.addFile(dstSmall);
        const ExifToolResult rr = readerSession.run(readCmd);
        REQUIRE(rr.ok);
        REQUIRE(rr.json.is_array());
        REQUIRE(rr.json.size() == 1);
        const std::string dump = rr.json[0].dump();
        WARN("WA MP4 readback JSON: " << dump);
        CHECK(dump.find("2026:12:14") != std::string::npos);
        CHECK(dump.find("-29.713") != std::string::npos);
        readerSession.stop();
    }

    // 2. Real 145.8 GiB Blackmagic HEVC copy test (progress polling + instant abort)
    const std::string srcBig = ege::joinPath(srcDir, "A001_11262014_C010.mp4");
    if (ege::isRegularFile(srcBig)) {
        const std::string dstBig = ege::joinPath(tempDir, "A001_copy.mp4");
        const auto copyStart = std::chrono::steady_clock::now();
        std::atomic_bool copyCancel{false};
        REQUIRE(ege::copyFile(srcBig, dstBig, true));
        const auto copyMs = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - copyStart).count();
        const int64_t bigSize = ege::fileSize(dstBig);
        WARN("Copied 145.8 GiB A001 in " << copyMs << " ms (" << (bigSize / (1024.0 * 1024.0 * copyMs / 1000.0)) << " MiB/s)");
        (void)copyCancel;

        // 2a. Chunked backup cancel test on 145.8 GiB copy (abort at >= 512 MiB)
        std::atomic_bool bakCancel{false};
        int64_t bakMaxCopied = 0;
        std::string bakErr;
        const bool bakRes = FileUtils::createBackupFile(
            dstBig, &bakErr,
            [&](int64_t copied, int64_t) {
                bakMaxCopied = std::max(bakMaxCopied, copied);
                if (copied >= (512LL << 20)) bakCancel.store(true);
            },
            &bakCancel);
        CHECK_FALSE(bakRes);
        CHECK(bakMaxCopied >= (512LL << 20));
        CHECK_FALSE(ege::fileExists(dstBig + ".bak"));
        CHECK_FALSE(ege::fileExists(dstBig + ".bak.ege_tmp"));

        // 2b. Live ExifTool rewrite test without .bak: monitor active _exiftool_tmp growth
        MediaFile mfBig;
        mfBig.path = dstBig;
        mfBig.sizeBytes = bigSize;
        mfBig.kind = MediaFile::Kind::Video;

        TagRecipe::Options optsBig;
        optsBig.quickTimeUtc = true;
        optsBig.createBackup = false;
        optsBig.geoPosition = GeoPoint{-29.71360, -53.71690, 0.0, false, {}};

        BatchRunner::Item itemBig;
        itemBig.path = dstBig;
        itemBig.sizeBytes = bigSize;
        itemBig.activeTempPath = dstBig + "_exiftool_tmp";
        itemBig.command = TagRecipe::forFile(mfBig, newDt, optsBig);

        int bigSucceeded = 0, bigFailed = 0;
        bool bigCancelled = false;
        std::atomic_bool bigFinished{false};
        std::thread worker([&]() {
            BatchRunner::Callbacks cbs;
            cbs.onBatchFinished = [&](int s, int f, bool c) {
                bigSucceeded = s;
                bigFailed = f;
                bigCancelled = c;
                bigFinished.store(true);
            };
            runner.run({itemBig}, cbs);
        });

        int64_t maxTmpBytes = 0;
        auto firstGrowthAt = std::chrono::steady_clock::time_point{};
        const auto writeStart = std::chrono::steady_clock::now();
        bool abortedIntentionally = false;
        while (!bigFinished.load()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(500));
            const int64_t liveBytes = ege::activeFileWrittenBytes(itemBig.activeTempPath);
            if (liveBytes > 0 && firstGrowthAt == std::chrono::steady_clock::time_point{}) {
                firstGrowthAt = std::chrono::steady_clock::now();
            }
            if (liveBytes > maxTmpBytes) {
                maxTmpBytes = liveBytes;
            }
            const auto elapsedSec = std::chrono::duration_cast<std::chrono::seconds>(
                std::chrono::steady_clock::now() - writeStart).count();
            // After seeing meaningful progression (> 1 GiB) and measuring rate over 20s,
            // let it complete if ETA < 120s, otherwise verify instant Cancel abort + cleanup.
            if (elapsedSec >= 20 && maxTmpBytes >= (512LL << 20)) {
                const double rateBytesPerSec = static_cast<double>(maxTmpBytes) / std::max<int64_t>(1, elapsedSec);
                const double etaSec = static_cast<double>(bigSize - maxTmpBytes) / std::max(1.0, rateBytesPerSec);
                WARN("Live ExifTool _exiftool_tmp = " << (maxTmpBytes / (1024.0 * 1024.0))
                     << " MiB in " << elapsedSec << "s ("
                     << (rateBytesPerSec / (1024.0 * 1024.0)) << " MiB/s, ETA " << etaSec << "s)");
                if (etaSec > 120.0) {
                    const auto cancelT0 = std::chrono::steady_clock::now();
                    abortedIntentionally = true;
                    runner.requestCancel();
                    worker.join();
                    const auto cancelMs = std::chrono::duration_cast<std::chrono::milliseconds>(
                        std::chrono::steady_clock::now() - cancelT0).count();
                    WARN("Instant abort completed in " << cancelMs << " ms");
                    CHECK(cancelMs < 3000);
                    break;
                }
            }
            if (elapsedSec >= 180) {
                abortedIntentionally = true;
                runner.requestCancel();
                worker.join();
                break;
            }
        }
        if (worker.joinable()) worker.join();
        if (abortedIntentionally) {
            CHECK(bigCancelled);
            CHECK(maxTmpBytes > 0);
            CHECK_FALSE(ege::fileExists(itemBig.activeTempPath));
        } else {
            CHECK(bigSucceeded == 1);
            CHECK(bigFailed == 0);
        }
        const auto lagMs = (firstGrowthAt != std::chrono::steady_clock::time_point{})
            ? std::chrono::duration_cast<std::chrono::milliseconds>(firstGrowthAt - writeStart).count()
            : -1;
        WARN("First live byte growth detected at " << lagMs << " ms, maxTmpBytes=" << maxTmpBytes);
        CHECK(maxTmpBytes > 0);
    }

    runner.stop();
}
