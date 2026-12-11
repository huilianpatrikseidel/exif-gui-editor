#include "common/DateTime.h"
#include "common/Utf8.h"

#include <chrono>
#include <cstdio>
#include <ctime>

namespace ege {

namespace {

// Howard Hinnant's exact civil <-> days-since-1970-01-01 algorithms.
constexpr int64_t daysFromCivil(int y, int m, int d) noexcept {
    y -= (m <= 2) ? 1 : 0;
    const int64_t era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = static_cast<unsigned>(y - era * 400);
    const unsigned doy = (153 * (static_cast<unsigned>(m) + (m > 2 ? -3 : 9)) + 2) / 5 + static_cast<unsigned>(d) - 1;
    const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + static_cast<int64_t>(doe) - 719468;
}

constexpr Date civilFromDays(int64_t z) noexcept {
    z += 719468;
    const int64_t era = (z >= 0 ? z : z - 146096) / 146097;
    const unsigned doe = static_cast<unsigned>(z - era * 146097);
    const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const int64_t y = static_cast<int64_t>(yoe) + era * 400;
    const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const unsigned mp = (5 * doy + 2) / 153;
    const unsigned d = doy - (153 * mp + 2) / 5 + 1;
    const unsigned m = mp + (mp < 10 ? 3 : -9);
    return Date(static_cast<int>(y + (m <= 2 ? 1 : 0)), static_cast<int>(m), static_cast<int>(d));
}

bool toLocalTm(int64_t epochSecs, std::tm& out) {
#if defined(_WIN32)
    __time64_t t = static_cast<__time64_t>(epochSecs);
    return _localtime64_s(&out, &t) == 0;
#else
    std::time_t t = static_cast<std::time_t>(epochSecs);
    return localtime_r(&t, &out) != nullptr;
#endif
}

int64_t localWallClockToEpochSecs(const Date& d, const Time& t) {
    // Use OS mktime for years inside the OS-supported local timezone range so
    // historical and current DST rules are honored accurately.
    if (d.year >= 1970 && d.year <= 2999) {
        std::tm tm{};
        tm.tm_year = d.year - 1900;
        tm.tm_mon = d.month - 1;
        tm.tm_mday = d.day;
        tm.tm_hour = t.hour;
        tm.tm_min = t.minute;
        tm.tm_sec = t.second;
        tm.tm_isdst = -1;
#if defined(_WIN32)
        const __time64_t epoch = _mktime64(&tm);
        if (epoch != static_cast<__time64_t>(-1)) {
            return static_cast<int64_t>(epoch);
        }
#else
        if (d.year <= 2037 || sizeof(std::time_t) >= 8) {
            const std::time_t epoch = std::mktime(&tm);
            if (epoch != static_cast<std::time_t>(-1)) {
                return static_cast<int64_t>(epoch);
            }
        }
#endif
    }
    // Fallback for dates outside OS mktime range: treat as UTC civil seconds
    return daysFromCivil(d.year, d.month, d.day) * 86400LL +
           static_cast<int64_t>(t.hour) * 3600LL +
           static_cast<int64_t>(t.minute) * 60LL +
           static_cast<int64_t>(t.second);
}

bool parseTwoDigits(std::string_view s, size_t pos, int& out) {
    if (pos + 2 > s.size()) return false;
    const char a = s[pos], b = s[pos + 1];
    if (a < '0' || a > '9' || b < '0' || b > '9') return false;
    out = (a - '0') * 10 + (b - '0');
    return true;
}

bool parseFourDigits(std::string_view s, size_t pos, int& out) {
    if (pos + 4 > s.size()) return false;
    int hi = 0, lo = 0;
    if (!parseTwoDigits(s, pos, hi) || !parseTwoDigits(s, pos + 2, lo)) return false;
    out = hi * 100 + lo;
    return true;
}

}  // namespace

// --- Date -------------------------------------------------------------------

bool Date::isLeapYear(int y) noexcept {
    return (y % 4 == 0 && y % 100 != 0) || (y % 400 == 0);
}

int Date::daysInMonth(int y, int m) noexcept {
    static constexpr int kDays[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (m < 1 || m > 12) return 0;
    if (m == 2 && isLeapYear(y)) return 29;
    return kDays[m - 1];
}

bool Date::isValid() const noexcept {
    if (year < 1 || year > 9999) return false;
    if (month < 1 || month > 12) return false;
    return day >= 1 && day <= daysInMonth(year, month);
}

int Date::dayOfYear() const noexcept {
    if (!isValid()) return 0;
    int doy = day;
    for (int m = 1; m < month; ++m) doy += daysInMonth(year, m);
    return doy;
}

int64_t Date::toJulianDay() const noexcept {
    if (!isValid()) return 0;
    return daysFromCivil(year, month, day);
}

Date Date::fromJulianDay(int64_t jdn) noexcept {
    return civilFromDays(jdn);
}

Date Date::addDays(int64_t days) const noexcept {
    if (!isValid()) return {};
    return civilFromDays(daysFromCivil(year, month, day) + days);
}

Date Date::currentDate() {
    return DateTime::currentDateTime().date;
}

std::string Date::toIsoString() const {
    if (!isValid()) return {};
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%04d-%02d-%02d", year, month, day);
    return std::string(buf);
}

Date Date::fromIsoString(std::string_view s) {
    const std::string t = trim(s);
    if (t.size() < 10) return {};
    if (t[4] != '-' || t[7] != '-') return {};
    int y = 0, m = 0, d = 0;
    if (!parseFourDigits(t, 0, y) || !parseTwoDigits(t, 5, m) || !parseTwoDigits(t, 8, d)) {
        return {};
    }
    Date dt(y, m, d);
    return dt.isValid() ? dt : Date{};
}

// --- Time -------------------------------------------------------------------

std::string Time::toIsoString() const {
    if (!isValid()) return {};
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%02d:%02d:%02d", hour, minute, second);
    return std::string(buf);
}

// --- DateTime ---------------------------------------------------------------

int64_t DateTime::currentMSecsSinceEpoch() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count();
}

DateTime DateTime::currentDateTime() {
    return fromMSecsSinceEpoch(currentMSecsSinceEpoch(), TimeSpec::Local, 0);
}

DateTime DateTime::fromMSecsSinceEpoch(int64_t ms, TimeSpec spec, int offsetSecs) {
    int64_t secs = ms / 1000;
    int remMs = static_cast<int>(ms % 1000);
    if (remMs < 0) {
        remMs += 1000;
        secs -= 1;
    }

    if (spec == TimeSpec::Utc || spec == TimeSpec::OffsetFromUtc) {
        const int64_t adj = secs + (spec == TimeSpec::OffsetFromUtc ? offsetSecs : 0);
        int64_t days = adj / 86400;
        int64_t sod = adj % 86400;
        if (sod < 0) {
            sod += 86400;
            days -= 1;
        }
        const Date d = civilFromDays(days);
        const int h = static_cast<int>(sod / 3600);
        const int m = static_cast<int>((sod % 3600) / 60);
        const int s = static_cast<int>(sod % 60);
        return DateTime(d, Time(h, m, s, remMs), spec, spec == TimeSpec::OffsetFromUtc ? offsetSecs : 0);
    }

    std::tm tm{};
    if (toLocalTm(secs, tm)) {
        return DateTime(
            Date(tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday),
            Time(tm.tm_hour, tm.tm_min, tm.tm_sec, remMs),
            TimeSpec::Local, 0);
    }

    // Fallback: UTC decomposition
    int64_t days = secs / 86400;
    int64_t sod = secs % 86400;
    if (sod < 0) { sod += 86400; days -= 1; }
    return DateTime(
        civilFromDays(days),
        Time(static_cast<int>(sod / 3600), static_cast<int>((sod % 3600) / 60),
             static_cast<int>(sod % 60), remMs),
        TimeSpec::Local, 0);
}

int64_t DateTime::toMSecsSinceEpoch() const {
    if (!isValid()) return 0;
    int64_t secs = 0;
    if (spec == TimeSpec::Utc) {
        secs = daysFromCivil(date.year, date.month, date.day) * 86400LL +
               static_cast<int64_t>(time.hour) * 3600LL +
               static_cast<int64_t>(time.minute) * 60LL +
               static_cast<int64_t>(time.second);
    } else if (spec == TimeSpec::OffsetFromUtc) {
        secs = daysFromCivil(date.year, date.month, date.day) * 86400LL +
               static_cast<int64_t>(time.hour) * 3600LL +
               static_cast<int64_t>(time.minute) * 60LL +
               static_cast<int64_t>(time.second) -
               static_cast<int64_t>(offsetSeconds);
    } else {
        secs = localWallClockToEpochSecs(date, time);
    }
    return secs * 1000LL + time.msec;
}

DateTime DateTime::toLocalTime() const {
    if (!isValid()) return {};
    if (spec == TimeSpec::Local) return *this;
    return fromMSecsSinceEpoch(toMSecsSinceEpoch(), TimeSpec::Local, 0);
}

DateTime DateTime::toUtc() const {
    if (!isValid()) return {};
    if (spec == TimeSpec::Utc) return *this;
    return fromMSecsSinceEpoch(toMSecsSinceEpoch(), TimeSpec::Utc, 0);
}

DateTime DateTime::addDays(int64_t days) const {
    if (!isValid()) return {};
    // Keep wall-clock time intact across DST boundaries (matches QDateTime::addDays)
    return DateTime(date.addDays(days), time, spec, offsetSeconds);
}

DateTime DateTime::addSecs(int64_t secs) const {
    if (!isValid()) return {};
    return fromMSecsSinceEpoch(toMSecsSinceEpoch() + secs * 1000LL, spec, offsetSeconds);
}

int64_t DateTime::secsTo(const DateTime& other) const {
    if (!isValid() || !other.isValid()) return 0;
    return (other.toMSecsSinceEpoch() - toMSecsSinceEpoch()) / 1000LL;
}

int64_t DateTime::msecsTo(const DateTime& other) const {
    if (!isValid() || !other.isValid()) return 0;
    return other.toMSecsSinceEpoch() - toMSecsSinceEpoch();
}

std::string DateTime::toExifString() const {
    if (!isValid()) return {};
    const DateTime local = toLocalTime();
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%04d:%02d:%02d %02d:%02d:%02d",
                  local.date.year, local.date.month, local.date.day,
                  local.time.hour, local.time.minute, local.time.second);
    return std::string(buf);
}

