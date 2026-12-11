#include "core/FilenameDateParser.h"

#include "common/Utf8.h"

namespace {

constexpr bool isDigit(char c) noexcept {
    return c >= '0' && c <= '9';
}

bool isBoundaryBefore(std::string_view s, size_t pos) noexcept {
    return pos == 0 || !isDigit(s[pos - 1]);
}

bool isBoundaryAfter(std::string_view s, size_t pos) noexcept {
    return pos >= s.size() || !isDigit(s[pos]);
}

bool readDigits(std::string_view s, size_t pos, size_t count, int& out) noexcept {
    if (pos + count > s.size()) return false;
    int val = 0;
    for (size_t i = 0; i < count; ++i) {
        if (!isDigit(s[pos + i])) return false;
        val = val * 10 + (s[pos + i] - '0');
    }
    out = val;
    return true;
}

bool plausibleYear(int year) noexcept {
    return year >= 1970 && year <= 2100;
}

bool isDateSep(char c) noexcept { return c == '-' || c == '_' || c == '.'; }
bool isMidSep(char c) noexcept { return c == ' ' || c == 'T' || c == '_'; }
bool isTimeSep(char c) noexcept { return c == '.' || c == ':' || c == '-'; }

// Rule 1: YYYYMMDD[_\-]HHMMSS(\d{1,3})?
bool matchRule1(std::string_view s, ege::DateTime& out) {
    for (size_t i = 0; i + 15 <= s.size(); ++i) {
        if (!isBoundaryBefore(s, i)) continue;
        int y, mo, d, h, mi, sec;
        if (!readDigits(s, i, 4, y) || !readDigits(s, i + 4, 2, mo) || !readDigits(s, i + 6, 2, d)) continue;
        if (s[i + 8] != '_' && s[i + 8] != '-') continue;
        if (!readDigits(s, i + 9, 2, h) || !readDigits(s, i + 11, 2, mi) || !readDigits(s, i + 13, 2, sec)) continue;
        // Optional 1..3 trailing millisecond digits
        size_t end = i + 15;
        size_t extra = 0;
        while (end < s.size() && isDigit(s[end]) && extra < 3) { ++end; ++extra; }
        if (!isBoundaryAfter(s, end)) continue;
        if (!plausibleYear(y)) continue;
        const ege::Date dt(y, mo, d);
        const ege::Time tm(h, mi, sec);
        if (dt.isValid() && tm.isValid()) {
            out = ege::DateTime(dt, tm, ege::TimeSpec::Local);
            return true;
        }
    }
    return false;
}

// Rule 2: YYYYMMDD[^0-9]HH[.:\-]MM[.:\-]SS
bool matchRule2(std::string_view s, ege::DateTime& out) {
    for (size_t i = 0; i + 17 <= s.size(); ++i) {
        if (!isBoundaryBefore(s, i)) continue;
        int y, mo, d, h, mi, sec;
        if (!readDigits(s, i, 4, y) || !readDigits(s, i + 4, 2, mo) || !readDigits(s, i + 6, 2, d)) continue;
        if (isDigit(s[i + 8])) continue;
        if (!readDigits(s, i + 9, 2, h) || !isTimeSep(s[i + 11]) ||
            !readDigits(s, i + 12, 2, mi) || !isTimeSep(s[i + 14]) ||
            !readDigits(s, i + 15, 2, sec)) continue;
        if (!isBoundaryAfter(s, i + 17)) continue;
        if (!plausibleYear(y)) continue;
        const ege::Date dt(y, mo, d);
        const ege::Time tm(h, mi, sec);
        if (dt.isValid() && tm.isValid()) {
            out = ege::DateTime(dt, tm, ege::TimeSpec::Local);
            return true;
        }
    }
    return false;
}

// Rule 3: YYYY[-_.]MM[-_.]DD[ T_]HH[.:\-]MM[.:\-]SS
bool matchRule3(std::string_view s, ege::DateTime& out) {
    for (size_t i = 0; i + 19 <= s.size(); ++i) {
        if (!isBoundaryBefore(s, i)) continue;
        int y, mo, d, h, mi, sec;
        if (!readDigits(s, i, 4, y) || !isDateSep(s[i + 4]) ||
            !readDigits(s, i + 5, 2, mo) || !isDateSep(s[i + 7]) ||
            !readDigits(s, i + 8, 2, d) || !isMidSep(s[i + 10]) ||
            !readDigits(s, i + 11, 2, h) || !isTimeSep(s[i + 13]) ||
            !readDigits(s, i + 14, 2, mi) || !isTimeSep(s[i + 16]) ||
            !readDigits(s, i + 17, 2, sec)) continue;
        if (!isBoundaryAfter(s, i + 19)) continue;
        if (!plausibleYear(y)) continue;
        const ege::Date dt(y, mo, d);
        const ege::Time tm(h, mi, sec);
        if (dt.isValid() && tm.isValid()) {
            out = ege::DateTime(dt, tm, ege::TimeSpec::Local);
            return true;
        }
    }
    return false;
}

// Rule 4: YYYYMMDD (date only)
bool matchRule4(std::string_view s, ege::DateTime& out) {
    for (size_t i = 0; i + 8 <= s.size(); ++i) {
        if (!isBoundaryBefore(s, i)) continue;
        int y, mo, d;
        if (!readDigits(s, i, 4, y) || !readDigits(s, i + 4, 2, mo) || !readDigits(s, i + 6, 2, d)) continue;
        if (!isBoundaryAfter(s, i + 8)) continue;
        if (!plausibleYear(y)) continue;
        const ege::Date dt(y, mo, d);
        if (dt.isValid()) {
            out = ege::DateTime(dt, ege::Time(0, 0, 0), ege::TimeSpec::Local);
            return true;
        }
    }
    return false;
}

// Rule 5: YYYY[-_.]MM[-_.]DD (date only)
bool matchRule5(std::string_view s, ege::DateTime& out) {
    for (size_t i = 0; i + 10 <= s.size(); ++i) {
        if (!isBoundaryBefore(s, i)) continue;
        int y, mo, d;
        if (!readDigits(s, i, 4, y) || !isDateSep(s[i + 4]) ||
            !readDigits(s, i + 5, 2, mo) || !isDateSep(s[i + 7]) ||
            !readDigits(s, i + 8, 2, d)) continue;
        if (!isBoundaryAfter(s, i + 10)) continue;
        if (!plausibleYear(y)) continue;
        const ege::Date dt(y, mo, d);
        if (dt.isValid()) {
            out = ege::DateTime(dt, ege::Time(0, 0, 0), ege::TimeSpec::Local);
            return true;
        }
    }
    return false;
}

}  // namespace

FilenameDateParser::Result FilenameDateParser::parse(const std::string& fileName) {
    const std::string name = ege::fileNameOf(fileName);
    ege::DateTime dt;

    if (matchRule1(name, dt)) return {dt, "YYYYMMDD_HHMMSS", true};
    if (matchRule2(name, dt)) return {dt, "YYYYMMDD-HHMMSS", true};
    if (matchRule3(name, dt)) return {dt, "YYYY-MM-DD HH.MM.SS", true};
    if (matchRule4(name, dt)) return {dt, "YYYYMMDD (date only)", false};
    if (matchRule5(name, dt)) return {dt, "YYYY-MM-DD (date only)", false};
    return {};
}

std::vector<std::string> FilenameDateParser::knownPatterns() {
    return {
        "YYYYMMDD_HHMMSS",
        "YYYYMMDD-HHMMSS",
        "YYYY-MM-DD HH.MM.SS",
        "YYYYMMDD (date only)",
        "YYYY-MM-DD (date only)",
    };
}
