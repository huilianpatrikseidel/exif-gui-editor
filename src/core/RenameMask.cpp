#include "RenameMask.h"

#include <QCoreApplication>
#include <QFileInfo>

namespace {

// The strftime-style subset the original tool documents. Anything outside it is
// rejected rather than passed through: a silently ignored token produces a batch
// of files all named the same thing.
QString formatDateToken(QChar token, const QDateTime& when, bool* known) {
    *known = true;
    switch (token.unicode()) {
        case 'Y': return when.toString("yyyy");
        case 'y': return when.toString("yy");
        case 'm': return when.toString("MM");
        case 'd': return when.toString("dd");
        case 'H': return when.toString("HH");
        case 'M': return when.toString("mm");
        case 'S': return when.toString("ss");
        case 'j': return QString("%1").arg(when.date().dayOfYear(), 3, 10, QChar('0'));
        case 'b': return when.toString("MMM");
        default: break;
    }
    *known = false;
    return {};
}

// Characters Windows will not accept in a filename. ExifTool would pass them
// straight through and the rename would fail per file, halfway through a batch.
bool isForbidden(QChar c) {
    static const QString forbidden = R"(<>:"/\|?*)";
    return forbidden.contains(c) || c.unicode() < 32;
}

}  // namespace

QString RenameMask::defaultMask() {
    return "%Y-%m-%d %H-%M-%S - %%f%%-c.%%e";
}

RenameMask::RenameMask(const QString& mask) : m_mask(mask) {
    if (mask.trimmed().isEmpty()) {
        m_error = QCoreApplication::translate("RenameMask", "the mask is empty");
        return;
    }

    // Validate once, here, so the UI can refuse before a batch starts rather
    // than discovering it per file.
    bool sawExtension = false;
    for (int i = 0; i < mask.size(); ++i) {
        const QChar c = mask.at(i);
        if (c != '%') {
            if (isForbidden(c)) {
                m_error = QCoreApplication::translate(
                    "RenameMask", "'%1' cannot appear in a filename").arg(c);
                return;
            }
            continue;
        }
        if (i + 1 >= mask.size()) {
            m_error = QCoreApplication::translate("RenameMask",
                                                  "the mask ends with a stray '%'");
            return;
        }
        if (mask.at(i + 1) == '%') {
            // An ExifTool token: %%f, %%e, %%c, %%-c.
            int cursor = i + 2;
            if (cursor < mask.size() && mask.at(cursor) == '-') ++cursor;
            if (cursor >= mask.size()) {
                m_error = QCoreApplication::translate(
                    "RenameMask", "'%%' must be followed by an ExifTool token");
                return;
            }
            if (mask.at(cursor) == 'e') sawExtension = true;
            i = cursor;
            continue;
        }
        bool known = false;
        formatDateToken(mask.at(i + 1), QDateTime::currentDateTime(), &known);
        if (!known) {
            m_error = QCoreApplication::translate("RenameMask", "unknown token '%%1'")
                          .arg(mask.at(i + 1));
            return;
        }
        ++i;
    }

    // Dropping the extension is the kind of mistake that is obvious afterwards
    // and invisible before.
    if (!sawExtension && !mask.contains('.')) {
        m_error = QCoreApplication::translate(
            "RenameMask", "the mask would remove the file extension — add %%e");
    }
}

// Only for preview(): the command uses the mask verbatim.
QString RenameMask::substituteDates(const QDateTime& when) const {
    if (!isValid()) return {};

    QString out;
    out.reserve(m_mask.size() + 16);

    for (int i = 0; i < m_mask.size(); ++i) {
        const QChar c = m_mask.at(i);
        if (c != '%') {
            out.append(c);
            continue;
        }
        if (m_mask.at(i + 1) == '%') {
            // %%f becomes %f: ExifTool expands it, we do not.
            out.append('%');
            ++i;
            continue;
        }
        bool known = false;
        out.append(formatDateToken(m_mask.at(i + 1), when, &known));
        ++i;
    }
    return out;
}

QString RenameMask::preview(const QDateTime& when, const QString& originalFileName) const {
    if (!isValid()) return {};

    const QFileInfo info(originalFileName);
    QString out = substituteDates(when);

    // Expand what can be known without touching the destination directory.
    out.replace("%f", info.completeBaseName());
    out.replace("%e", info.suffix());
    out.replace("%-c", QString());
    out.replace("%c", QString());
    return out;
}

QStringList RenameMask::describeTokens() {
    return {
        QCoreApplication::translate("RenameMask", "%Y — year (2026)"),
        QCoreApplication::translate("RenameMask", "%y — year (26)"),
        QCoreApplication::translate("RenameMask", "%m — month"),
        QCoreApplication::translate("RenameMask", "%d — day"),
        QCoreApplication::translate("RenameMask", "%H — hour"),
        QCoreApplication::translate("RenameMask", "%M — minute"),
        QCoreApplication::translate("RenameMask", "%S — second"),
        QCoreApplication::translate("RenameMask", "%%f — original name"),
        QCoreApplication::translate("RenameMask", "%%e — extension"),
        QCoreApplication::translate("RenameMask", "%%-c — number, if a name repeats"),
    };
}
