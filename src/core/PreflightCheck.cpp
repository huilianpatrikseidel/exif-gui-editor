#include "PreflightCheck.h"

#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QStorageInfo>
#include <QtEndian>

namespace {

constexpr qint64 kFourGigabytes = 4LL * 1024 * 1024 * 1024;

// Reading the whole moov is fine - it is a few megabytes even for a feature
// film - but a corrupt size field should not turn into a gigabyte allocation.
constexpr qint64 kMaxMoovBytes = 128LL * 1024 * 1024;

quint32 fourCC(const char* code) {
    return (quint32(quint8(code[0])) << 24) | (quint32(quint8(code[1])) << 16) |
           (quint32(quint8(code[2])) << 8) | quint32(quint8(code[3]));
}

struct AtomHeader {
    quint32 type = 0;
    qint64 payloadSize = 0;  // excluding the header
    int headerBytes = 8;
    bool valid = false;
    bool extendsToEnd = false;
};

// One atom header: a 32-bit size and a four-character type, with size 1 meaning
// a 64-bit size follows and size 0 meaning "to the end of the file".
AtomHeader readHeader(QIODevice& device, qint64 bytesLeft) {
    AtomHeader header;
    if (bytesLeft < 8) return header;

    char buffer[16];
    if (device.read(buffer, 8) != 8) return header;

    const quint32 size32 = qFromBigEndian<quint32>(reinterpret_cast<uchar*>(buffer));
    header.type = qFromBigEndian<quint32>(reinterpret_cast<uchar*>(buffer) + 4);

    if (size32 == 1) {
        if (device.read(buffer + 8, 8) != 8) return header;
        const quint64 size64 =
            qFromBigEndian<quint64>(reinterpret_cast<uchar*>(buffer) + 8);
        if (size64 < 16) return header;
        header.headerBytes = 16;
        header.payloadSize = qint64(size64) - 16;
    } else if (size32 == 0) {
        header.extendsToEnd = true;
        header.payloadSize = bytesLeft - 8;
    } else if (size32 < 8) {
        return header;  // impossible; treat as corrupt rather than looping
    } else {
        header.payloadSize = qint64(size32) - 8;
    }

    header.valid = header.payloadSize >= 0 &&
                   header.payloadSize <= bytesLeft - header.headerBytes;
    return header;
}

// Depth-first search of a container's payload for any of `wanted`. Walking the
// structure rather than scanning bytes matters: a plain search for "stco" hits
// arbitrary media data, and this project has already seen a false positive
// twenty bytes from a real atom.
bool containsAtom(const QByteArray& payload, const QList<quint32>& wanted, int depth = 0) {
    if (depth > 8) return false;

    qint64 offset = 0;
    while (offset + 8 <= payload.size()) {
        const uchar* at = reinterpret_cast<const uchar*>(payload.constData()) + offset;
        const quint32 size32 = qFromBigEndian<quint32>(at);
        const quint32 type = qFromBigEndian<quint32>(at + 4);

        qint64 headerBytes = 8;
        qint64 total = size32;
        if (size32 == 1) {
            if (offset + 16 > payload.size()) return false;
            total = qint64(qFromBigEndian<quint64>(at + 8));
            headerBytes = 16;
        } else if (size32 == 0) {
            total = payload.size() - offset;
        }
        if (total < headerBytes || offset + total > payload.size()) return false;

        if (wanted.contains(type)) return true;

        // Only these carry children; descending into a sample table would waste
        // time interpreting binary data as atoms.
        static const QList<quint32> containers = {
            fourCC("trak"), fourCC("mdia"), fourCC("minf"), fourCC("stbl"),
            fourCC("moov"), fourCC("udta"), fourCC("edts"), fourCC("dinf"),
        };
        if (containers.contains(type)) {
            if (containsAtom(payload.mid(offset + headerBytes, total - headerBytes),
                             wanted, depth + 1)) {
                return true;
            }
        }
        offset += total;
    }
    return false;
}

PreflightCheck::Result inspectQuickTime(const MediaFile& file) {
    PreflightCheck::Result result;

    QFile device(file.path);
    if (!device.open(QIODevice::ReadOnly)) return result;  // let ExifTool report it

    const qint64 fileSize = device.size();
    qint64 offset = 0;
    QByteArray moov;

    while (offset < fileSize) {
        device.seek(offset);
        const AtomHeader header = readHeader(device, fileSize - offset);
        if (!header.valid) break;

        // Fragmented MP4. WriteQuickTime.pl refuses these outright:
        // "Can't yet handle movie fragments when writing".
        if (header.type == fourCC("moof") || header.type == fourCC("mfra") ||
            header.type == fourCC("sidx") || header.type == fourCC("saio")) {
            result.verdict = PreflightCheck::Verdict::FragmentedContainer;
            result.explanation = PreflightCheck::describe(result.verdict);
            return result;
        }

        if (header.type == fourCC("moov") && header.payloadSize <= kMaxMoovBytes) {
            moov = device.read(header.payloadSize);
        }

        if (header.extendsToEnd) break;
        offset += header.headerBytes + header.payloadSize;
    }

    // Only files past the 4 GB mark can need the promotion. Below it, 32-bit
    // offsets are all that is ever required.
    if (fileSize > kFourGigabytes && !moov.isEmpty()) {
        const bool hasStco = containsAtom(moov, {fourCC("stco")});
        const bool hasCo64 = containsAtom(moov, {fourCC("co64")});
        // A file mixing the two is fine as long as the 32-bit table belongs to a
        // track whose data sits below 4 GB, which is the usual case for a short
        // audio or timecode track. Flagging only the pure-stco case keeps this
        // from crying wolf on every large video.
        if (hasStco && !hasCo64) {
            result.verdict = PreflightCheck::Verdict::OffsetPromotionNeeded;
            result.explanation = PreflightCheck::describe(result.verdict);
        }
    }

    return result;
}

}  // namespace

