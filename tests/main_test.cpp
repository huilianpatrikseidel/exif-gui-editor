#include <QGuiApplication>
#include <QStyleHints>
#include <QSettings>
#include <QTemporaryDir>
#include <QtTest>

#include <QDir>
#include <QFileInfo>
#include <QDataStream>
#include <QJsonObject>

#include "core/AppSettings.h"
#include "ui/AppController.h"
#include "ui/FileGridModel.h"
#include "ui/UiTheme.h"
#include "core/BatchRunner.h"
#include "core/PreflightCheck.h"
#include "core/RenameMask.h"
#include "core/DateChange.h"
#include "core/DatePlanner.h"
#include "core/FileFilter.h"
#include "core/MetadataChange.h"
#include "core/PrivacyChange.h"
#include "core/FileScanner.h"
#include "core/FilenameDateParser.h"
#include "core/TagRecipe.h"
#include "core/MediaFile.h"
#include "core/MetadataReader.h"
#include "exiftool/ExifToolCommand.h"
#include "exiftool/ExifToolLocator.h"
#include "exiftool/ExifToolSession.h"
#include "geo/GeoPlace.h"
#include "geo/GeoPoint.h"
#include "geo/GeoResolver.h"
#include "geo/PlaceLookup.h"
#include "geo/GeoTagRecipe.h"
#include "geo/SyntheticGpxWriter.h"
#include "geo/TrackLog.h"
#include "imaging/ThumbnailProvider.h"
#include "imaging/WatermarkRenderer.h"

namespace {

// The vendored copy is what ships, so test that one. Fall back to whatever the
// locator finds, and let the caller skip when there is nothing at all.
QString exifToolForTests() {
#ifdef EGE_VENDORED_EXIFTOOL
    const QString vendored = QString::fromUtf8(EGE_VENDORED_EXIFTOOL);
    if (QFileInfo::exists(vendored)) return vendored;
#endif
    const ExifToolLocator::Result located = ExifToolLocator::locate();
    return located.ok() ? located.executable : QString();
}

// Builds an MP4 atom: a big-endian size covering header plus payload, the
// four-character type, then the payload. Enough to construct the container
// shapes PreflightCheck has to recognise without shipping binary fixtures.
QByteArray atom(const char* type, const QByteArray& payload) {
    QByteArray result;
    QDataStream stream(&result, QIODevice::WriteOnly);
    stream.setByteOrder(QDataStream::BigEndian);
    stream << quint32(8 + payload.size());
    result.append(type, 4);
    result.append(payload);
    return result;
}

// Wraps track points in a minimal GPX document.
//
// Written as joined lines rather than a raw string literal on purpose: moc's
// lexer loses track inside R"(...)", and the generated main_test.moc came out
// empty, which surfaces as "undefined reference to vtable" at link time. XML
// attributes use single quotes so nothing needs escaping.
QByteArray gpxFixture(const QStringList& points) {
    QString document = "<?xml version='1.0'?>"
                       "<gpx version='1.1' xmlns='http://www.topografix.com/GPX/1/1'>"
                       "<trk><trkseg>";
    document += points.join("");
    document += "</trkseg></trk></gpx>";
    return document.toUtf8();
}

// A structurally valid MP4 - ftyp plus a moov holding an mvhd - and nothing
// else. ExifTool needs no media data to read or write metadata, so this is
// enough to exercise the QuickTime path without committing a binary fixture.
bool writeMinimalMp4(const QString& path) {
    QByteArray ftyp;
    ftyp.append("isom", 4);
    ftyp.append(QByteArray::fromHex("00000200"));  // minor version
    ftyp.append("isomiso2mp41", 12);               // compatible brands

    QByteArray mvhd;
    {
        QDataStream stream(&mvhd, QIODevice::WriteOnly);
        stream.setByteOrder(QDataStream::BigEndian);
        stream << quint32(0);            // version 0, no flags
        stream << quint32(3800000000u);  // creation time
        stream << quint32(3800000000u);  // modification time
        stream << quint32(1000);         // timescale
        stream << quint32(5000);         // duration
        stream << quint32(0x00010000);   // rate 1.0
        stream << quint16(0x0100);       // volume 1.0
        stream << quint16(0);            // reserved
        stream << quint32(0) << quint32(0);
        const quint32 matrix[9] = {0x00010000, 0, 0, 0, 0x00010000,
                                   0, 0, 0, 0x40000000};
        for (quint32 value : matrix) stream << value;
        for (int i = 0; i < 6; ++i) stream << quint32(0);  // pre_defined
        stream << quint32(2);                              // next track id
    }

    QFile file(path);
    if (!file.open(QIODevice::WriteOnly)) return false;
    file.write(atom("ftyp", ftyp));
    file.write(atom("moov", atom("mvhd", mvhd)));
    return true;
}

// A JPEG with no metadata of its own. ExifTool creates the EXIF block when
// asked to write a tag, which is exactly the path the app takes for a photo
// straight out of a scanner or an editor.
bool writeBlankJpeg(const QString& path) {
    QImage image(64, 48, QImage::Format_RGB32);
    image.fill(Qt::darkCyan);
    return image.save(path, "JPEG");
}

}  // namespace

class ExifGuiEditorTests : public QObject {
    Q_OBJECT

private slots:
    // --- GeoPoint ------------------------------------------------------------

    void geoPointRejectsNullIsland() {
        GeoPoint zeroed;
        QVERIFY2(!zeroed.isValid(),
                 "(0,0) is a zeroed field far more often than a real fix");

        GeoPoint santaMaria;
        santaMaria.latitude = -29.68472;
        santaMaria.longitude = -53.80694;
        QVERIFY(santaMaria.isValid());
    }

    void geoPointRejectsOutOfRange() {
        GeoPoint p;
        p.latitude = 91.0;
        p.longitude = 10.0;
        QVERIFY(!p.isValid());

        p.latitude = 10.0;
        p.longitude = 181.0;
        QVERIFY(!p.isValid());
    }

    void geoPointInterpolatesMidpoint() {
        const QDateTime start = QDateTime(QDate(2026, 8, 30), QTime(18, 0, 0), QTimeZone::UTC);

        GeoPoint before;
        before.latitude = -29.0;
        before.longitude = -53.0;
        before.timestamp = start;

        GeoPoint after;
        after.latitude = -30.0;
        after.longitude = -54.0;
        after.timestamp = start.addSecs(600);

        const GeoPoint middle =
            GeoPoint::interpolate(before, after, start.addSecs(300));

        QVERIFY(middle.isValid());
        QCOMPARE(middle.latitude, -29.5);
        QCOMPARE(middle.longitude, -53.5);
        QCOMPARE(middle.timestamp, start.addSecs(300));
    }

    void geoPointInterpolationNeedsTimestamps() {
        GeoPoint before;
        before.latitude = -29.0;
        before.longitude = -53.0;  // no timestamp

        GeoPoint after;
        after.latitude = -30.0;
        after.longitude = -54.0;
        after.timestamp = QDateTime::currentDateTimeUtc();

        QVERIFY(!GeoPoint::interpolate(before, after, after.timestamp).isValid());
    }

    void geoPointCarriesAltitudeOnlyWhenBothHaveIt() {
        const QDateTime start = QDateTime(QDate(2026, 8, 30), QTime(18, 0, 0), QTimeZone::UTC);

        GeoPoint before;
        before.latitude = -29.0;
        before.longitude = -53.0;
        before.altitude = 100.0;
        before.hasAltitude = true;
        before.timestamp = start;

        GeoPoint after;
        after.latitude = -30.0;
        after.longitude = -54.0;
        after.timestamp = start.addSecs(100);  // hasAltitude stays false

        QVERIFY(!GeoPoint::interpolate(before, after, start.addSecs(50)).hasAltitude);

        after.altitude = 200.0;
        after.hasAltitude = true;
        const GeoPoint both = GeoPoint::interpolate(before, after, start.addSecs(50));
        QVERIFY(both.hasAltitude);
        QCOMPARE(both.altitude, 150.0);
    }

    // --- AppSettings ---------------------------------------------------------

    void quickTimeUtcDefaultsOn() {
        // mvhd/tkhd/mdhd are UTC by specification. Defaulting this off would
        // silently shift every video by the machine's UTC offset.
        QVERIFY(AppSettings::instance().quickTimeUtc());
    }

    void settingsRoundTrip() {
        AppSettings& settings = AppSettings::instance();

        settings.setExifToolPath("D:/somewhere/exiftool.exe");
        QCOMPARE(settings.exifToolPath(), QString("D:/somewhere/exiftool.exe"));

        settings.setQuickTimeUtc(false);
        QVERIFY(!settings.quickTimeUtc());
        settings.setQuickTimeUtc(true);
        QVERIFY(settings.quickTimeUtc());

        settings.setExifToolPath(QString());
    }

    // --- ExifToolLocator -----------------------------------------------------

    void locatorReportsEitherVersionOrReason() {
        // CI has no exiftool; the dev machine does. Both outcomes are valid, but
        // a result that is neither usable nor explained is a bug.
        const ExifToolLocator::Result result = ExifToolLocator::locate();
        if (result.ok()) {
            QVERIFY(!result.version.isEmpty());
            QVERIFY(result.version.toDouble() >= ExifToolLocator::minimumVersion());
        } else {
            QVERIFY2(!result.error.isEmpty(),
                     "a failed lookup must say why it failed");
        }
    }

    void locatorPrefersAnExplicitOverride() {
        // A path that does not exist must not silently win, but it also must not
        // stop the search - the bundled copy and PATH are still tried.
        const ExifToolLocator::Result result =
            ExifToolLocator::locate("D:/definitely/not/here/exiftool.exe");
        if (!result.ok()) {
            QVERIFY(result.error.contains("does not exist"));
        }
    }

    // --- ThumbnailProvider ---------------------------------------------------

    void thumbnailScalesDownAndKeepsAspect() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        const QString path = dir.filePath("wide.png");
        QImage source(400, 200, QImage::Format_RGB32);
        source.fill(Qt::red);
        QVERIFY(source.save(path));

        QVERIFY(ThumbnailProvider::canDecodeDirectly(path));

