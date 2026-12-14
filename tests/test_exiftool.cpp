#include <catch2/catch_all.hpp>

#include "common/Utf8.h"
#include "core/MediaFile.h"
#include "core/TagRecipe.h"
#include "exiftool/ExifToolCommand.h"
#include "exiftool/ExifToolLocator.h"
#include "exiftool/ExifToolSession.h"
#include "test_helpers.h"

#include <algorithm>

TEST_CASE("ExifToolCommand always prepends mandatory UTF-8 and LargeFileSupport options", "[exiftool]") {
    ExifToolCommand cmd;
    cmd.json().setTag("EXIF:Copyright", "Huilian").addFile("photo.jpg");

    const auto args = cmd.arguments();
    const auto hasPair = [&](const std::string& a, const std::string& b) {
        for (size_t i = 0; i + 1 < args.size(); ++i) {
            if (args[i] == a && args[i + 1] == b) return true;
        }
        return false;
    };

    CHECK(hasPair("-charset", "filename=UTF8"));
    CHECK(hasPair("-charset", "exiftool=UTF8"));
    CHECK(hasPair("-api", "LargeFileSupport=1"));
    CHECK(hasPair("-api", "WindowsLongPath=1"));
    CHECK(std::find(args.begin(), args.end(), "-json") != args.end());
    CHECK(args.back() == "photo.jpg");
}

TEST_CASE("ExifToolResult treats non-minor warnings as severe failures", "[exiftool]") {
    ExifToolResult r;
    r.warnings = {"Warning: [minor] Unrecognized MakerNotes"};
    CHECK_FALSE(r.hasSevereWarnings());

    r.warnings.push_back("Warning: Error converting value for UserData:GPSCoordinates");
    CHECK(r.hasSevereWarnings());

    r.stdErr = "{readyerr1} 0\nError: File not found\n";
    CHECK(r.firstError() == "Error: File not found");
}

TEST_CASE("ExifToolSession runs persistent commands and handles UTF-8 accented paths", "[exiftool][integration]") {
    const std::string exe = ege_test::exifToolForTests();
    if (exe.empty()) SKIP("ExifTool binary not available");

    ege_test::TempDir tmp;
    const std::string accentedDir = ege::joinPath(tmp.path, "Galeria_São_João_ação");
    ege::createDirectories(accentedDir);
    const std::string jpgPath = ege::joinPath(accentedDir, "foto_coração_é.jpg");
    REQUIRE(ege_test::writeBlankJpeg(jpgPath));

    ExifToolSession session;
    std::string startErr;
    REQUIRE(session.start(exe, &startErr));
    CHECK(session.isRunning());

    // Write & read back on an accented UTF-8 path
    ExifToolCommand writeCmd;
    writeCmd.add("-overwrite_original")
        .setTag("EXIF:Artist", "João Guimarães")
        .addFile(jpgPath);
    const ExifToolResult wr = session.run(writeCmd);
    INFO("stderr: " << wr.stdErr << " transport: " << wr.transportError);
    REQUIRE(wr.ok);

    ExifToolCommand readCmd;
    readCmd.json().tag("Artist").addFile(jpgPath);
    const ExifToolResult rd = session.run(readCmd);
    REQUIRE(rd.ok);
    REQUIRE(rd.json.is_array());
    REQUIRE(rd.json.size() == 1);
    CHECK(rd.json[0].value("Artist", "") == "João Guimarães");

    session.stop();
    CHECK_FALSE(session.isRunning());
}

TEST_CASE("TagRecipe writes OffsetTimeOriginal and numeric Orientation#= cleanly via ExifTool", "[exiftool][integration]") {
    const std::string exe = ege_test::exifToolForTests();
    if (exe.empty()) SKIP("ExifTool binary not available");

    ege_test::TempDir tmp;
    const std::string jpgPath = tmp.filePath("orient_tz.jpg");
    REQUIRE(ege_test::writeBlankJpeg(jpgPath));

    MediaFile photo;
    photo.path = jpgPath;
    photo.kind = MediaFile::Kind::Photo;

    TagRecipe::Options opts;
    opts.metadata.timeZoneOffset = "-03:00";
    opts.metadata.exifOrientation = 6;

    ExifToolSession session;
    REQUIRE(session.start(exe));
    const auto wr = session.run(TagRecipe::forFile(photo, ege::DateTime{}, opts));
    INFO("stderr: " << wr.stdErr);
    REQUIRE(wr.ok);

    ExifToolCommand rdCmd;
    rdCmd.json().add("-n").tag("OffsetTimeOriginal").tag("Orientation").addFile(jpgPath);
    const auto rd = session.run(rdCmd);
    REQUIRE(rd.ok);
    REQUIRE(rd.json.is_array());
    REQUIRE(rd.json.size() == 1);
    CHECK(rd.json[0].value("OffsetTimeOriginal", "") == "-03:00");
    CHECK(rd.json[0].value("Orientation", 0) == 6);
}