QString PreflightCheck::describe(Verdict verdict) {
    switch (verdict) {
        case Verdict::Ok:
            return {};
        case Verdict::Missing:
            return QCoreApplication::translate("PreflightCheck", "file no longer exists");
        case Verdict::UnsupportedFormat:
            return QCoreApplication::translate("PreflightCheck",
                                               "ExifTool cannot write this format");
        case Verdict::FragmentedContainer:
            return QCoreApplication::translate("PreflightCheck",
                                               "fragmented MP4 — cannot be rewritten");
        case Verdict::OffsetPromotionNeeded:
            return QCoreApplication::translate(
                "PreflightCheck", "over 4 GB with 32-bit offsets — remux required");
    }
    return {};
}

PreflightCheck::Result PreflightCheck::inspect(const MediaFile& file) {
    Result result;

    if (!QFileInfo::exists(file.path)) {
        result.verdict = Verdict::Missing;
        result.explanation = describe(result.verdict);
        return result;
    }
    if (!file.isWritable()) {
        result.verdict = Verdict::UnsupportedFormat;
        result.explanation = describe(result.verdict);
        return result;
    }
    // Photos have no container structure worth inspecting; ExifTool rewrites a
    // JPEG or a raw file without any of these constraints.
    if (file.kind != MediaFile::Kind::Video) return result;

    return inspectQuickTime(file);
}

PreflightCheck::SpaceCheck PreflightCheck::checkSpace(const QList<MediaFile>& files,
                                                      const QString& destinationDirectory) {
    SpaceCheck check;
    if (files.isEmpty()) return check;

    const bool inPlace = destinationDirectory.isEmpty();

    qint64 largest = 0;
    qint64 total = 0;
    for (const MediaFile& file : files) {
        largest = qMax(largest, file.sizeBytes);
        total += file.sizeBytes;
    }
    check.required = inPlace ? largest : total;

    const QString volume =
        inPlace ? QFileInfo(files.first().path).absolutePath() : destinationDirectory;
    const QStorageInfo storage(volume);
    if (!storage.isValid() || !storage.isReady()) return check;

    check.available = storage.bytesAvailable();
    if (check.available >= check.required) return check;

    check.ok = false;
    check.explanation = QCoreApplication::translate(
        "PreflightCheck",
        "Not enough free space on %1: %2 needed, %3 available.")
                            .arg(storage.rootPath(),
                                 QLocale().formattedDataSize(check.required),
                                 QLocale().formattedDataSize(check.available));
    return check;
}
