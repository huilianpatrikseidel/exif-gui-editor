#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include "common/CommonExport.h"

namespace ege {

struct EGECOMMON_EXPORT Date {
    int year = 0;
    int month = 0;
    int day = 0;

    constexpr Date() = default;
    constexpr Date(int y, int m, int d) : year(y), month(m), day(d) {}

    [[nodiscard]] bool isValid() const noexcept;
    [[nodiscard]] static bool isLeapYear(int y) noexcept;
    [[nodiscard]] static int daysInMonth(int y, int m) noexcept;
    [[nodiscard]] int dayOfYear() const noexcept;
    [[nodiscard]] int64_t toJulianDay() const noexcept;
    [[nodiscard]] static Date fromJulianDay(int64_t jdn) noexcept;
    [[nodiscard]] Date addDays(int64_t days) const noexcept;

    [[nodiscard]] static Date currentDate();
    [[nodiscard]] std::string toIsoString() const;  // YYYY-MM-DD
    [[nodiscard]] static Date fromIsoString(std::string_view s);

    [[nodiscard]] bool operator==(const Date& o) const noexcept {
        return year == o.year && month == o.month && day == o.day;
    }
    [[nodiscard]] bool operator!=(const Date& o) const noexcept { return !(*this == o); }
    [[nodiscard]] bool operator<(const Date& o) const noexcept {
        if (year != o.year) return year < o.year;
        if (month != o.month) return month < o.month;
        return day < o.day;
    }
    [[nodiscard]] bool operator<=(const Date& o) const noexcept { return !(o < *this); }
    [[nodiscard]] bool operator>(const Date& o) const noexcept { return o < *this; }
    [[nodiscard]] bool operator>=(const Date& o) const noexcept { return !(*this < o); }
};

struct EGECOMMON_EXPORT Time {
    int hour = -1;
    int minute = -1;
    int second = -1;
    int msec = 0;

    constexpr Time() = default;
    constexpr Time(int h, int m, int s = 0, int ms = 0)
        : hour(h), minute(m), second(s), msec(ms) {}

    [[nodiscard]] bool isValid() const noexcept {
        return hour >= 0 && hour <= 23 &&
               minute >= 0 && minute <= 59 &&
               second >= 0 && second <= 59 &&
               msec >= 0 && msec <= 999;
    }

    [[nodiscard]] int64_t msecsSinceStartOfDay() const noexcept {
        if (!isValid()) return 0;
        return ((static_cast<int64_t>(hour) * 3600 + minute * 60 + second) * 1000) + msec;
    }

    [[nodiscard]] std::string toIsoString() const;  // HH:MM:SS

    [[nodiscard]] bool operator==(const Time& o) const noexcept {
        return hour == o.hour && minute == o.minute && second == o.second && msec == o.msec;
    }
    [[nodiscard]] bool operator!=(const Time& o) const noexcept { return !(*this == o); }
    [[nodiscard]] bool operator<(const Time& o) const noexcept {
        return msecsSinceStartOfDay() < o.msecsSinceStartOfDay();
    }
};

enum class TimeSpec : uint8_t {
    Local = 0,
    Utc = 1,
    OffsetFromUtc = 2
};

struct EGECOMMON_EXPORT DateTime {
    Date date;
    Time time;
    TimeSpec spec = TimeSpec::Local;
    int offsetSeconds = 0;  // Only used when spec == TimeSpec::OffsetFromUtc

    DateTime() = default;
    DateTime(Date d, Time t, TimeSpec s = TimeSpec::Local, int offSecs = 0)
        : date(d), time(t), spec(s), offsetSeconds(offSecs) {}

    [[nodiscard]] bool isValid() const noexcept { return date.isValid() && time.isValid(); }

    [[nodiscard]] static DateTime currentDateTime();
    [[nodiscard]] static int64_t currentMSecsSinceEpoch();
    [[nodiscard]] static DateTime fromMSecsSinceEpoch(int64_t ms, TimeSpec spec = TimeSpec::Local, int offsetSecs = 0);

    [[nodiscard]] int64_t toMSecsSinceEpoch() const;
    [[nodiscard]] DateTime toLocalTime() const;
    [[nodiscard]] DateTime toUtc() const;

    /// Adds calendar days preserving wall-clock time across DST transitions.
    [[nodiscard]] DateTime addDays(int64_t days) const;
    /// Adds exact duration in seconds.
    [[nodiscard]] DateTime addSecs(int64_t secs) const;

    [[nodiscard]] int64_t secsTo(const DateTime& other) const;
    [[nodiscard]] int64_t msecsTo(const DateTime& other) const;

    [[nodiscard]] std::string toExifString() const;          // YYYY:MM:DD HH:MM:SS (local)
    [[nodiscard]] std::string toIsoUtcString() const;        // YYYY-MM-DDTHH:MM:SSZ
    [[nodiscard]] std::string toShortDisplayString() const;  // YYYY-MM-DD HH:MM
    [[nodiscard]] std::string toLongDisplayString() const;   // YYYY-MM-DD HH:MM:SS
    [[nodiscard]] std::string monthAbbrev() const;           // Jan..Dec

    /// Parses ISO-8601 (YYYY-MM-DDTHH:MM:SS[.fff][Z|+HH:MM|-HHMM]) as used in GPX files.
    [[nodiscard]] static DateTime fromIsoString(std::string_view s);

    [[nodiscard]] bool operator==(const DateTime& o) const;
    [[nodiscard]] bool operator!=(const DateTime& o) const { return !(*this == o); }
    [[nodiscard]] bool operator<(const DateTime& o) const;
    [[nodiscard]] bool operator<=(const DateTime& o) const { return !(o < *this); }
    [[nodiscard]] bool operator>(const DateTime& o) const { return o < *this; }
    [[nodiscard]] bool operator>=(const DateTime& o) const { return !(*this < o); }
};

}  // namespace ege
