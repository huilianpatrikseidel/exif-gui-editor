#include "FilenameDateParser.h"

#include <QFileInfo>
#include <QRegularExpression>

namespace {

struct Rule {
    const char* name;
    const char* expression;
    bool hasTime;
};

// Ordered: the most specific first, so "20230624_194503" is not consumed by the
// date-only rule that would also match its first eight digits.
//
// Every rule anchors on a separator or a string boundary rather than floating
// free, which is what keeps "IMG_20200101_120000_edited" working while
// "DSC_20200.jpg" stays unmatched.
const QList<Rule>& rules() {
    static const QList<Rule> list = {
        // 20230624_194503 - Samsung, and the same shape from many others.
        // Also covers PXL_20230624_194503123 and VID_/IMG_/Screenshot_ prefixes,
        // with optional trailing milliseconds.
        {QT_TRANSLATE_NOOP("FilenameDateParser", "YYYYMMDD_HHMMSS"),
         R"((?:^|[^0-9])(\d{4})(\d{2})(\d{2})[_\-](\d{2})(\d{2})(\d{2})(?:\d{1,3})?(?:$|[^0-9]))",
         true},

        // Screenshot_20230624-194503
        {QT_TRANSLATE_NOOP("FilenameDateParser", "YYYYMMDD-HHMMSS"),
         R"((?:^|[^0-9])(\d{4})(\d{2})(\d{2})[^0-9](\d{2})[.:\-](\d{2})[.:\-](\d{2})(?:$|[^0-9]))",
         true},

        // 2023-06-24 19.45.03 and 2023_06_24 19-45-03
        {QT_TRANSLATE_NOOP("FilenameDateParser", "YYYY-MM-DD HH.MM.SS"),
         R"((?:^|[^0-9])(\d{4})[-_.](\d{2})[-_.](\d{2})[ T_](\d{2})[.:\-](\d{2})[.:\-](\d{2})(?:$|[^0-9]))",
         true},

        // IMG-20230624-WA0001 - WhatsApp keeps no time at all.
        {QT_TRANSLATE_NOOP("FilenameDateParser", "YYYYMMDD (date only)"),
         R"((?:^|[^0-9])(\d{4})(\d{2})(\d{2})(?:$|[^0-9]))",
         false},

        // 2023-06-24
        {QT_TRANSLATE_NOOP("FilenameDateParser", "YYYY-MM-DD (date only)"),
         R"((?:^|[^0-9])(\d{4})[-_.](\d{2})[-_.](\d{2})(?:$|[^0-9]))",
         false},
    };
    return list;
}

// A four-digit run only counts as a year inside a range a camera could plausibly
// have produced. Without this, "IMG_1234_5678.jpg" parses as the year 1234.
bool plausibleYear(int year) {
    return year >= 1970 && year <= 2100;
}

}  // namespace

FilenameDateParser::Result FilenameDateParser::parse(const QString& fileName) {
    // Guard against being handed a full path: a folder named after a date would
    // otherwise decide the time of every file under it.
    const QString name = QFileInfo(fileName).fileName();

    for (const Rule& rule : rules()) {
        const QRegularExpression pattern(QString::fromLatin1(rule.expression));
        const QRegularExpressionMatch match = pattern.match(name);
        if (!match.hasMatch()) continue;

        const int year = match.captured(1).toInt();
        if (!plausibleYear(year)) continue;

        const QDate date(year, match.captured(2).toInt(), match.captured(3).toInt());
        if (!date.isValid()) continue;

        QTime time(0, 0, 0);
        if (rule.hasTime) {
            time = QTime(match.captured(4).toInt(), match.captured(5).toInt(),
                         match.captured(6).toInt());
            if (!time.isValid()) continue;
        }

        Result result;
        result.dateTime = QDateTime(date, time);
        result.pattern = QString::fromLatin1(rule.name);
        result.hasTime = rule.hasTime;
        return result;
    }

    return {};
}

QStringList FilenameDateParser::knownPatterns() {
    QStringList names;
    for (const Rule& rule : rules()) names << QString::fromLatin1(rule.name);
    return names;
}
