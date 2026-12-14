#include <catch2/catch_all.hpp>

#include "common/DateTime.h"
#include "exiftool/ExifToolSession.h"
#include "geo/GeoPlace.h"
#include "geo/GeoPoint.h"
#include "geo/GeoResolver.h"
#include "geo/GeoTagRecipe.h"
#include "geo/PlaceLookup.h"
#include "geo/SyntheticGpxWriter.h"
#include "geo/TrackLog.h"
#include "test_helpers.h"

#include <algorithm>

TEST_CASE("GeoPoint validation and interpolation", "[geo]") {
    GeoPoint zeroed;
    zeroed.latitude = 0.0;
    zeroed.longitude = 0.0;
    CHECK_FALSE(zeroed.isValid());

    GeoPoint outRange;
    outRange.latitude = 91.0;
    outRange.longitude = 10.0;
    CHECK_FALSE(outRange.isValid());

    const ege::DateTime t0(ege::Date(2026, 8, 30), ege::Time(18, 0, 0), ege::TimeSpec::Utc);
    GeoPoint a{-29.0, -53.0, 100.0, true, t0};
    GeoPoint b{-30.0, -54.0, 200.0, true, t0.addSecs(600)};
    const GeoPoint mid = GeoPoint::interpolate(a, b, t0.addSecs(300));
    REQUIRE(mid.isValid());
    CHECK(mid.latitude == Catch::Approx(-29.5));
    CHECK(mid.longitude == Catch::Approx(-53.5));
    CHECK(mid.hasAltitude);
    CHECK(mid.altitude == Catch::Approx(150.0));

    b.hasAltitude = false;
    CHECK_FALSE(GeoPoint::interpolate(a, b, t0.addSecs(300)).hasAltitude);
}

TEST_CASE("GeoPlace shortName near threshold and displayName deduplication", "[geo]") {
    GeoPlace p;
    p.city = "Santa Maria";
    p.region = "Rio Grande do Sul";
    p.country = "Brazil";
    p.distanceKm = 2.5;
    CHECK(p.isValid());
    CHECK(p.shortName() == "Santa Maria");
    CHECK(p.displayName() == "Santa Maria, Rio Grande do Sul, Brazil");

    p.distanceKm = 18.0;
    CHECK(p.shortName().find("Santa Maria") != std::string::npos);
    CHECK(p.shortName() != "Santa Maria");
}

TEST_CASE("TrackLog parses GPX, sorts points, and rejects malformed XML", "[geo]") {
    const std::string xml = ege_test::gpxFixture({
        "<trkpt lat='-29.70' lon='-53.80'><ele>120.5</ele><time>2026-08-30T18:10:00Z</time></trkpt>",
        "<trkpt lat='-29.68' lon='-53.82'><ele>110.0</ele><time>2026-08-30T18:00:00Z</time></trkpt>",
    });
    std::string err;
    const auto pts = TrackLog::parseGpx(xml, &err);
    CHECK(err.empty());
    REQUIRE(pts.size() == 2);
    CHECK(pts[0].latitude == Catch::Approx(-29.68));
    CHECK(pts[1].latitude == Catch::Approx(-29.70));
    CHECK(pts[0].hasAltitude);

    const auto bad = TrackLog::parseGpx("<gpx><trk><unclosed>", &err);
    CHECK(bad.empty());
    CHECK_FALSE(err.empty());
}

TEST_CASE("GeoResolver interpolates, extrapolates within cap, and rejects large gaps", "[geo]") {
    const ege::DateTime t0(ege::Date(2026, 8, 30), ege::Time(18, 0, 0), ege::TimeSpec::Utc);
    const std::vector<GeoPoint> anchors = {
        {-29.0, -53.0, 0.0, false, t0},
        {-29.2, -53.2, 0.0, false, t0.addSecs(600)},
    };

    const auto mid = GeoResolver::resolve(anchors, t0.addSecs(300));
    REQUIRE(mid.ok());
    CHECK(mid.interpolated);
    CHECK(mid.position.latitude == Catch::Approx(-29.1));

    const auto ext = GeoResolver::resolve(anchors, t0.addSecs(900));
    REQUIRE(ext.ok());
    CHECK_FALSE(ext.interpolated);

    const auto tooFar = GeoResolver::resolve(anchors, t0.addSecs(7200));
    CHECK_FALSE(tooFar.ok());
    CHECK_FALSE(tooFar.reason.empty());
}