std::string DateTime::toIsoUtcString() const {
    if (!isValid()) return {};
    const DateTime u = toUtc();
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%04d-%02d-%02dT%02d:%02d:%02dZ",
                  u.date.year, u.date.month, u.date.day,
                  u.time.hour, u.time.minute, u.time.second);
    return std::string(buf);
}

std::string DateTime::toShortDisplayString() const {
    if (!isValid()) return {};
    const DateTime local = toLocalTime();
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%04d-%02d-%02d %02d:%02d",
                  local.date.year, local.date.month, local.date.day,
                  local.time.hour, local.time.minute);
    return std::string(buf);
}

std::string DateTime::toLongDisplayString() const {
    if (!isValid()) return {};
    const DateTime local = toLocalTime();
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%04d-%02d-%02d %02d:%02d:%02d",
                  local.date.year, local.date.month, local.date.day,
                  local.time.hour, local.time.minute, local.time.second);
    return std::string(buf);
}

std::string DateTime::monthAbbrev() const {
    static constexpr const char* kMonths[12] = {
        "Jan", "Feb", "Mar", "Apr", "May", "Jun",
        "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"
    };
    if (!isValid()) return {};
    return kMonths[date.month - 1];
}

DateTime DateTime::fromIsoString(std::string_view s) {
    const std::string t = trim(s);
    // Minimum: YYYY-MM-DDTHH:MM:SS (19 chars)
    if (t.size() < 19) return {};
    if (t[4] != '-' || t[7] != '-' || (t[10] != 'T' && t[10] != 't' && t[10] != ' ') ||
        t[13] != ':' || t[16] != ':') {
        return {};
    }
    int y = 0, mo = 0, d = 0, h = 0, mi = 0, sec = 0;
    if (!parseFourDigits(t, 0, y) || !parseTwoDigits(t, 5, mo) || !parseTwoDigits(t, 8, d) ||
        !parseTwoDigits(t, 11, h) || !parseTwoDigits(t, 14, mi) || !parseTwoDigits(t, 17, sec)) {
        return {};
    }
    Date dt(y, mo, d);
    if (!dt.isValid()) return {};

    size_t pos = 19;
    int msec = 0;
    if (pos < t.size() && (t[pos] == '.' || t[pos] == ',')) {
        ++pos;
        int mult = 100;
        while (pos < t.size() && t[pos] >= '0' && t[pos] <= '9') {
            if (mult > 0) {
                msec += (t[pos] - '0') * mult;
                mult /= 10;
            }
            ++pos;
        }
    }
    Time tm(h, mi, sec, msec);
    if (!tm.isValid()) return {};

    if (pos >= t.size()) {
        return DateTime(dt, tm, TimeSpec::Local, 0);
    }
    if (t[pos] == 'Z' || t[pos] == 'z') {
        return (pos + 1 == t.size()) ? DateTime(dt, tm, TimeSpec::Utc, 0) : DateTime{};
    }
    if (t[pos] == '+' || t[pos] == '-') {
        const int sign = (t[pos] == '-') ? -1 : 1;
        ++pos;
        int zh = 0, zm = 0;
        if (!parseTwoDigits(t, pos, zh)) return {};
        pos += 2;
        if (pos < t.size() && t[pos] == ':') ++pos;
        if (!parseTwoDigits(t, pos, zm)) return {};
        pos += 2;
        if (pos != t.size() || zh > 23 || zm > 59) return {};
        return DateTime(dt, tm, TimeSpec::OffsetFromUtc, sign * (zh * 3600 + zm * 60));
    }
    return {};
}

bool DateTime::operator==(const DateTime& o) const {
    if (!isValid() && !o.isValid()) return true;
    if (isValid() != o.isValid()) return false;
    return toMSecsSinceEpoch() == o.toMSecsSinceEpoch();
}

bool DateTime::operator<(const DateTime& o) const {
    if (!isValid() || !o.isValid()) return !isValid() && o.isValid();
    return toMSecsSinceEpoch() < o.toMSecsSinceEpoch();
}

}  // namespace ege