        const ThumbnailProvider::Result thumb =
            ThumbnailProvider::thumbnailFor(path, QSize(100, 100));
        QVERIFY(!thumb.isNull());
        QCOMPARE(thumb.source, ThumbnailProvider::Source::Decoded);
        QCOMPARE(thumb.image.size(), QSize(100, 50));
    }

    void thumbnailVideoExtractsFrame() {
        const QString videoPath = "D:/OneDrive/videos/20181020_072141.mp4";
        if (!QFileInfo::exists(videoPath)) return;

        const ThumbnailProvider::Result thumb =
            ThumbnailProvider::thumbnailFor(videoPath, QSize(160, 112));
        QVERIFY(!thumb.isNull());
        QVERIFY(thumb.source != ThumbnailProvider::Source::ShellIcon);
    }

    // --- ExifToolCommand ------------------------------------------------------

    void commandAlwaysCarriesLargeFileSupport() {
        // Redundant against ExifTool 13.59, where it is already the default, and
        // pinned regardless: the 12.x default was 0, and Settings lets a user
        // point at their own binary. If this ever stops being emitted, files
        // above 4 GB fail on exactly those setups and nowhere else.
        const QStringList args = ExifToolCommand().arguments();
        const int index = args.indexOf("LargeFileSupport=1");
        QVERIFY2(index > 0, "every command must carry -api LargeFileSupport=1");
        QCOMPARE(args.at(index - 1), QString("-api"));
    }

    void commandSplitsTwoPartOptions() {
        // ExifTool reads one argument per line and takes an option's value as a
        // separate argument. "-api LargeFileSupport=1" on a single line is
        // accepted and silently ignored, which is the worst possible failure.
        const QStringList args = ExifToolCommand().arguments();
        for (const QString& arg : args) {
            QVERIFY2(!arg.contains(' ') || !arg.startsWith('-'),
                     qPrintable(QString("'%1' packs an option and its value into "
                                        "one argument").arg(arg)));
        }
        QVERIFY(args.contains("-charset"));
        QVERIFY(args.contains("filename=UTF8"));
        QVERIFY(args.contains("exiftool=UTF8"));
    }

    void commandPutsFilesLast() {
        ExifToolCommand command;
        command.addFile("a.jpg").tag("CreateDate").addFile("b.mp4").json();

        const QStringList args = command.arguments();
        QCOMPARE(args.at(args.size() - 2), QString("a.jpg"));
        QCOMPARE(args.last(), QString("b.mp4"));
        QVERIFY(args.contains("-json"));
        QVERIFY(args.indexOf("-CreateDate") < args.indexOf("a.jpg"));
    }

    void commandBuildsTagForms() {
        ExifToolCommand command;
        command.tag("QuickTime:CreateDate")
            .setTag("XMP:Rights", "Huilian Patrik")
            .shiftTag("AllDates", "0:0:0 1:0:0", true)
            .shiftTag("AllDates", "0:0:0 0:30:0", false)
            .copyTag("FileCreateDate", "CreateDate")
            .setTag("gps:all", QString());

        const QStringList args = command.arguments();
        QVERIFY(args.contains("-QuickTime:CreateDate"));
        QVERIFY(args.contains("-XMP:Rights=Huilian Patrik"));
        QVERIFY(args.contains("-AllDates+=0:0:0 1:0:0"));
        QVERIFY(args.contains("-AllDates-=0:0:0 0:30:0"));
        QVERIFY(args.contains("-FileCreateDate<CreateDate"));
        QVERIFY2(args.contains("-gps:all="), "an empty value deletes the tag");
    }

    // --- ExifToolSession ------------------------------------------------------

    void sessionStartsAndAnswers() {
        const QString exe = exifToolForTests();
        if (exe.isEmpty()) QSKIP("no exiftool available");

        ExifToolSession session;
        QString error;
        QVERIFY2(session.start(exe, &error), qPrintable(error));
        QVERIFY(session.isRunning());

        ExifToolCommand version;
        version.add("-ver");
        const ExifToolResult result = session.run(version, 30000);

        QVERIFY2(result.ok, qPrintable(result.firstError()));
        QCOMPARE(result.status, 0);
        QVERIFY(result.stdOut.toDouble() > 0.0);

        session.stop();
        QVERIFY(!session.isRunning());
    }

    void sessionAcceptsLargeFileSupportOption() {
        // Proves the option is understood rather than merely passed. An unknown
        // API option makes ExifTool warn on stderr; a real one is silent.
        const QString exe = exifToolForTests();
        if (exe.isEmpty()) QSKIP("no exiftool available");

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString photo = dir.filePath("probe.jpg");
        QVERIFY(writeBlankJpeg(photo));

        ExifToolSession session;
        QVERIFY(session.start(exe));

        ExifToolCommand read;
        read.json().tag("FileType").addFile(photo);
        const ExifToolResult result = session.run(read, 30000);

        QVERIFY2(result.ok, qPrintable(result.firstError()));
        QVERIFY2(!result.stdErr.contains("Unknown API option", Qt::CaseInsensitive),
                 qPrintable(result.stdErr));
        QCOMPARE(result.json.size(), 1);
        QCOMPARE(result.json.at(0).toObject().value("FileType").toString(),
                 QString("JPEG"));
    }

    void sessionRoundTripsADate() {
        // Write then read back through the same session: the end-to-end proof
        // that the protocol, the encoding and the argument shape all line up.
        const QString exe = exifToolForTests();
        if (exe.isEmpty()) QSKIP("no exiftool available");

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString photo = dir.filePath("dated.jpg");
        QVERIFY(writeBlankJpeg(photo));

        ExifToolSession session;
        QVERIFY(session.start(exe));

        ExifToolCommand write;
        write.add("-overwrite_original")
            .setTag("AllDates", "2025:11:28 19:30:10")
            .addFile(photo);
        const ExifToolResult written = session.run(write, 60000);
        QVERIFY2(written.ok, qPrintable(written.firstError()));

        ExifToolCommand read;
        read.json().tag("DateTimeOriginal").tag("CreateDate").addFile(photo);
        const ExifToolResult readBack = session.run(read, 30000);
        QVERIFY2(readBack.ok, qPrintable(readBack.firstError()));
        QCOMPARE(readBack.json.size(), 1);

        const QJsonObject tags = readBack.json.at(0).toObject();
        QCOMPARE(tags.value("DateTimeOriginal").toString(),
                 QString("2025:11:28 19:30:10"));
        QCOMPARE(tags.value("CreateDate").toString(),
                 QString("2025:11:28 19:30:10"));
    }

    void sessionHandlesAccentedPaths() {
        // The target library is full of paths like
        // "Galeria Samsung/huilian-patrik/concertos". Getting the charset
        // options or the stdin encoding wrong breaks exactly these and nothing
        // else, so it has to be tested with real accents.
        const QString exe = exifToolForTests();
        if (exe.isEmpty()) QSKIP("no exiftool available");

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QVERIFY(QDir(dir.path()).mkpath(QString::fromUtf8("coração/apresentações")));

        const QString photo =
            dir.filePath(QString::fromUtf8("coração/apresentações/ação nº1.jpg"));
        QVERIFY(writeBlankJpeg(photo));

        ExifToolSession session;
        QVERIFY(session.start(exe));

        ExifToolCommand read;
        read.json().tag("FileName").tag("FileType").addFile(photo);
        const ExifToolResult result = session.run(read, 30000);

        QVERIFY2(result.ok, qPrintable(result.firstError()));
        QCOMPARE(result.json.size(), 1);
        QCOMPARE(result.json.at(0).toObject().value("FileName").toString(),
                 QString::fromUtf8("ação nº1.jpg"));
    }

    void sessionStaysUsableAfterAnError() {
        // A failed command must not desynchronise the sentinel exchange - if it
        // did, one missing file would poison the rest of the batch.
        const QString exe = exifToolForTests();
        if (exe.isEmpty()) QSKIP("no exiftool available");

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString photo = dir.filePath("good.jpg");
        QVERIFY(writeBlankJpeg(photo));

        ExifToolSession session;
        QVERIFY(session.start(exe));

        ExifToolCommand bad;
        bad.json().tag("FileType").addFile(dir.filePath("does-not-exist.jpg"));
        const ExifToolResult failure = session.run(bad, 30000);
        QVERIFY(!failure.ok);
        QVERIFY(failure.status != 0);
        QVERIFY(!failure.firstError().isEmpty());
        QVERIFY2(failure.transportError.isEmpty(),
                 "an ExifTool-level error is not a transport failure");

        ExifToolCommand good;
        good.json().tag("FileType").addFile(photo);
        const ExifToolResult recovered = session.run(good, 30000);
        QVERIFY2(recovered.ok, qPrintable(recovered.firstError()));
        QCOMPARE(recovered.json.at(0).toObject().value("FileType").toString(),
                 QString("JPEG"));
    }

    void sessionTreatsRejectedTagsAsFailure() {
        // ExifTool exits 0 and prints "1 image files updated" even when it
        // refused individual tags. Found the hard way against a real 9.8 GB
        // video: seven date tags rejected, exit status 0, and the session called
        // it success. In a batch that is silent partial corruption.
        const QString exe = exifToolForTests();
        if (exe.isEmpty()) QSKIP("no exiftool available");

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString photo = dir.filePath("partial.jpg");
        QVERIFY(writeBlankJpeg(photo));

        ExifToolSession session;
        QVERIFY(session.start(exe));

        // A date with no time: ExifTool accepts it for XMP and rejects it for
        // EXIF DateTimeOriginal, so one command produces both outcomes.
        ExifToolCommand mixed;
        mixed.add("-overwrite_original")
            .setTag("EXIF:DateTimeOriginal", "2025:11:28")
            .setTag("XMP:CreateDate", "2025:11:28")
            .addFile(photo);
        const ExifToolResult result = session.run(mixed, 60000);

        QVERIFY2(!result.warnings.isEmpty(), "the rejected tag must be reported");
        QVERIFY(result.hasSevereWarnings());
        QVERIFY2(!result.ok, "a partially applied write is not a success");
        QVERIFY2(result.transportError.isEmpty(),
                 "the session itself was fine - only ExifTool objected");
    }

    void sessionRefusesToRunWhenStopped() {
        ExifToolSession session;
        ExifToolCommand command;
        command.add("-ver");

        const ExifToolResult result = session.run(command, 5000);
        QVERIFY(!result.ok);
        QVERIFY(!result.transportError.isEmpty());
    }

    void thumbnailDeclinesWhatQtCannotDecode() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        const QString path = dir.filePath("clip.mp4");
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("not really an mp4");
        file.close();

        QVERIFY(!ThumbnailProvider::canDecodeDirectly(path));

        // On Windows the shell still answers for an unreadable .mp4, but with a
        // per-type icon rather than a picture of the content. The grid has to be
        // able to tell those apart, so the source must never claim Decoded.
        const ThumbnailProvider::Result thumb =
            ThumbnailProvider::thumbnailFor(path, QSize(100, 100));
        QVERIFY(thumb.source != ThumbnailProvider::Source::Decoded);
        if (!ThumbnailProvider::platformThumbnailsAvailable()) {
            QVERIFY(thumb.isNull());
        }
    }

    // --- MediaFile / FileScanner ---------------------------------------------

    void mediaFileClassifiesByExtension() {
        QCOMPARE(MediaFile::kindForPath("a/b/photo.JPG"), MediaFile::Kind::Photo);
        QCOMPARE(MediaFile::kindForPath("clip.mp4"), MediaFile::Kind::Video);
        QCOMPARE(MediaFile::kindForPath("raw.CR3"), MediaFile::Kind::Photo);

        // Recognised but unwritable: the grid must be able to say so up front
        // instead of a batch discovering it halfway through.
        QCOMPARE(MediaFile::kindForPath("movie.mkv"), MediaFile::Kind::ReadOnly);
        QCOMPARE(MediaFile::kindForPath("old.avi"), MediaFile::Kind::ReadOnly);

        QCOMPARE(MediaFile::kindForPath("notes.txt"), MediaFile::Kind::Unknown);
        QCOMPARE(MediaFile::kindForPath("noextension"), MediaFile::Kind::Unknown);
    }

    void mediaFileWritabilityFollowsKind() {
        MediaFile photo;
        photo.kind = MediaFile::Kind::Photo;
        QVERIFY(photo.isWritable());

        MediaFile readOnly;
        readOnly.kind = MediaFile::Kind::ReadOnly;
        QVERIFY(!readOnly.isWritable());
    }

    void scannerWalksFoldersAndSkipsNoise() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QDir root(dir.path());
        QVERIFY(root.mkpath("nested/deeper"));

        for (const QString& relative :
             {QString("a.jpg"), QString("b.mp4"), QString("readme.txt"),
              QString("nested/c.png"), QString("nested/deeper/d.mkv")}) {
            QFile file(root.filePath(relative));
            QVERIFY(file.open(QIODevice::WriteOnly));
            file.write("x");
        }

        FileScanner::Options flat;
        flat.recursive = false;
        const QList<MediaFile> shallow = FileScanner::scan({dir.path()}, flat);
        QCOMPARE(shallow.size(), 2);  // a.jpg and b.mp4; readme.txt ignored

        FileScanner::Options deep;
        deep.recursive = true;
        const QList<MediaFile> all = FileScanner::scan({dir.path()}, deep);
        QCOMPARE(all.size(), 4);  // + nested/c.png and the read-only .mkv

        // Sorted by path, so the grid order does not depend on how the drop was
        // assembled.
        for (int i = 1; i < all.size(); ++i) {
            QVERIFY(all.at(i - 1).path < all.at(i).path);
        }

        deep.includeReadOnly = false;
        QCOMPARE(FileScanner::scan({dir.path()}, deep).size(), 3);
    }

    void scannerDeduplicatesOverlappingDrops() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString photo = QDir(dir.path()).filePath("only.jpg");
        QFile file(photo);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("x");
        file.close();

        // Dropping a folder together with a file inside it is an easy accident
        // and must not produce the same file twice.
        FileScanner::Options options;
        const QList<MediaFile> results =
            FileScanner::scan({dir.path(), photo, dir.path()}, options);
        QCOMPARE(results.size(), 1);
    }

    // --- MetadataReader ------------------------------------------------------

    void parsesExifDateTimeForms() {
        QCOMPARE(MetadataReader::parseDateTime("2025:11:28 19:30:10"),
                 QDateTime(QDate(2025, 11, 28), QTime(19, 30, 10)));

        QCOMPARE(MetadataReader::parseDateTime("2025:11:28 19:30:10.250"),
                 QDateTime(QDate(2025, 11, 28), QTime(19, 30, 10)));

        const QDateTime withOffset =
            MetadataReader::parseDateTime("2025:11:28 19:30:10-03:00");
        QVERIFY(withOffset.isValid());
        QCOMPARE(withOffset.offsetFromUtc(), -3 * 3600);
        QCOMPARE(withOffset.toUTC().time(), QTime(22, 30, 10));

        const QDateTime utc = MetadataReader::parseDateTime("2025:11:28 22:30:10Z");
        QVERIFY(utc.isValid());
        QCOMPARE(utc.offsetFromUtc(), 0);
    }

    void rejectsUnusableDateValues() {
        // Cameras leave this behind constantly. Parsed naively it becomes a real
        // date around year zero and sorts to the top of the grid as if genuine.
        QVERIFY(!MetadataReader::parseDateTime("0000:00:00 00:00:00").isValid());

        // QuickTime ContentCreateDate is often just a year.
        QVERIFY(!MetadataReader::parseDateTime("2025").isValid());

        QVERIFY(!MetadataReader::parseDateTime("").isValid());
        QVERIFY(!MetadataReader::parseDateTime("not a date").isValid());
        QVERIFY(!MetadataReader::parseDateTime("2025:13:45 99:99:99").isValid());
    }

    void captureTimePrefersTheRightTagPerKind() {
        QHash<QString, QString> tags;
        tags.insert("ExifIFD:DateTimeOriginal", "2025:11:28 19:30:10");
        tags.insert("QuickTime:CreateDate", "2025:11:28 22:30:10");
        tags.insert("System:FileModifyDate", "2026:09:01 09:22:18-03:00");

        QString source;
        const QDateTime photo =
            MetadataReader::pickCaptureTime(tags, MediaFile::Kind::Photo, &source);
        QCOMPARE(source, QString("ExifIFD:DateTimeOriginal"));
        QCOMPARE(photo.time(), QTime(19, 30, 10));

        // A video has no DateTimeOriginal; mvhd's CreateDate is the equivalent,
        // and picking the EXIF tag here would be a three-hour error.
        const QDateTime video =
            MetadataReader::pickCaptureTime(tags, MediaFile::Kind::Video, &source);
        QCOMPARE(source, QString("QuickTime:CreateDate"));
        QCOMPARE(video.time(), QTime(22, 30, 10));
    }

    void captureTimeFallsBackToTheFileDateLast() {
        QHash<QString, QString> tags;
        tags.insert("ExifIFD:DateTimeOriginal", "0000:00:00 00:00:00");  // unusable
        tags.insert("System:FileModifyDate", "2026:09:01 09:22:18-03:00");

        QString source;
        const QDateTime picked =
            MetadataReader::pickCaptureTime(tags, MediaFile::Kind::Photo, &source);
        QVERIFY(picked.isValid());
        QCOMPARE(source, QString("System:FileModifyDate"));
    }

    // --- DateChange / FilenameDateParser / DatePlanner -----------------------

    void shiftUsesCalendarDaysNotFixedSeconds() {
        DateChange change;
        change.mode = DateChange::Mode::Shift;
        change.days = 1;
        change.hours = 2;
        change.minutes = 3;
        change.seconds = 4;

        const QDateTime from(QDate(2025, 11, 28), QTime(19, 30, 10));
        QCOMPARE(change.shifted(from),
                 QDateTime(QDate(2025, 11, 29), QTime(21, 33, 14)));

        // Negative fields move backwards.
        DateChange back;
        back.mode = DateChange::Mode::Shift;
        back.hours = -3;
        QCOMPARE(back.shifted(from), QDateTime(QDate(2025, 11, 28), QTime(16, 30, 10)));
    }

    void noopDetectionCoversEveryMode() {
        QVERIFY(DateChange().isNoop());

        DateChange emptyShift;
        emptyShift.mode = DateChange::Mode::Shift;
        QVERIFY(emptyShift.isNoop());

        // A zero offset with a per-file increment is not a no-op: it is exactly
        // how a burst that shares one second gets spread into a sequence.
        emptyShift.incrementSeconds = 1;
        QVERIFY(!emptyShift.isNoop());

        DateChange absolute;
        absolute.mode = DateChange::Mode::Absolute;
        absolute.applyDate = false;
        absolute.applyTime = false;
        QVERIFY(absolute.isNoop());

        // Setting a filesystem stamp is a change even with no capture edit.
        DateChange filesystemOnly;
        filesystemOnly.setFileCreated = true;
        QVERIFY(!filesystemOnly.isNoop());
    }

    void parsesTheLibrarysFilenamePatterns() {
        // Every one of these comes from the folders this app was written for.
        const auto samsung = FilenameDateParser::parse("20230624_194503.jpg");
        QVERIFY(samsung.ok());
        QVERIFY(samsung.hasTime);
        QCOMPARE(samsung.dateTime, QDateTime(QDate(2023, 6, 24), QTime(19, 45, 3)));

        const auto pixel = FilenameDateParser::parse("PXL_20230624_194503123.mp4");
        QVERIFY(pixel.ok());
        QCOMPARE(pixel.dateTime, QDateTime(QDate(2023, 6, 24), QTime(19, 45, 3)));

        const auto dotted = FilenameDateParser::parse("2023-06-24 19.45.03.jpg");
        QVERIFY(dotted.ok());
        QCOMPARE(dotted.dateTime, QDateTime(QDate(2023, 6, 24), QTime(19, 45, 3)));

        // WhatsApp carries no time; midnight, and the caller is told.
        const auto whatsapp = FilenameDateParser::parse("IMG-20230624-WA0001.jpg");
        QVERIFY(whatsapp.ok());
        QVERIFY(!whatsapp.hasTime);
        QCOMPARE(whatsapp.dateTime.date(), QDate(2023, 6, 24));

        // The broken-clock files really in the library.
        const auto epoch = FilenameDateParser::parse("19800101_000030.JPG");
        QVERIFY(epoch.ok());
        QCOMPARE(epoch.dateTime, QDateTime(QDate(1980, 1, 1), QTime(0, 0, 30)));
    }

    void refusesToInventDatesFromArbitraryNumbers() {
        // The failure mode that matters: a loose parser reads "2020" out of a
        // sequence number and silently sets a whole folder to 1 January.
        QVERIFY(!FilenameDateParser::parse("IMG_2020.jpg").ok());
        QVERIFY(!FilenameDateParser::parse("DSC00123.jpg").ok());
        QVERIFY(!FilenameDateParser::parse("holiday.jpg").ok());

        // Four digits that are not a plausible year.
        QVERIFY(!FilenameDateParser::parse("12340101_000000.jpg").ok());

        // Impossible calendar values.
        QVERIFY(!FilenameDateParser::parse("20231345_000000.jpg").ok());

        // A dated folder must not decide the date of what is inside it.
        QVERIFY(!FilenameDateParser::parse("/photos/2023-06-24/holiday.jpg").ok());
    }

    void plannerSkipsWhatItCannotAnswerFor() {
        QList<MediaFile> files;

        MediaFile dated;
        dated.path = "a.jpg";
        dated.kind = MediaFile::Kind::Photo;
        dated.captureTime = QDateTime(QDate(2025, 1, 1), QTime(12, 0, 0));
        files << dated;

        MediaFile undated;  // metadata read, but the file simply has no date
        undated.path = "b.jpg";
        undated.kind = MediaFile::Kind::Photo;
        files << undated;

        MediaFile unwritable;
        unwritable.path = "c.mkv";
        unwritable.kind = MediaFile::Kind::ReadOnly;
        unwritable.captureTime = QDateTime(QDate(2025, 1, 1), QTime(12, 0, 0));
        files << unwritable;

        DateChange shift;
        shift.mode = DateChange::Mode::Shift;
        shift.hours = 1;

        const QList<DatePlanner::Plan> plans = DatePlanner::plan(files, shift);
        QCOMPARE(plans.size(), 3);

        QVERIFY(plans.at(0).willChange);
        QCOMPARE(plans.at(0).newTime, QDateTime(QDate(2025, 1, 1), QTime(13, 0, 0)));

        // A relative change with nothing to be relative to must not invent one.
        QVERIFY(!plans.at(1).willChange);
        QVERIFY(!plans.at(1).skipReason.isEmpty());

        QVERIFY(!plans.at(2).willChange);
        QVERIFY(plans.at(2).skipReason.contains("cannot be written"));
    }

    void plannerIncrementsOnlyAcrossChangedFiles() {
        QList<MediaFile> files;
        for (int i = 0; i < 3; ++i) {
            MediaFile file;
            file.path = QString("burst%1.jpg").arg(i);
            file.kind = MediaFile::Kind::Photo;
            files << file;
        }
        // The middle one is unwritable, so it must not consume an increment and
        // leave a hole in the sequence.
        files[1].kind = MediaFile::Kind::ReadOnly;

        DateChange change;
        change.mode = DateChange::Mode::Absolute;
        change.date = QDate(2025, 11, 28);
        change.time = QTime(20, 0, 0);
        change.incrementSeconds = 10;

        const QList<DatePlanner::Plan> plans = DatePlanner::plan(files, change);
        QCOMPARE(plans.at(0).newTime, QDateTime(QDate(2025, 11, 28), QTime(20, 0, 0)));
        QVERIFY(!plans.at(1).willChange);
        QCOMPARE(plans.at(2).newTime, QDateTime(QDate(2025, 11, 28), QTime(20, 0, 10)));
    }

    void plannerKeepsTheHalfTheUserDidNotSet() {
        MediaFile file;
        file.path = "a.jpg";
        file.kind = MediaFile::Kind::Photo;
        file.captureTime = QDateTime(QDate(2007, 9, 3), QTime(14, 21, 13));

        // "Set the time, keep the date" - the two checkboxes in the original.
        DateChange timeOnly;
        timeOnly.mode = DateChange::Mode::Absolute;
        timeOnly.applyDate = false;
        timeOnly.time = QTime(9, 0, 0);

        const QList<DatePlanner::Plan> plans = DatePlanner::plan({file}, timeOnly);
        QCOMPARE(plans.at(0).newTime, QDateTime(QDate(2007, 9, 3), QTime(9, 0, 0)));
    }

    void onlyShiftCompoundsWhenExportedTwice() {
        // The whole reason the repeat warning is limited to one mode.
        //
        // Simulates a completed export by moving each file's capture time to
        // what was written, then re-planning the same change. Absolute and
        // FromFilename recompute an identical target, so the second pass reports
        // nothing to do and the Export button disables itself unaided. Shift
        // reads the stored value and moves it again.
        const auto exportThenReplan = [](const DateChange& change) {
            MediaFile file;
            file.path = "20230624_194503.jpg";
            file.kind = MediaFile::Kind::Photo;
            file.captureTime = QDateTime(QDate(2023, 6, 24), QTime(19, 45, 3));

            const QList<DatePlanner::Plan> first = DatePlanner::plan({file}, change);
            if (!first.at(0).willChange) return false;

            file.captureTime = first.at(0).newTime;  // the write landed
            return DatePlanner::plan({file}, change).at(0).willChange;
        };

        DateChange shift;
        shift.mode = DateChange::Mode::Shift;
        shift.hours = 2;
        QVERIFY(shift.isRelative());
        QVERIFY2(exportThenReplan(shift), "a shift must still be pending, hence the warning");

        DateChange absolute;
        absolute.mode = DateChange::Mode::Absolute;
        absolute.date = QDate(2025, 11, 28);
        absolute.time = QTime(20, 30, 10);
        QVERIFY(!absolute.isRelative());
        QVERIFY2(!exportThenReplan(absolute),
                 "setting an absolute date twice must be a no-op");

        DateChange fromName;
        fromName.mode = DateChange::Mode::FromFilename;
        QVERIFY(!fromName.isRelative());
        QVERIFY2(!exportThenReplan(fromName),
                 "the filename did not change, so neither should the date");
    }

    // --- TagRecipe -----------------------------------------------------------

    void recipeWritesEveryDateTagFromOneValue() {
        // The invariant. The source 9.8 GB video has QuickTime:ModifyDate three
        // hours out of step with its own CreateDate precisely because something
        // wrote them separately.
        MediaFile video;
        video.path = "clip.mp4";
        video.kind = MediaFile::Kind::Video;

        const QDateTime when(QDate(2025, 11, 28), QTime(20, 30, 10));
        const QStringList args =
            TagRecipe::forFile(video, when, TagRecipe::Options()).arguments();

        const QString expected = "=2025:11:28 20:30:10";
        for (const QString& tag : TagRecipe::videoDateTags()) {
            QVERIFY2(args.contains("-" + tag + expected),
                     qPrintable("missing or divergent: " + tag));
        }
    }

    void recipeAppliesQuickTimeUtcToVideoOnly() {
        const QDateTime when(QDate(2025, 11, 28), QTime(20, 30, 10));

        MediaFile video;
        video.kind = MediaFile::Kind::Video;
        video.path = "clip.mp4";
        QVERIFY(TagRecipe::forFile(video, when, TagRecipe::Options())
                    .arguments()
                    .contains("QuickTimeUTC=1"));

        // A JPEG has no QuickTime atoms; the option would be noise, and mixing
        // it in is why batches have to be grouped by kind.
        MediaFile photo;
        photo.kind = MediaFile::Kind::Photo;
        photo.path = "a.jpg";
        QVERIFY(!TagRecipe::forFile(photo, when, TagRecipe::Options())
                     .arguments()
                     .contains("QuickTimeUTC=1"));

        TagRecipe::Options literal;
        literal.quickTimeUtc = false;
        QVERIFY(!TagRecipe::forFile(video, when, literal)
                     .arguments()
                     .contains("QuickTimeUTC=1"));
    }

    void recipeChoosesInPlaceOrDestination() {
        MediaFile photo;
        photo.kind = MediaFile::Kind::Photo;
        photo.path = "a.jpg";
        const QDateTime when(QDate(2025, 11, 28), QTime(20, 30, 10));

        QVERIFY(TagRecipe::forFile(photo, when, TagRecipe::Options())
                    .arguments()
                    .contains("-overwrite_original"));

        TagRecipe::Options toFolder;
        toFolder.destinationDirectory = QDir::tempPath();
        const QStringList args = TagRecipe::forFile(photo, when, toFolder).arguments();
        QVERIFY(args.contains("-o"));
        // -o and -overwrite_original together make no sense; ExifTool would be
        // asked to both copy and replace.
        QVERIFY(!args.contains("-overwrite_original"));
    }

    void recipeIsEmptyWhenThereIsNothingToWrite() {
        MediaFile readOnly;
        readOnly.kind = MediaFile::Kind::ReadOnly;
        readOnly.path = "a.mkv";
        QVERIFY(TagRecipe::forFile(readOnly, QDateTime::currentDateTime(),
                                   TagRecipe::Options())
                    .isEmpty());

        MediaFile photo;
        photo.kind = MediaFile::Kind::Photo;
        photo.path = "a.jpg";
        QVERIFY(TagRecipe::forFile(photo, QDateTime(), TagRecipe::Options()).isEmpty());
    }

    // --- PreflightCheck ------------------------------------------------------

    void preflightRejectsWhatCannotBeWritten() {
        MediaFile missing;
        missing.path = "D:/definitely/not/here.jpg";
        missing.kind = MediaFile::Kind::Photo;
        const PreflightCheck::Result gone = PreflightCheck::inspect(missing);
        QCOMPARE(gone.verdict, PreflightCheck::Verdict::Missing);
        QVERIFY(gone.blocks());
        QVERIFY(!gone.explanation.isEmpty());

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString mkv = dir.filePath("movie.mkv");
        QFile file(mkv);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("x");
        file.close();

        MediaFile readOnly;
        readOnly.path = mkv;
        readOnly.kind = MediaFile::kindForPath(mkv);
        QCOMPARE(PreflightCheck::inspect(readOnly).verdict,
                 PreflightCheck::Verdict::UnsupportedFormat);
    }

    void preflightPassesAnOrdinaryPhoto() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString photo = dir.filePath("a.jpg");
        QVERIFY(writeBlankJpeg(photo));

        MediaFile file;
        file.path = photo;
        file.kind = MediaFile::Kind::Photo;
        const PreflightCheck::Result result = PreflightCheck::inspect(file);
        QVERIFY(!result.blocks());
        QVERIFY(result.explanation.isEmpty());
    }

    void preflightSpotsAFragmentedContainer() {
        // A minimal MP4 whose top level carries a moof box. WriteQuickTime.pl
        // refuses those outright, and discovering it mid-batch is exactly what
        // pre-flight exists to prevent.
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath("fragmented.mp4");

        QFile out(path);
        QVERIFY(out.open(QIODevice::WriteOnly));
        out.write(atom("ftyp", QByteArray("isom\0\0\002\0", 8)));
        out.write(atom("moov", QByteArray(32, '\0')));
        out.write(atom("moof", QByteArray(16, '\0')));
        out.close();

        MediaFile file;
        file.path = path;
        file.kind = MediaFile::Kind::Video;
        file.sizeBytes = QFileInfo(path).size();

        const PreflightCheck::Result result = PreflightCheck::inspect(file);
        QCOMPARE(result.verdict, PreflightCheck::Verdict::FragmentedContainer);
    }

    void preflightIgnoresStcoBelowFourGigabytes() {
        // Every small MP4 has a 32-bit stco. Flagging those would block the
        // whole library, so the check only applies past the 4 GB mark.
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath("small.mp4");

        QByteArray stbl = atom("stco", QByteArray(16, '\0'));
        QByteArray minf = atom("minf", atom("stbl", stbl));
        QByteArray moov = atom("moov", atom("trak", atom("mdia", minf)));

        QFile out(path);
        QVERIFY(out.open(QIODevice::WriteOnly));
        out.write(atom("ftyp", QByteArray("isom\0\0\002\0", 8)));
        out.write(moov);
        out.close();

        MediaFile file;
        file.path = path;
        file.kind = MediaFile::Kind::Video;
        file.sizeBytes = QFileInfo(path).size();

        QVERIFY(!PreflightCheck::inspect(file).blocks());
    }

    void spaceCheckMeasuresTheLargestFileInPlace() {
        // In place, ExifTool writes one temporary at a time, so the peak demand
        // is the biggest single file - not the sum, which would refuse batches
        // that fit perfectly well.
        QList<MediaFile> files;
        for (qint64 size : {1000LL, 5000LL, 2000LL}) {
            MediaFile file;
            file.path = QDir::tempPath() + "/x.jpg";
            file.sizeBytes = size;
            files << file;
        }

        const PreflightCheck::SpaceCheck inPlace =
            PreflightCheck::checkSpace(files, QString());
        QCOMPARE(inPlace.required, 5000LL);

        const PreflightCheck::SpaceCheck toFolder =
            PreflightCheck::checkSpace(files, QDir::tempPath());
        QCOMPARE(toFolder.required, 8000LL);
    }

    void plannerRefusesFilesPreflightBlocked() {
        MediaFile file;
        file.path = "big.mp4";
        file.kind = MediaFile::Kind::Video;
        file.captureTime = QDateTime(QDate(2025, 1, 1), QTime(12, 0, 0));
        file.preflightProblem = "over 4 GB with 32-bit offsets — remux required";

        DateChange shift;
        shift.mode = DateChange::Mode::Shift;
        shift.hours = 1;

        const QList<DatePlanner::Plan> plans = DatePlanner::plan({file}, shift);
        QVERIFY2(!plans.at(0).willChange,
                 "offering a new date for a file that cannot be written is a lie");
        QCOMPARE(plans.at(0).skipReason, file.preflightProblem);
    }

    // --- RenameMask ----------------------------------------------------------

    void renameMaskTranslatesTheOriginalNotation() {
        // The mask the original tool ships with. Date components are substituted
        // here; %%f, %%-c and %%e survive as ExifTool's own tokens.
        const RenameMask mask(RenameMask::defaultMask());
        QVERIFY2(mask.isValid(), qPrintable(mask.error()));

        // The mask goes to ExifTool untouched: it *is* a -d format. Emitting a
        // pre-substituted string instead produced
        // "Invalid tag name ... Use '=' not '<'" and renamed nothing.
        QCOMPARE(mask.dateFormat(), RenameMask::defaultMask());

        const QDateTime when(QDate(2026, 8, 30), QTime(16, 36, 6));

        // The preview is where the C++ substitution still earns its place.
        QCOMPARE(mask.preview(when, "20260830_163606.JPG"),
                 QString("2026-08-30 16-36-06 - 20260830_163606.JPG"));
    }

    void renameMaskRejectsMasksThatWouldDamageFiles() {
        // Dropping the extension is obvious afterwards and invisible before.
        const RenameMask noExtension("%Y-%m-%d");
        QVERIFY(!noExtension.isValid());
        QVERIFY(noExtension.error().contains("extension"));

        // A path separator would send files somewhere else entirely.
        QVERIFY(!RenameMask("%Y/%m.%%e").isValid());

        // A typo that silently produced identical names for a whole folder is
        // the worst outcome, so unknown tokens are refused rather than ignored.
        const RenameMask typo("%Q-%%f.%%e");
        QVERIFY(!typo.isValid());
        QVERIFY(typo.error().contains("unknown"));

        QVERIFY(!RenameMask("").isValid());
        QVERIFY(!RenameMask("%Y%").isValid());
    }

    void renameMaskCoversTheDateTokens() {
        const QDateTime when(QDate(2026, 1, 5), QTime(9, 7, 3));
        const RenameMask mask("%Y %y %m %d %H %M %S.%%e");
        QVERIFY2(mask.isValid(), qPrintable(mask.error()));
        QCOMPARE(mask.preview(when, "original.jpg"),
                 QString("2026 26 01 05 09 07 03.jpg"));
    }

    void recipeRenamesAlongsideTheDateWrite() {
        MediaFile photo;
        photo.kind = MediaFile::Kind::Photo;
        photo.path = "a.jpg";
        const QDateTime when(QDate(2026, 8, 30), QTime(16, 36, 6));

        TagRecipe::Options options;
        options.renameMask = RenameMask::defaultMask();
        options.renameSourceTag = "CreateDate";
        const QStringList args = TagRecipe::forFile(photo, when, options).arguments();

        // -d carries the mask and -FileName< names the source tag. The date tags
        // are written in the same command, so CreateDate already holds the new
        // value by the time the name is built from it.
        const int dashD = args.indexOf("-d");
        QVERIFY(dashD >= 0);
        QCOMPARE(args.at(dashD + 1), RenameMask::defaultMask());
        QVERIFY(args.contains("-FileName<CreateDate"));

        // One command, one rewrite: renaming as a second pass would mean reading
        // and writing a multi-gigabyte file twice.
        QVERIFY(args.contains("-EXIF:DateTimeOriginal=2026:08:30 16:36:06"));
    }

    void recipeAcceptsARenameWithNoDateChange() {
        // Renaming on its own is real work. An empty command here would make the
        // batch silently skip every file.
        MediaFile photo;
        photo.kind = MediaFile::Kind::Photo;
        photo.path = "a.jpg";

        TagRecipe::Options renameOnly;
        renameOnly.renameMask = RenameMask::defaultMask();
        // No date is being written, so the name comes from the very tag the grid
        // displayed - otherwise the preview and the result could differ.
        renameOnly.renameSourceTag = "ExifIFD:DateTimeOriginal";
        const ExifToolCommand command =
            TagRecipe::forFile(photo, QDateTime(), renameOnly);

        QVERIFY(!command.isEmpty());
        QVERIFY(command.arguments().contains("-FileName<ExifIFD:DateTimeOriginal"));
        // No date was decided, so none may be written.
        for (const QString& arg : command.arguments()) {
            QVERIFY2(!arg.startsWith("-EXIF:DateTimeOriginal="),
                     "a rename must not invent a date");
        }
    }

    // --- AppController, end to end -------------------------------------------
    //
    // These drive the whole pipeline the Export button drives - scan, read,
    // plan, recipe, write - with no UI involved. Extracting the controller layer
    // into AppLib is what makes them possible; while it lived in the executable
    // the destination-folder path could only be checked by hand.

    void controllerWritesCopiesToADestinationFolder() {
        const QString exe = exifToolForTests();
        if (exe.isEmpty()) QSKIP("no exiftool available");

        QTemporaryDir source;
        QTemporaryDir destination;
        QVERIFY(source.isValid() && destination.isValid());

        QStringList names;
        for (int i = 0; i < 3; ++i) {
            const QString name = QString("photo%1.jpg").arg(i);
            QVERIFY(writeBlankJpeg(QDir(source.path()).filePath(name)));
            names << name;
        }

        AppController controller;
        controller.setDestinationFolder(destination.path());
        controller.openPaths({source.path()});
        QTRY_COMPARE_WITH_TIMEOUT(controller.fileModel()->rowCount(), 3, 30000);
        QTRY_VERIFY_WITH_TIMEOUT(!controller.loading(), 60000);

        auto* dates = qobject_cast<DateChangeController*>(controller.dateChangeObject());
        QVERIFY(dates);
        dates->setProperty("mode", int(DateChangeController::Absolute));
        dates->setProperty("date", QDate(2026, 8, 30));
        dates->setProperty("time", QTime(16, 36, 6));
        QTRY_VERIFY(controller.canExport());

        QSignalSpy finished(&controller, &AppController::exportFinished);
        controller.startExport();
        QTRY_VERIFY_WITH_TIMEOUT(finished.count() == 1, 120000);
        QVERIFY2(!finished.first().at(1).toBool(),
                 qPrintable("export reported failures: " +
                            finished.first().at(0).toString()));

        // The copies exist, carry the new date, and the originals are untouched.
        for (const QString& name : names) {
            const QString copy = QDir(destination.path()).filePath(name);
            QVERIFY2(QFileInfo::exists(copy), qPrintable("missing copy: " + name));
            QVERIFY2(QFileInfo::exists(QDir(source.path()).filePath(name)),
                     qPrintable("original was consumed: " + name));
        }

        MetadataReader reader;
        QVERIFY(reader.start(exe));
        const QHash<QString, MediaMetadata> written =
            reader.read({QDir(destination.path()).filePath("photo0.jpg")});
        reader.stop();
        QCOMPARE(written.constBegin()->captureTime,
                 QDateTime(QDate(2026, 8, 30), QTime(16, 36, 6)));

        const QHash<QString, MediaMetadata> untouched = [&] {
            MetadataReader second;
            if (!second.start(exe)) return QHash<QString, MediaMetadata>();
            auto result = second.read({QDir(source.path()).filePath("photo0.jpg")});
            second.stop();
            return result;
        }();
        // The source has no EXIF at all, so its capture time can only come from
        // the filesystem. If a date had been written into it, the source tag
        // would be an EXIF one instead - which is the actual thing to assert,
        // since FileModifyDate is always present and always "valid".
        QCOMPARE(untouched.constBegin()->captureTimeSource,
                 QString("System:FileModifyDate"));
    }

    void controllerDeletesOriginalsOnlyWhenAsked() {
        const QString exe = exifToolForTests();
        if (exe.isEmpty()) QSKIP("no exiftool available");

        QTemporaryDir source;
        QTemporaryDir destination;
        QVERIFY(source.isValid() && destination.isValid());
        const QString original = QDir(source.path()).filePath("only.jpg");
        QVERIFY(writeBlankJpeg(original));

        AppController controller;
        controller.setDestinationFolder(destination.path());
        controller.setRemoveOriginal(true);
        controller.openPaths({source.path()});
        QTRY_COMPARE_WITH_TIMEOUT(controller.fileModel()->rowCount(), 1, 30000);
        QTRY_VERIFY_WITH_TIMEOUT(!controller.loading(), 60000);

        auto* dates = qobject_cast<DateChangeController*>(controller.dateChangeObject());
        dates->setProperty("mode", int(DateChangeController::Absolute));
        dates->setProperty("date", QDate(2026, 8, 30));
        dates->setProperty("time", QTime(16, 36, 6));
        QTRY_VERIFY(controller.canExport());

        QSignalSpy finished(&controller, &AppController::exportFinished);
        controller.startExport();
        QTRY_VERIFY_WITH_TIMEOUT(finished.count() == 1, 120000);

        QVERIFY(QFileInfo::exists(QDir(destination.path()).filePath("only.jpg")));
        QVERIFY2(!QFileInfo::exists(original),
                 "the original should have been removed once the copy succeeded");
    }

    void controllerInterpolatesFromNeighbouringFiles() {
        const QString exe = exifToolForTests();
        if (exe.isEmpty()) QSKIP("no exiftool available");

        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        // Three photos a minute apart. The outer two carry a position, the
        // middle one does not - the case the user described.
        struct Seed { const char* name; int minute; double lat; double lon; };
        const Seed seeds[] = {
            {"first.jpg", 0, -29.68, -53.80},
            {"middle.jpg", 1, 0.0, 0.0},
            {"last.jpg", 2, -29.70, -53.82},
        };

        ExifToolSession session;
        QVERIFY(session.start(exe));
        for (const Seed& seed : seeds) {
            const QString path = QDir(dir.path()).filePath(seed.name);
            QVERIFY(writeBlankJpeg(path));

            ExifToolCommand command;
            command.add("-overwrite_original")
                .setTag("EXIF:DateTimeOriginal",
                        QString("2026:08:30 19:%1:00").arg(seed.minute, 2, 10, QChar('0')))
                .addFile(path);
            if (seed.lat != 0.0) {
                command.setTag("GPSLatitude", QString::number(seed.lat, 'f', 6))
                    .setTag("GPSLatitudeRef", "S")
                    .setTag("GPSLongitude", QString::number(qAbs(seed.lon), 'f', 6))
                    .setTag("GPSLongitudeRef", "W");
            }
            const ExifToolResult seeded = session.run(command, 60000);
            QVERIFY2(seeded.ok, qPrintable(seeded.firstError()));
        }
        session.stop();

        AppController controller;
        controller.openPaths({dir.path()});
        QTRY_COMPARE_WITH_TIMEOUT(controller.fileModel()->rowCount(), 3, 30000);
        QTRY_VERIFY_WITH_TIMEOUT(!controller.loading(), 60000);

        controller.setGeoMode(AppController::GeoNeighbours);
        QTRY_VERIFY_WITH_TIMEOUT(controller.canExport(), 10000);

        QSignalSpy finished(&controller, &AppController::exportFinished);
        controller.startExport();
        QTRY_VERIFY_WITH_TIMEOUT(finished.count() == 1, 120000);
        QVERIFY2(!finished.first().at(1).toBool(),
                 qPrintable(finished.first().at(0).toString()));

        // The middle file should now sit between the two anchors, and the
        // anchors themselves must be untouched.
        MetadataReader reader;
        QVERIFY(reader.start(exe));
        const QHash<QString, MediaMetadata> after = reader.read({
            QDir(dir.path()).filePath("first.jpg"),
            QDir(dir.path()).filePath("middle.jpg"),
            QDir(dir.path()).filePath("last.jpg"),
        });
        reader.stop();

        const GeoPoint middle =
            after.value(QDir(dir.path()).filePath("middle.jpg")).position;
        QVERIFY2(middle.isValid(), "the middle file should have been given a position");
        QVERIFY(middle.latitude < -29.68 && middle.latitude > -29.70);
        QVERIFY(middle.longitude < -53.80 && middle.longitude > -53.82);

        const GeoPoint anchor =
            after.value(QDir(dir.path()).filePath("first.jpg")).position;
        QVERIFY2(qAbs(anchor.latitude - (-29.68)) < 1e-4,
                 "a file that already had a position must not be moved");
    }

    void removeOriginalIsIgnoredWithoutADestination() {
        // In place there is no separate original to remove, and honouring the
        // flag would delete the file that was just written.
        AppController controller;
        controller.setRemoveOriginal(true);
        QVERIFY(!controller.removeOriginal());

        controller.setDestinationFolder(QDir::tempPath());
        QVERIFY(controller.removeOriginal());
    }

    // --- GeoPlace / PlaceLookup ----------------------------------------------

    void geoPlaceNamesTheMostSpecificThingItKnows() {
        GeoPlace place;
        place.country = "Brazil";
        QCOMPARE(place.shortName(), QString("Brazil"));

        place.region = "Rio Grande do Sul";
        QCOMPARE(place.shortName(), QString("Rio Grande do Sul"));

        place.city = "Santa Maria";
        QCOMPARE(place.shortName(), QString("Santa Maria"));

        // Joining them would fill the tile's one line with the part that
        // identifies nothing, and elide away the part that does.
        QCOMPARE(place.displayName(),
                 QString("Santa Maria, Rio Grande do Sul, Brazil"));
    }

    void geoPlaceDisplayNameDropsRepeats() {
        // City and region carrying the same name is common - "Tokyo, Tokyo".
        GeoPlace place;
        place.city = "Tokyo";
        place.region = "Tokyo";
        place.country = "Japan";
        QCOMPARE(place.displayName(), QString("Tokyo, Japan"));
    }

    void geoPlaceSaysNearWhenTheMatchIsFarAway() {
        GeoPlace close;
        close.city = "Santa Maria";
        close.distanceKm = 0.48;
        QCOMPARE(close.shortName(), QString("Santa Maria"));

        // Past the threshold the city names a direction, not a location, and
        // saying so is the difference between a hint and a false claim.
        GeoPlace far = close;
        far.distanceKm = 42.0;
        QCOMPARE(far.shortName(), QString("near Santa Maria"));
    }

    void placeLookupParsesThePipeFormat() {
        const GeoPlace place = PlaceLookup::parseLine(
            "Santa Maria|Rio Grande do Sul|Santa Maria|BR|Brazil|"
            "America/Sao_Paulo|0.48 km");
        QCOMPARE(place.city, QString("Santa Maria"));
        QCOMPARE(place.countryCode, QString("BR"));
        QCOMPARE(place.timeZone, QString("America/Sao_Paulo"));
        QCOMPARE(place.distanceKm, 0.48);
        QVERIFY(place.isValid());
    }

    void placeLookupTreatsDashAsAbsent() {
        // -f makes ExifTool print a bare "-" for every tag it cannot fill, which
        // is what distinguishes "no match" from "the command failed".
        const GeoPlace place = PlaceLookup::parseLine("-|-|-|-|-|-|-");
        QVERIFY(!place.isValid());
        QVERIFY(place.city.isEmpty());
        QCOMPARE(place.distanceKm, -1.0);

        // A short line is a reply that was cut off, not an empty result.
        QVERIFY(!PlaceLookup::parseLine("Santa Maria|Brazil").isValid());
    }

    void placeLookupCacheKeyRoundsToAboutAKilometre() {
        GeoPoint point;
        point.latitude = -29.68831;
        point.longitude = -53.80832;
        QCOMPARE(PlaceLookup::cacheKey(point), QString("-29.69,-53.81"));

        // Points inside one cell share a key. Points either side of a cell
        // boundary do not, however close together they are - rounding to a grid
        // bounds how many lookups a batch can cost, it does not promise that
        // neighbours collapse into one.
        GeoPoint sameCell = point;
        sameCell.latitude = -29.68912;
        sameCell.longitude = -53.80901;
        QCOMPARE(PlaceLookup::cacheKey(sameCell), PlaceLookup::cacheKey(point));

        // What the cache is actually for: a town's worth of photos costs a
        // handful of lookups instead of one per file. Sixty positions scattered
        // over roughly three kilometres collapse to a fraction of that.
        QSet<QString> keys;
        for (int i = 0; i < 60; ++i) {
            GeoPoint spread;
            spread.latitude = -29.6883 + (i % 10) * 0.003;
            spread.longitude = -53.8083 + (i / 10) * 0.003;
            keys.insert(PlaceLookup::cacheKey(spread));
        }
        QVERIFY2(keys.size() <= 24, qPrintable(QString::number(keys.size())));
    }

    void placeLookupResolvesACoordinateWithNoFileInvolved() {
        const QString exifTool = exifToolForTests();
        if (exifTool.isEmpty()) QSKIP("no ExifTool available");

        ExifToolSession session;
        QString error;
        QVERIFY2(session.start(exifTool, &error), qPrintable(error));

        PlaceLookup lookup(&session);
        GeoPoint santaMaria;
        santaMaria.latitude = -29.6883;
        santaMaria.longitude = -53.8083;

        const GeoPlace place = lookup.resolve(santaMaria);
        QVERIFY2(place.isValid(), "Geolocation.dat should ship with ExifTool");
        QCOMPARE(place.city, QString("Santa Maria"));
        QCOMPARE(place.countryCode, QString("BR"));
        // The timezone is the only way the app can know a file's real offset
        // rather than assuming the machine's.
        QCOMPARE(place.timeZone, QString("America/Sao_Paulo"));

        // Second call must not go near ExifTool again.
        QCOMPARE(lookup.cacheSize(), 1);
        QCOMPARE(lookup.resolve(santaMaria).city, QString("Santa Maria"));
        QCOMPARE(lookup.cacheSize(), 1);
    }

    void placeLookupRefusesAMatchThatIsTooFarAway() {
        const QString exifTool = exifToolForTests();
        if (exifTool.isEmpty()) QSKIP("no ExifTool available");

        ExifToolSession session;
        QString error;
        QVERIFY2(session.start(exifTool, &error), qPrintable(error));

        PlaceLookup lookup(&session);

        // The database answers with the nearest city however absurd the
        // distance: measured against 13.59, the middle of the South Atlantic
        // returns Tristan da Cunha at 1163 km. Without the cap the grid would
        // label an ocean photo with a town on another continent.
        GeoPoint openSea;
        openSea.latitude = -35.0;
        openSea.longitude = -25.0;
        QVERIFY(!lookup.resolve(openSea).isValid());

        // Raising the cap past that distance brings the same answer back, which
        // is what proves the cap is doing the work rather than the lookup
        // simply failing.
        lookup.setMaxDistanceKm(2000);
        QVERIFY(lookup.resolve(openSea).isValid());
    }

    void placeLookupNamesAVideoPosition() {
        const QString exifTool = exifToolForTests();
        if (exifTool.isEmpty()) QSKIP("no ExifTool available");

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString clip = QDir(dir.path()).filePath("clip.mp4");
        QVERIFY(writeMinimalMp4(clip));

        ExifToolSession session;
        QString error;
        QVERIFY2(session.start(exifTool, &error), qPrintable(error));

        // Written the way the app writes it: every atom in videoGpsTags().
        GeoPoint position;
        position.latitude = -29.6883;
        position.longitude = -53.8083;
        ExifToolCommand write;
        for (const QString& tag : GeoTagRecipe::videoGpsTags()) {
            write.setTag(tag, GeoTagRecipe::formatCoordinates(position));
        }
        write.add("-overwrite_original").addFile(clip);
        const ExifToolResult written = session.run(write);
        QVERIFY2(written.ok, qPrintable(written.stdErr));

        // The whole chain a video takes through the grid: QuickTime GPS is not
        // in the EXIF tags a photo uses, so the reader has its own path for it,
        // and the place name has to come out the same either way.
        MetadataReader reader;
        QVERIFY2(reader.start(exifTool, &error), qPrintable(error));
        const MediaMetadata metadata = reader.read({clip}).value(clip);
        QVERIFY2(metadata.position.isValid(), qPrintable(metadata.error));
        QCOMPARE(qRound(metadata.position.latitude * 100), -2969);

        const QHash<QString, GeoPlace> places = reader.resolvePlaces({metadata.position});
        const GeoPlace place =
            places.value(PlaceLookup::cacheKey(metadata.position));
        QCOMPARE(place.city, QString("Santa Maria"));
    }

    // --- design tokens -------------------------------------------------------

    void themeColoursFollowTheScheme() {
        // The reason the literals had to go. "#d9534f" was a red chosen against
        // a dark window; on a light one it is close to unreadable. The WinUI
        // system fill colours are two different colours per role, not one at two
        // lightnesses, so they cannot be derived from each other.
        //
        // Tested through the static form, not by switching the scheme: the
        // offscreen platform ctest runs on ignores setColorScheme() outright, so
        // anything reached only through QStyleHints cannot be checked here.
        QVERIFY(UiTheme::criticalFor(true) != UiTheme::criticalFor(false));
        QVERIFY(UiTheme::cautionFor(true) != UiTheme::cautionFor(false));
        QVERIFY(UiTheme::successFor(true) != UiTheme::successFor(false));
        QVERIFY(UiTheme::attentionFor(true) != UiTheme::attentionFor(false));

        // Light text on a light fill is the failure this replaces, so the
        // on-accent colour has to invert with the scheme.
        QCOMPARE(UiTheme::textOnAccentFor(false), QColor(255, 255, 255));
        QCOMPARE(UiTheme::textOnAccentFor(true), QColor(0, 0, 0));

        // Secondary text is more opaque on dark than on light - the published
        // alphas, not a single value used for both.
        QVERIFY(UiTheme::textSecondaryOpacityFor(true) >
                UiTheme::textSecondaryOpacityFor(false));
        QVERIFY(UiTheme::textTertiaryOpacityFor(true) <
                UiTheme::textSecondaryOpacityFor(true));

        // The divider must never be opaque, or it draws a hard line across a
        // panel instead of a hairline.
        QVERIFY(UiTheme::dividerFor(true).alpha() < 255);
        QVERIFY(UiTheme::dividerFor(false).alpha() < 255);
    }

    void themeReadsTheSchemeWhenThePlatformHasOne() {
        UiTheme theme;
        QStyleHints* hints = QGuiApplication::styleHints();
        const Qt::ColorScheme original = hints->colorScheme();

        hints->setColorScheme(Qt::ColorScheme::Dark);
        if (hints->colorScheme() != Qt::ColorScheme::Dark) {
            QSKIP("this platform ignores setColorScheme (offscreen does)");
        }

        // Only reachable on a real platform: that the instance follows the hint,
        // and that the signal every QML binding hangs off actually fires.
        QVERIFY(theme.isDark());
        QCOMPARE(theme.critical(), UiTheme::criticalFor(true));

        QSignalSpy spy(&theme, &UiTheme::schemeChanged);
        hints->setColorScheme(Qt::ColorScheme::Light);
        QTRY_VERIFY_WITH_TIMEOUT(spy.count() >= 1, 5000);
        QVERIFY(!theme.isDark());

        hints->setColorScheme(original);
    }

    void themeSizesAreOnTheFluentRamp() {
        // 12 / 14 / 18 / 20 / 28 are the published Caption, Body, Body Large,
        // Subtitle and Title sizes. The old UI used 10, 11, 13 and 22 - none of
        // which are on the ramp.
        UiTheme theme;
        QCOMPARE(theme.captionSize(), 12);
        QCOMPARE(theme.bodySize(), 14);
        QCOMPARE(theme.subtitleSize(), 20);
        QCOMPARE(theme.titleSize(), 28);

        // 4 for a control, 8 for a surface, and nothing in between.
        QCOMPARE(theme.controlRadius(), 4);
        QCOMPARE(theme.surfaceRadius(), 8);

        // Spacing stays on the 4 px grid.
        for (int step : {theme.spacingXs(), theme.spacingS(), theme.spacingM(),
                         theme.spacingL(), theme.spacingXl()}) {
            QCOMPARE(step % 4, 0);
        }
    }

    // --- Metadata, Privacy, Filters ------------------------------------------

    void deletionsAreEmittedBeforeEveryWrite() {
        // The rule the whole Privacy section rests on. ExifTool applies
        // assignments in the order it receives them: measured on 13.59,
        // "-Copyright=kept -all=" leaves nothing behind while
        // "-all= -Copyright=kept" keeps it. Emitting them the wrong way round
        // would silently discard everything Metadata had just been told to
        // write, and the command would still exit 0.
        MediaFile photo;
        photo.path = "a.jpg";
        photo.kind = MediaFile::Kind::Photo;

        TagRecipe::Options options;
        options.privacy.stripAll = true;
        options.metadata.copyright = "(c) 2026 Me";

        const QStringList args = TagRecipe::forFile(photo, QDateTime(), options).arguments();
        const int wipe = args.indexOf("-all=");
        const int write = args.indexOf("-EXIF:Copyright=(c) 2026 Me");
        QVERIFY2(wipe >= 0, "the strip was not emitted at all");
        QVERIFY2(write >= 0, "the copyright was not emitted at all");
        QVERIFY2(wipe < write, "a write emitted before -all= is thrown away by it");
    }

    void strippingEverythingKeepsTheDateWhenAsked() {
        MediaFile photo;
        photo.path = "a.jpg";
        photo.kind = MediaFile::Kind::Photo;
        photo.captureTime = QDateTime(QDate(2024, 7, 14), QTime(9, 0, 0));

        TagRecipe::Options options;
        options.privacy.stripAll = true;
        options.privacy.keepDates = true;

        const QStringList args = TagRecipe::forFile(photo, QDateTime(), options).arguments();
        const int wipe = args.indexOf("-all=");
        const int date = args.indexOf("-EXIF:DateTimeOriginal=2024:07:14 09:00:00");
        QVERIFY(wipe >= 0);
        QVERIFY2(date > wipe, "the date has to be rewritten after the strip, not before");

        // And off means off: nothing puts the date back.
        options.privacy.keepDates = false;
        const QStringList bare = TagRecipe::forFile(photo, QDateTime(), options).arguments();
        QVERIFY(!bare.contains("-EXIF:DateTimeOriginal=2024:07:14 09:00:00"));
    }

    void videoKeywordsGoOnlyWhereTheTagExists() {
        // "Sorry, ItemList:Keywords doesn't exist or isn't writable" is a
        // warning with no [minor] prefix, so under this project's success rule
        // it fails the whole file. Measured: Keywords lives in Keys, not in
        // UserData or ItemList.
        const QStringList video = TagRecipe::keywordTags(true);
        QVERIFY(video.contains("Keys:Keywords"));
        QVERIFY2(!video.contains("ItemList:Keywords"), "this tag does not exist");
        QVERIFY2(!video.contains("UserData:Keywords"), "this tag does not exist");

        // The fields that do exist everywhere still get all the groups.
        QVERIFY(TagRecipe::copyrightTags(true).contains("UserData:Copyright"));
        QVERIFY(TagRecipe::copyrightTags(true).contains("ItemList:Copyright"));
    }

    void everyMetadataTagThisAppWritesIsActuallyWritable() {
        // The set above is only right until ExifTool changes. Rather than trust
        // the comments, write every tag to a real file of each kind and let a
        // severe warning fail the test - which is exactly what would happen to
        // a user's batch.
        const QString exifTool = exifToolForTests();
        if (exifTool.isEmpty()) QSKIP("no ExifTool available");

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        ExifToolSession session;
        QString error;
        QVERIFY2(session.start(exifTool, &error), qPrintable(error));

        for (const bool isVideo : {false, true}) {
            const QString path =
                QDir(dir.path()).filePath(isVideo ? "clip.mp4" : "photo.jpg");
            if (isVideo) {
                QVERIFY(writeMinimalMp4(path));
            } else {
                QVERIFY(writeBlankJpeg(path));
            }

            ExifToolCommand command;
            const QStringList sets = TagRecipe::copyrightTags(isVideo) +
                                     TagRecipe::creatorTags(isVideo) +
                                     TagRecipe::creditTags(isVideo) +
                                     TagRecipe::captionTags(isVideo) +
                                     TagRecipe::keywordTags(isVideo);
            for (const QString& tag : sets) command.setTag(tag, "x");
            command.add("-overwrite_original").addFile(path);

            const ExifToolResult result = session.run(command);
            QVERIFY2(result.ok, qPrintable(QString("%1: %2")
                                               .arg(isVideo ? "video" : "photo")
                                               .arg(result.stdErr)));

            // A removal list is exactly as dangerous as a write list: naming a
            // tag that does not exist is the same severe warning and fails the
            // same whole file. This caught `UserData:GPSLatitude`, which looks
            // as though it should exist and does not.
            ExifToolCommand deletions;
            for (const QString& tag : TagRecipe::cameraIdentityTags(isVideo)) {
                deletions.setTag(tag, QString());
            }
            deletions.add(TagRecipe::gpsRemovalArguments(isVideo));
            deletions.add("-overwrite_original").addFile(path);

            const ExifToolResult removed = session.run(deletions);
            QVERIFY2(removed.ok, qPrintable(QString("%1 deletions: %2")
                                                .arg(isVideo ? "video" : "photo")
                                                .arg(removed.stdErr)));
        }
    }

    void strippingLocationClearsEveryPlaceItHides() {
        // -gps:all= leaves XMP-exif behind on a photo, and on a video it
        // updates nothing at all. Both measured; both would leave a position in
        // a file the user asked to have scrubbed.
        const QString exifTool = exifToolForTests();
        if (exifTool.isEmpty()) QSKIP("no ExifTool available");

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        ExifToolSession session;
        QString error;
        QVERIFY2(session.start(exifTool, &error), qPrintable(error));

        // Photo: EXIF GPS plus the XMP copy.
        const QString photo = QDir(dir.path()).filePath("gps.jpg");
        QVERIFY(writeBlankJpeg(photo));
        ExifToolCommand seedPhoto;
        seedPhoto.setTag("GPSLatitude", "-29.6883")
            .setTag("GPSLongitude", "-53.8083")
            .setTag("GPSLatitudeRef", "S")
            .setTag("GPSLongitudeRef", "W")
            .setTag("XMP:GPSLatitude", "-29.6883")
            .setTag("XMP:GPSLongitude", "-53.8083")
            .add("-overwrite_original")
            .addFile(photo);
        QVERIFY(session.run(seedPhoto).ok);

        MediaFile photoFile;
        photoFile.path = photo;
        photoFile.kind = MediaFile::Kind::Photo;
        TagRecipe::Options strip;
        strip.privacy.stripGps = true;
        QVERIFY(session.run(TagRecipe::forFile(photoFile, QDateTime(), strip)).ok);

        ExifToolCommand readPhoto;
        readPhoto.json().add("-G1").add("-a").tag("GPS*").addFile(photo);
        const QJsonObject left = session.run(readPhoto).json.first().toObject();
        for (const QString& key : left.keys()) {
            // Composite tags are derived on the fly, not stored.
            QVERIFY2(!key.startsWith("XMP") && !key.startsWith("GPS"),
                     qPrintable("survived the strip: " + key));
        }

        // Video: all three atoms.
        const QString clip = QDir(dir.path()).filePath("gps.mp4");
        QVERIFY(writeMinimalMp4(clip));
        ExifToolCommand seedVideo;
        for (const QString& tag : GeoTagRecipe::videoGpsTags(true)) {
            seedVideo.setTag(tag, "-29.688300 -53.808300");
        }
        seedVideo.add("-overwrite_original").addFile(clip);
        QVERIFY(session.run(seedVideo).ok);

        MediaFile videoFile;
        videoFile.path = clip;
        videoFile.kind = MediaFile::Kind::Video;
        QVERIFY(session.run(TagRecipe::forFile(videoFile, QDateTime(), strip)).ok);

        ExifToolCommand readVideo;
        readVideo.json().add("-G1").add("-a").tag("GPSCoordinates").addFile(clip);
        const QJsonObject rest = session.run(readVideo).json.first().toObject();
        for (const QString& key : rest.keys()) {
            QVERIFY2(!key.contains("GPSCoordinates"),
                     qPrintable("survived the strip: " + key));
        }
    }

    void filterDecidesTheGridAndTheBatchTogether() {
        MediaFile photo;
        photo.path = "a.jpg";
        photo.kind = MediaFile::Kind::Photo;
        photo.cameraMake = "Canon";
        photo.cameraModel = "Canon EOS 7D";
        photo.captureTime = QDateTime(QDate(2024, 7, 14), QTime(9, 0, 0));

        MediaFile video;
        video.path = "b.mp4";
        video.kind = MediaFile::Kind::Video;
        video.cameraMake = "samsung";
        video.cameraModel = "SM-S918B";
        video.captureTime = QDateTime(QDate(2025, 1, 2), QTime(10, 0, 0));

        // A make already repeated inside the model must not be doubled.
        QCOMPARE(FileFilter::cameraOf(photo), QString("Canon EOS 7D"));
        QCOMPARE(FileFilter::cameraOf(video), QString("samsung SM-S918B"));

        FileFilter kinds;
        kinds.kinds = FileFilter::Kinds::VideosOnly;
        QVERIFY(!kinds.accepts(photo));
        QVERIFY(kinds.accepts(video));

        FileFilter camera;
        camera.camera = "Canon EOS 7D";
        QVERIFY(camera.accepts(photo));
        QVERIFY(!camera.accepts(video));

        FileFilter range;
        range.from = QDate(2024, 1, 1);
        range.to = QDate(2024, 12, 31);
        QVERIFY(range.accepts(photo));
        QVERIFY(!range.accepts(video));

        // A file with no date cannot satisfy a range - including it would put
        // files of unknown date into a batch restricted to avoid them.
        MediaFile undated = photo;
        undated.captureTime = QDateTime();
        QVERIFY(!range.accepts(undated));
        QVERIFY(FileFilter().accepts(undated));   // no filter accepts everything
    }

    void filteredFilesAreHiddenAndNotWritten() {
        const QString exifTool = exifToolForTests();
        if (exifTool.isEmpty()) QSKIP("no ExifTool available");

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QDir folder(dir.path());
        QVERIFY(writeBlankJpeg(folder.filePath("keep.jpg")));
        QVERIFY(writeBlankJpeg(folder.filePath("drop.jpg")));

        AppController controller;
        controller.openPaths({dir.path()});
        QTRY_COMPARE_WITH_TIMEOUT(controller.fileModel()->rowCount(), 2, 30000);
        QTRY_VERIFY_WITH_TIMEOUT(!controller.loading(), 60000);

        controller.setCopyright("(c) Me");   // something for every file to do
        auto* model = qobject_cast<FileGridModel*>(controller.fileModel());
        QVERIFY(model);
        QCOMPARE(model->buildBatch(TagRecipe::Options()).size(), 2);

        controller.setFilterName("keep");
        // Hidden from the grid...
        QCOMPARE(controller.visibleFiles()->rowCount(), 1);
        // ...and out of the batch, from the same decision.
        const QList<BatchRunner::Item> batch = model->buildBatch(TagRecipe::Options());
        QCOMPARE(batch.size(), 1);
        QVERIFY(batch.first().path.endsWith("keep.jpg"));

        controller.clearFilters();
        QCOMPARE(controller.visibleFiles()->rowCount(), 2);
        QCOMPARE(model->buildBatch(TagRecipe::Options()).size(), 2);
    }

    void keywordsAreParsedAndWrittenAsASet() {
        AppController controller;
        controller.setKeywords("  beach , family,, 2026 ");
        // Blanks dropped and everything trimmed, so a trailing comma while
        // typing cannot create an empty keyword.
        QCOMPARE(controller.keywords(), QString("beach, family, 2026"));

        MediaFile photo;
        photo.path = "a.jpg";
        photo.kind = MediaFile::Kind::Photo;
        TagRecipe::Options options;
        options.metadata.keywords = {"beach", "family"};

        const QStringList args = TagRecipe::forFile(photo, QDateTime(), options).arguments();
        // One assignment per keyword per tag: several in one command build the
        // list up, and the command as a whole replaces what the file had.
        QVERIFY(args.contains("-XMP-dc:Subject=beach"));
        QVERIFY(args.contains("-XMP-dc:Subject=family"));
        QVERIFY(args.contains("-IPTC:Keywords=beach"));
    }

    void anEmptyMetadataBoxChangesNothing() {
        MediaFile photo;
        photo.path = "a.jpg";
        photo.kind = MediaFile::Kind::Photo;

        TagRecipe::Options options;
        options.metadata.copyright = "";   // the user left it alone

        // Not "clear the copyright", and not a command at all.
        QVERIFY(TagRecipe::forFile(photo, QDateTime(), options).isEmpty());
    }

    // --- the map pin ---------------------------------------------------------

    void pinPlacesEveryFileThatHasNoPositionOfItsOwn() {
        const QString exifTool = exifToolForTests();
        if (exifTool.isEmpty()) QSKIP("no ExifTool available");

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QDir folder(dir.path());
        const QStringList names = {"a.jpg", "b.jpg", "c.jpg"};
        for (const QString& name : names) QVERIFY(writeBlankJpeg(folder.filePath(name)));

        // One of the three already knows where it was.
        ExifToolSession session;
        QString error;
        QVERIFY2(session.start(exifTool, &error), qPrintable(error));
        ExifToolCommand seed;
        seed.setTag("GPSLatitude", "-30.0346")
            .setTag("GPSLongitude", "-51.2177")
            .setTag("GPSLatitudeRef", "S")
            .setTag("GPSLongitudeRef", "W")
            .add("-overwrite_original")
            .addFile(folder.filePath("b.jpg"));
        QVERIFY2(session.run(seed).ok, "could not seed the anchor file");

        AppController controller;
        controller.openPaths({dir.path()});
        QTRY_COMPARE_WITH_TIMEOUT(controller.fileModel()->rowCount(), 3, 30000);
        QTRY_VERIFY_WITH_TIMEOUT(!controller.loading(), 60000);

        controller.setPin(-29.6883, -53.8083);
        QVERIFY(controller.hasPin());
        // Dropping a pin selects the mode too; otherwise it would sit there
        // looking set while changing nothing.
        QCOMPARE(controller.geoMode(), int(AppController::GeoManual));

        auto* model = qobject_cast<FileGridModel*>(controller.fileModel());
        QVERIFY(model);
        // Two placed, and the one that already had a position left alone.
        QCOMPARE(model->pendingGeoCount(), 2);
    }

    void pinNeedsNoTimestampsAtAll() {
        const QString exifTool = exifToolForTests();
        if (exifTool.isEmpty()) QSKIP("no ExifTool available");

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QDir folder(dir.path());
        const QStringList names = {"a.jpg", "b.jpg"};
        for (const QString& name : names) QVERIFY(writeBlankJpeg(folder.filePath(name)));

        AppController controller;
        controller.openPaths({dir.path()});
        QTRY_COMPARE_WITH_TIMEOUT(controller.fileModel()->rowCount(), 2, 30000);
        QTRY_VERIFY_WITH_TIMEOUT(!controller.loading(), 60000);

        // Interpolation needs anchors and times. A pin is a place, so neither
        // applies, and files whose only date is the filesystem's still get it.
        controller.setPin(-29.6883, -53.8083);
        auto* model = qobject_cast<FileGridModel*>(controller.fileModel());
        QVERIFY(model);
        QCOMPARE(model->pendingGeoCount(), 2);

        // And the batch actually carries the coordinates.
        const QList<BatchRunner::Item> batch = model->buildBatch(TagRecipe::Options());
        QCOMPARE(batch.size(), 2);
        QVERIFY(batch.first().command.arguments().contains("-GPSLatitude=-29.688300000"));
    }

    void clearingThePinStopsTheChange() {
        const QString exifTool = exifToolForTests();
        if (exifTool.isEmpty()) QSKIP("no ExifTool available");

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QVERIFY(writeBlankJpeg(QDir(dir.path()).filePath("a.jpg")));

        AppController controller;
        controller.openPaths({dir.path()});
        QTRY_COMPARE_WITH_TIMEOUT(controller.fileModel()->rowCount(), 1, 30000);
        QTRY_VERIFY_WITH_TIMEOUT(!controller.loading(), 60000);

        controller.setPin(-29.6883, -53.8083);
        auto* model = qobject_cast<FileGridModel*>(controller.fileModel());
        QVERIFY(model);
        QCOMPARE(model->pendingGeoCount(), 1);

        controller.clearPin();
        QVERIFY(!controller.hasPin());
        QCOMPARE(model->pendingGeoCount(), 0);
        QVERIFY(model->buildBatch(TagRecipe::Options()).isEmpty());
    }

    void mapMarkersGroupFilesByPositionRatherThanListingThem() {
        const QString exifTool = exifToolForTests();
        if (exifTool.isEmpty()) QSKIP("no ExifTool available");

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QDir folder(dir.path());
        const QStringList names = {"a.jpg", "b.jpg", "c.jpg", "d.jpg"};
        for (const QString& name : names) QVERIFY(writeBlankJpeg(folder.filePath(name)));

        ExifToolSession session;
        QString error;
        QVERIFY2(session.start(exifTool, &error), qPrintable(error));
        // Three within a few metres of each other, one in another city.
        for (int index = 0; index < names.size(); ++index) {
            const double latitude = (index == 3) ? -30.0346 : -29.6883 + index * 0.0001;
            const double longitude = (index == 3) ? -51.2177 : -53.8083;
            ExifToolCommand write;
            write.setTag("GPSLatitude", QString::number(latitude, 'f', 6))
                .setTag("GPSLongitude", QString::number(longitude, 'f', 6))
                .setTag("GPSLatitudeRef", "S")
                .setTag("GPSLongitudeRef", "W")
                .add("-overwrite_original")
                .addFile(folder.filePath(names.at(index)));
            QVERIFY(session.run(write).ok);
        }

        AppController controller;
        controller.openPaths({dir.path()});
        QTRY_COMPARE_WITH_TIMEOUT(controller.fileModel()->rowCount(), 4, 30000);
        QTRY_VERIFY_WITH_TIMEOUT(!controller.loading(), 60000);

        auto* model = qobject_cast<FileGridModel*>(controller.fileModel());
        QVERIFY(model);
        const QVariantList markers = model->positionMarkers();
        // Two places, not four files: one MapItemView delegate per file would
        // build thousands of items to draw a handful of dots.
        QCOMPARE(markers.size(), 2);

        int total = 0;
        for (const QVariant& entry : markers) total += entry.toMap().value("files").toInt();
        QCOMPARE(total, 4);

        // And the cap holds, or a large library would still build too many.
        QCOMPARE(model->positionMarkers(1).size(), 1);
    }

    // --- TrackLog / GeoResolver / SyntheticGpxWriter -------------------------

    void trackLogReadsGpxPoints() {
        const QByteArray gpx = gpxFixture({
            "<trkpt lat='-29.68' lon='-53.80'><ele>100</ele>"
            "<time>2026-08-30T19:38:00Z</time></trkpt>",
            "<trkpt lat='-29.69' lon='-53.81'><ele>120</ele>"
            "<time>2026-08-30T19:39:00Z</time></trkpt>",
        });

        QString error;
        const QList<GeoPoint> points = TrackLog::parseGpx(gpx, &error);
        QVERIFY2(error.isEmpty(), qPrintable(error));
        QCOMPARE(points.size(), 2);
        QCOMPARE(points.first().latitude, -29.68);
        QVERIFY(points.first().hasAltitude);
        QCOMPARE(points.first().altitude, 100.0);
        QCOMPARE(points.first().timestamp.toUTC(),
                 QDateTime(QDate(2026, 8, 30), QTime(19, 38, 0), QTimeZone::UTC));
    }

    void trackLogSortsAndRejectsUnusablePoints() {
        // Out of order, plus a point with no time and one at Null Island: a
        // track is not a promise that every line in it is a fix.
        const QByteArray gpx = gpxFixture({
            "<trkpt lat='-29.69' lon='-53.81'><time>2026-08-30T19:39:00Z</time></trkpt>",
            "<trkpt lat='-29.68' lon='-53.80'><time>2026-08-30T19:38:00Z</time></trkpt>",
            "<trkpt lat='-29.70' lon='-53.82'></trkpt>",
            "<trkpt lat='0' lon='0'><time>2026-08-30T19:40:00Z</time></trkpt>",
        });

        const QList<GeoPoint> points = TrackLog::parseGpx(gpx);
        QCOMPARE(points.size(), 2);
        QVERIFY2(points.at(0).timestamp < points.at(1).timestamp,
                 "callers may assume the anchors are in order");
    }

    void trackLogReportsBadInput() {
        QString error;
        QVERIFY(TrackLog::parseGpx("<gpx><unclosed>", &error).isEmpty());
        QVERIFY(!error.isEmpty());

        QVERIFY(TrackLog::parseGpx(gpxFixture({}), &error).isEmpty());
        QVERIFY(error.contains("no timestamped points"));

        // Formats only ExifTool understands still write; they just cannot be
        // previewed, and that has to be a distinct outcome from "broken".
        QVERIFY(!TrackLog::canPreview("track.kml"));
        QVERIFY(TrackLog::canPreview("track.GPX"));
    }

    void resolverInterpolatesBetweenAnchors() {
        const QDateTime start(QDate(2026, 8, 30), QTime(19, 38, 0), QTimeZone::UTC);
        QList<GeoPoint> anchors;
        for (int i = 0; i < 2; ++i) {
            GeoPoint p;
            p.latitude = -29.68 - i * 0.02;
            p.longitude = -53.80 - i * 0.02;
            p.timestamp = start.addSecs(i * 60);
            anchors << p;
        }

        const GeoResolver::Result middle =
            GeoResolver::resolve(anchors, start.addSecs(30));
        QVERIFY(middle.ok());
        QVERIFY(middle.interpolated);
        QCOMPARE(middle.position.latitude, -29.69);
    }

    void resolverExtrapolatesOnlyWithinTheWindow() {
        const QDateTime start(QDate(2026, 8, 30), QTime(19, 38, 0), QTimeZone::UTC);
        GeoPoint only;
        only.latitude = -29.68;
        only.longitude = -53.80;
        only.timestamp = start;

        // Just past the end of the track but inside the allowance: usable, and
        // flagged as not interpolated so the UI can say it is a guess.
        const GeoResolver::Result near =
            GeoResolver::resolve({only}, start.addSecs(600));
        QVERIFY(near.ok());
        QVERIFY(!near.interpolated);

        // Far past it: refused, with a reason a person can act on.
        const GeoResolver::Result far =
            GeoResolver::resolve({only}, start.addSecs(4 * 3600));
        QVERIFY(!far.ok());
        QVERIFY2(far.reason.contains("outside the track"), qPrintable(far.reason));
    }

    void resolverRefusesAGapItCannotSpan() {
        const QDateTime start(QDate(2026, 8, 30), QTime(19, 0, 0), QTimeZone::UTC);
        QList<GeoPoint> anchors;
        for (int i = 0; i < 2; ++i) {
            GeoPoint p;
            p.latitude = -29.68 - i;
            p.longitude = -53.80 - i;
            // Six hours apart: the device was off, and the midpoint is fiction.
            p.timestamp = start.addSecs(i * 6 * 3600);
            anchors << p;
        }

        const GeoResolver::Result result =
            GeoResolver::resolve(anchors, start.addSecs(3 * 3600));
        QVERIFY(!result.ok());
        QVERIFY2(result.reason.contains("gap"), qPrintable(result.reason));
    }

    void resolverNeedsADateToMatchAgainst() {
        GeoPoint anchor;
        anchor.latitude = -29.68;
        anchor.longitude = -53.80;
        anchor.timestamp = QDateTime::currentDateTimeUtc();

        const GeoResolver::Result result = GeoResolver::resolve({anchor}, QDateTime());
        QVERIFY(!result.ok());
        QVERIFY(result.reason.contains("no date"));
    }

    void syntheticGpxRoundTripsThroughTrackLog() {
        // The anchors go out as a GPX and come back as the same anchors. That is
        // what lets "interpolate between neighbours" reuse ExifTool's geotag
        // engine instead of reimplementing it.
        const QDateTime start(QDate(2026, 8, 30), QTime(19, 38, 0), QTimeZone::UTC);
        QList<GeoPoint> anchors;
        for (int i = 0; i < 3; ++i) {
            GeoPoint p;
            p.latitude = -29.68 - i * 0.01;
            p.longitude = -53.80 - i * 0.01;
            p.altitude = 100 + i;
            p.hasAltitude = true;
            p.timestamp = start.addSecs(i * 60);
            anchors << p;
        }

        const QByteArray gpx = SyntheticGpxWriter::build(anchors);
        QVERIFY(!gpx.isEmpty());

        QString error;
        const QList<GeoPoint> back = TrackLog::parseGpx(gpx, &error);
        QVERIFY2(error.isEmpty(), qPrintable(error));
        QCOMPARE(back.size(), anchors.size());
        for (int i = 0; i < back.size(); ++i) {
            QCOMPARE(back.at(i).timestamp.toUTC(), anchors.at(i).timestamp.toUTC());
            QVERIFY(qAbs(back.at(i).latitude - anchors.at(i).latitude) < 1e-8);
            QVERIFY(qAbs(back.at(i).altitude - anchors.at(i).altitude) < 1e-3);
        }
    }

    void syntheticGpxSkipsAnchorsItCannotUse() {
        GeoPoint good;
        good.latitude = -29.68;
        good.longitude = -53.80;
        good.timestamp = QDateTime::currentDateTimeUtc();

        GeoPoint noTime = good;
        noTime.timestamp = QDateTime();

        GeoPoint noPosition;
        noPosition.timestamp = QDateTime::currentDateTimeUtc();

        QCOMPARE(SyntheticGpxWriter::usableAnchorCount({good, noTime, noPosition}), 1);
        QVERIFY(SyntheticGpxWriter::build({noTime, noPosition}).isEmpty());
    }

    // --- GeoTagRecipe --------------------------------------------------------

    void recipeWritesVideoGpsToEveryAtom() {
        // The invariant. -geotag alone reaches ItemList and XMP; the cameras in
        // this library write UserData. Different atoms, and the requirement is
        // that Google Photos, Samsung Gallery and Windows Photos all read it.
        GeoPoint here;
        here.latitude = -29.68472;
        here.longitude = -53.80694;

        GeoTagRecipe::Options options;
        options.trackFile = "C:/tracks/day.gpx";
        const QStringList args =
            GeoTagRecipe::forFile("clip.mp4", true, here, options).arguments();

        for (const QString& tag : GeoTagRecipe::videoGpsTags()) {
            const QString expected = "-" + tag + "=" + GeoTagRecipe::formatCoordinates(here);
            QVERIFY2(args.contains(expected), qPrintable("missing atom: " + tag));
        }
        QVERIFY(args.contains("QuickTimeUTC=1"));
        // Video has to be matched against the QuickTime date, read the same way
        // it is written.
        QVERIFY(args.contains("-Geotime<QuickTime:CreateDate"));
    }

    void recipeWritesItemListItselfWhenNoTrackRuns() {
        // The gap this phase found. -geotag is what normally writes ItemList,
        // but interpolating from neighbours and dropping a pin both produce a
        // position with no track at all - so nothing ran, and the file came out
        // carrying two of the three atoms. Measured writable by assignment.
        GeoPoint here;
        here.latitude = -29.68472;
        here.longitude = -53.80694;
        const QString value = GeoTagRecipe::formatCoordinates(here);

        GeoTagRecipe::Options noTrack;   // trackFile deliberately empty
        const QStringList args =
            GeoTagRecipe::forFile("clip.mp4", true, here, noTrack).arguments();

        QVERIFY(!args.contains("-geotag"));
        const QStringList expected = {"UserData:GPSCoordinates",
                                      "Keys:GPSCoordinates",
                                      "ItemList:GPSCoordinates"};
        for (const QString& tag : expected) {
            QVERIFY2(args.contains("-" + tag + "=" + value), qPrintable("missing " + tag));
        }

        // With a track it stays out, so -geotag's own value survives: that one
        // carries altitude and a plain assignment cannot.
        GeoTagRecipe::Options withTrack;
        withTrack.trackFile = "C:/tracks/day.gpx";
        const QStringList tracked =
            GeoTagRecipe::forFile("clip.mp4", true, here, withTrack).arguments();
        QVERIFY(!tracked.contains("-ItemList:GPSCoordinates=" + value));
    }

    void pinnedVideoEndsUpWithAllThreeAtomsOnDisk() {
        // The argument-level test above proves what is asked for; this proves
        // what arrives. The requirement is that Google Photos, Samsung Gallery
        // and Windows Photos all read a pinned video, and each reads a
        // different atom.
        const QString exifTool = exifToolForTests();
        if (exifTool.isEmpty()) QSKIP("no ExifTool available");

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString clip = QDir(dir.path()).filePath("clip.mp4");
        QVERIFY(writeMinimalMp4(clip));

        GeoPoint pinned;
        pinned.latitude = -29.6883;
        pinned.longitude = -53.8083;

        MediaFile file;
        file.path = clip;
        file.kind = MediaFile::Kind::Video;

        TagRecipe::Options options;
        options.geoPosition = pinned;   // no track: this is the pin's shape
        const ExifToolCommand command = TagRecipe::forFile(file, QDateTime(), options);
        QVERIFY(!command.isEmpty());

        ExifToolSession session;
        QString error;
        QVERIFY2(session.start(exifTool, &error), qPrintable(error));
        const ExifToolResult written = session.run(command);
        QVERIFY2(written.ok, qPrintable(written.stdErr));

        ExifToolCommand read;
        read.json().add("-G1").add("-a").tag("GPSCoordinates").addFile(clip);
        const ExifToolResult back = session.run(read);
        QCOMPARE(back.json.size(), 1);
        const QJsonObject tags = back.json.first().toObject();

        const QStringList atoms = {"UserData:GPSCoordinates",
                                   "Keys:GPSCoordinates",
                                   "ItemList:GPSCoordinates"};
        for (const QString& atom : atoms) {
            QVERIFY2(tags.contains(atom), qPrintable("missing on disk: " + atom));
        }
    }

    void videoCoordinatesCarryNoAltitude() {
        // Measured against ExifTool 13.59: UserData:GPSCoordinates takes two
        // values and refuses three, whatever the precision - "lat lon alt"
        // answers "Error converting value ... (PrintConvInv)" and writes
        // nothing. This cost a failed batch to find, so it is pinned here.
        GeoPoint withAltitude;
        withAltitude.latitude = -29.688;
        withAltitude.longitude = -53.808;
        withAltitude.altitude = 116.0;
        withAltitude.hasAltitude = true;

        const QString formatted = GeoTagRecipe::formatCoordinates(withAltitude);
        QCOMPARE(formatted.count(QChar(' ')), 1);
        QVERIFY2(!formatted.contains("116"),
                 "altitude in this tag makes ExifTool reject the whole value");
    }

    void recipeLeavesPhotosToGeotag() {
        GeoPoint here;
        here.latitude = -29.68472;
        here.longitude = -53.80694;

        GeoTagRecipe::Options options;
        options.trackFile = "C:/tracks/day.gpx";
        const QStringList args =
            GeoTagRecipe::forFile("a.jpg", false, here, options).arguments();

        QVERIFY(args.contains("-geotag"));
        QVERIFY(args.contains("-Geotime<DateTimeOriginal"));
        // No QuickTime anything on a JPEG, and no QuickTimeUTC either - mixing
        // it in is why batches are grouped by kind.
        QVERIFY(!args.contains("QuickTimeUTC=1"));
        for (const QString& tag : GeoTagRecipe::videoGpsTags()) {
            QVERIFY(!args.contains("-" + tag + "=" + GeoTagRecipe::formatCoordinates(here)));
        }
    }

    void recipeCarriesTheTolerancesThroughToExifTool() {
        GeoTagRecipe::Options options;
        options.trackFile = "C:/tracks/day.gpx";
        options.maxInterpolationSecs = 900;
        options.maxExtrapolationSecs = 60;

        const QStringList args =
            GeoTagRecipe::forFile("a.jpg", false, GeoPoint(), options).arguments();
        // The preview applies these in GeoResolver; ExifTool has to apply the
        // same numbers or the two disagree about which files get a position.
        QVERIFY(args.contains("GeoMaxIntSecs=900"));
        QVERIFY(args.contains("GeoMaxExtSecs=60"));
    }

    void recipeIsEmptyWithNothingToGoOn() {
        QVERIFY(GeoTagRecipe::forFile("a.jpg", false, GeoPoint(), GeoTagRecipe::Options())
                    .isEmpty());
    }

    void batchTimeoutScalesWithFileSize() {
        // A small file must not inherit a multi-gigabyte allowance, and a 9.8 GB
        // one must not inherit a small file's.
        QCOMPARE(BatchRunner::timeoutForSize(0), 60000);
        QVERIFY(BatchRunner::timeoutForSize(9765989938LL) > 600000);
        QVERIFY(BatchRunner::timeoutForSize(9765989938LL) <= 3600000);
    }

    void captureTimeIsInvalidWhenNothingUsableExists() {
        QHash<QString, QString> tags;
        tags.insert("ExifIFD:DateTimeOriginal", "0000:00:00 00:00:00");

        QString source;
        QVERIFY(!MetadataReader::pickCaptureTime(tags, MediaFile::Kind::Photo, &source)
                     .isValid());
        QVERIFY(source.isEmpty());
    }

    // --- Watermark (Phase 8) -------------------------------------------------

    void watermarkSupportedFormatsAndFormatting() {
        QVERIFY(WatermarkRenderer::isSupported("photo.jpg"));
        QVERIFY(WatermarkRenderer::isSupported("IMAGE.JPEG"));
        QVERIFY(!WatermarkRenderer::isSupported("clip.mp4"));
        QVERIFY(!WatermarkRenderer::isSupported("graphic.png"));

        const QDateTime dt(QDate(2026, 9, 12), QTime(16, 30, 0));
        const QString formatted = WatermarkRenderer::formatText(
            "{date} - {caption} (c) {copyright}", dt, "Vacation", "Huilian", "Samsung S23");
        QCOMPARE(formatted, QString("2026-09-12 - Vacation (c) Huilian"));
    }

    void watermarkRendersOnImage() {
        QImage img(400, 300, QImage::Format_RGB32);
        img.fill(Qt::black);

        WatermarkRenderer::Options options;
        options.enabled = true;
        options.position = WatermarkRenderer::BottomRight;
        options.color = Qt::white;
        options.dropShadow = true;

        QVERIFY(WatermarkRenderer::render(img, options, "Test Watermark"));

        // Black image should now have white/shadow pixels in bottom right
        bool foundNonBlack = false;
        for (int y = 200; y < 300; ++y) {
            for (int x = 200; x < 400; ++x) {
                if (img.pixelColor(x, y) != Qt::black) {
                    foundNonBlack = true;
                    break;
                }
            }
            if (foundNonBlack) break;
        }
        QVERIFY2(foundNonBlack, "Watermark text should have drawn non-black pixels");
    }

    void watermarkAppliesToFileAndPreservesMetadata() {
        const QString exe = exifToolForTests();
        if (exe.isEmpty()) QSKIP("no exiftool available");

        QTemporaryDir source;
        QTemporaryDir destination;
        QVERIFY(source.isValid() && destination.isValid());

        const QString srcFile = QDir(source.path()).filePath("photo.jpg");
        QVERIFY(writeBlankJpeg(srcFile));

        // Seed original EXIF tags: Make and Artist
        ExifToolSession session;
        QVERIFY(session.start(exe));
        ExifToolCommand seed;
        seed.setTag("EXIF:Make", "CameraMaker")
            .setTag("EXIF:Artist", "OriginalArtist")
            .add("-overwrite_original")
            .addFile(srcFile);
        QVERIFY(session.run(seed).ok);
        session.stop();

        AppController controller;
        controller.setDestinationFolder(destination.path());
        controller.openPaths({source.path()});
        QTRY_COMPARE_WITH_TIMEOUT(controller.fileModel()->rowCount(), 1, 30000);
        QTRY_VERIFY_WITH_TIMEOUT(!controller.loading(), 60000);

        // Enable watermark and set date
        controller.setWatermarkEnabled(true);
        controller.setWatermarkText("Stamped {date}");

        auto* dates = qobject_cast<DateChangeController*>(controller.dateChangeObject());
        QVERIFY(dates);
        dates->setProperty("mode", int(DateChangeController::Absolute));
        dates->setProperty("date", QDate(2026, 9, 12));
        dates->setProperty("time", QTime(14, 0, 0));
        QTRY_VERIFY(controller.canExport());

        QSignalSpy finished(&controller, &AppController::exportFinished);
        controller.startExport();
        QTRY_VERIFY_WITH_TIMEOUT(finished.count() == 1, 120000);
        QVERIFY2(!finished.first().at(1).toBool(),
                 qPrintable("export failed: " + finished.first().at(0).toString()));

        const QString destFile = QDir(destination.path()).filePath("photo.jpg");
        QVERIFY(QFileInfo::exists(destFile));

        // Read destination file back and verify tags:
        // 1. Original Make preserved
        // 2. New date applied
        MetadataReader reader;
        QVERIFY(reader.start(exe));
        const QHash<QString, MediaMetadata> readMeta = reader.read({destFile});
        reader.stop();

        QVERIFY(!readMeta.isEmpty());
        const MediaMetadata meta = readMeta.value(destFile);
        QCOMPARE(meta.cameraMake, QString("CameraMaker"));
        QCOMPARE(meta.captureTime, QDateTime(QDate(2026, 9, 12), QTime(14, 0, 0)));
    }
};

int main(int argc, char* argv[]) {
    QGuiApplication app(argc, argv);

    // Redirect QSettings so the suite never touches the developer's real
    // configuration. Must happen before the first AppSettings call.
    QTemporaryDir settingsDir;
    if (settingsDir.isValid()) {
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, settingsDir.path());
    }

    ExifGuiEditorTests tests;
    return QTest::qExec(&tests, argc, argv);
}

#include "main_test.moc"