TEST_CASE("GeoResolver::resolveIndexed handles unlimited gaps, equal timestamps, and missing dates by order", "[geo]") {
    const ege::DateTime t0(ege::Date(2026, 8, 30), ege::Time(10, 0, 0), ege::TimeSpec::Utc);
    const std::vector<GeoResolver::IndexedAnchor> wideAnchors = {
        {{-29.0, -53.0, 0.0, false, t0}, 0},
        {{-30.0, -54.0, 0.0, false, t0.addSecs(7200)}, 4},
    };

    GeoResolver::Options opts;
    opts.maxInterpolationSecs = 1800;
    opts.maxExtrapolationSecs = 1800;
    opts.unlimitedTimeWindow = true;

    const auto midWide = GeoResolver::resolveIndexed(wideAnchors, t0.addSecs(3600), 2, opts);
    REQUIRE(midWide.ok());
    CHECK(midWide.interpolated);
    CHECK(midWide.position.latitude == Catch::Approx(-29.5));

    const auto afterWide = GeoResolver::resolveIndexed(wideAnchors, t0.addSecs(18000), 6, opts);
    REQUIRE(afterWide.ok());
    CHECK_FALSE(afterWide.interpolated);
    CHECK(afterWide.position.latitude == Catch::Approx(-30.0));

    // Equal timestamps tie-broken by gallery order (e.g. Set to 12:00 with 0 s/file)
    const std::vector<GeoResolver::IndexedAnchor> sameTs = {
        {{-29.0, -53.0, 0.0, false, t0}, 0},
        {{-30.0, -54.0, 0.0, false, t0}, 4},
    };
    const auto midOrd = GeoResolver::resolveIndexed(sameTs, t0, 1, opts);
    REQUIRE(midOrd.ok());
    CHECK(midOrd.interpolated);
    CHECK(midOrd.position.latitude == Catch::Approx(-29.25));

    // Missing target capture time resolves via gallery order when unlimitedTimeWindow is enabled
    const auto undated = GeoResolver::resolveIndexed(sameTs, ege::DateTime(), 3, opts);
    REQUIRE(undated.ok());
    CHECK(undated.interpolated);
    CHECK(undated.position.latitude == Catch::Approx(-29.75));

    opts.unlimitedTimeWindow = false;
    CHECK_FALSE(GeoResolver::resolveIndexed(sameTs, ege::DateTime(), 3, opts).ok());
}

TEST_CASE("SyntheticGpxWriter round-trips cleanly through TrackLog::parseGpx", "[geo]") {
    const ege::DateTime t0(ege::Date(2026, 8, 30), ege::Time(18, 0, 0), ege::TimeSpec::Utc);
    const std::vector<GeoPoint> anchors = {
        {-29.6883, -53.8069, 113.0, true, t0},
        {-29.7130, -53.7160, 140.0, true, t0.addSecs(300)},
    };
    const std::string gpx = SyntheticGpxWriter::build(anchors);
    std::string err;
    const auto parsed = TrackLog::parseGpx(gpx, &err);
    CHECK(err.empty());
    REQUIRE(parsed.size() == 2);
    CHECK(parsed[0].latitude == Catch::Approx(-29.6883).margin(1e-6));
    CHECK(parsed[1].altitude == Catch::Approx(140.0).margin(1e-3));
}

TEST_CASE("GeoTagRecipe formats 2 coordinates only and writes 3 MP4 GPS atoms cleanly", "[geo][integration]") {
    GeoPoint pt{-29.688312345, -53.806987654, 150.0, true, {}};
    const std::string formatted = GeoTagRecipe::formatCoordinates(pt);
    // Invariant #3: 2 values (lat lon), NEVER altitude
    CHECK(ege::split(formatted, ' ', true).size() == 2);

    const auto tagsAll = GeoTagRecipe::videoGpsTags(true);
    CHECK(tagsAll.size() == 3);

    const std::string exe = ege_test::exifToolForTests();
    if (exe.empty()) SKIP("ExifTool binary not available");

    ege_test::TempDir tmp;
    const std::string mp4 = tmp.filePath("clip.mp4");
    REQUIRE(ege_test::writeMinimalMp4(mp4));

    ExifToolSession session;
    REQUIRE(session.start(exe));

    GeoTagRecipe::Options opts;
    const ExifToolCommand cmd = GeoTagRecipe::forFile(mp4, true, pt, opts);
    const ExifToolResult wr = session.run(cmd);
    INFO("stderr: " << wr.stdErr);
    REQUIRE(wr.ok);

    // PlaceLookup smoke test with GeolocMaxDist
    PlaceLookup lookup(&session);
    const GeoPlace place = lookup.resolve(pt);
    CHECK(place.isValid());
}
