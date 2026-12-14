#pragma once

#include <cstdint>

#include "Duration.h"

const int gameStartingYear = 1168;

struct CivilTime {
    int year = 0; // Since the Silence.
    int month = 0; // In [1,12].
    int week = 0; // In [1, 4].
    int day = 0; // In [1, 28].
    int dayOfWeek = 0; // In [1, 7].
    int hour = 0; // In [0, 23].
    int hourAmPm = 0; // In [0, 12], note that 12:00 is 12pm.
    bool isPm = false;
    int minute = 0;
    int second = 0;
};

class Time {
 public:
    Time() = default;

    Time(int seconds, int minutes, int hours = 0, int days = 0, int weeks = 0, int months = 0, int years = 0) {
        _milliticks = Duration(seconds, minutes, hours, days, weeks, months, years).milliticks();
    }

    Duration toDurationSinceSilence() const {
        return Duration::fromYears(gameStartingYear) + Duration::fromMilliticks(_milliticks);
    }

    static Time fromDurationSinceSilence(Duration duration) {
        return Time::fromMilliticks((duration - Duration::fromYears(gameStartingYear)).milliticks());
    }

    static Time fromMilliticks(int64_t milliticks) {
        Time result;
        result._milliticks = milliticks;
        return result;
    }

    static Time fromTicks(int64_t ticks) { return fromMilliticks(ticks * Duration::MILLITICKS_PER_TICK); }

    static Time fromSeconds(int seconds) { return Time(seconds, 0, 0, 0, 0, 0, 0); }
    static Time fromMinutes(int minutes) { return Time(0, minutes, 0, 0, 0, 0, 0); }
    static Time fromHours(int hours) { return Time(0, 0, hours, 0, 0, 0, 0); }
    static Time fromDays(int days) { return Time(0, 0, 0, days, 0, 0, 0); }
    static Time fromMonths(int months) { return Time(0, 0, 0, 0, 0, months, 0); }
    static Time fromYears(int years) { return Time(0, 0, 0, 0, 0, 0, years); }

    int64_t milliticks() const { return _milliticks; }
    int64_t ticks() const { return _milliticks / Duration::MILLITICKS_PER_TICK; }
    int64_t toSeconds() const { return _milliticks * Duration::GAME_SECONDS_IN_REALTIME_SECOND / Duration::MILLITICKS_PER_REALTIME_SECOND; }
    int64_t toMinutes() const { return toSeconds() / 60; }
    int64_t toHours() const { return toMinutes() / 60; }
    int toDays() const { return toHours() / 24; }
    int toWeeks() const { return toDays() / 7; }
    int toMonths() const { return toWeeks() / 4; }
    int toYears() const { return toMonths() / 12; }

    CivilTime toCivilTime() const {
        CivilTime result;
        result.year = gameStartingYear + toYears();
        result.month = 1 + toMonths() % 12;
        result.week = 1 + toWeeks() % 4;
        result.day = 1 + toDays() % 28;
        result.dayOfWeek = 1 + toDays() % 7;
        result.hour = toHours() % 24;
        result.hourAmPm = result.hour > 12 ? result.hour - 12 : result.hour;
        result.isPm = result.hour >= 12; // 12:00 is 12pm.
        result.minute = toMinutes() % 60;
        result.second = toSeconds() % 60;
        return result;
    }

    bool isValid() const { return _milliticks > 0; }

    Time &operator+=(Duration rhs) {
        _milliticks += rhs.milliticks();
        return *this;
    }

    Time &operator-=(Duration rhs) {
        _milliticks -= rhs.milliticks();
        return *this;
    }

    friend bool operator==(Time l, Time r) = default;
    friend auto operator<=>(Time l, Time r) = default;

    explicit operator bool() const {
        return isValid();
    }

 private:
    int64_t _milliticks = 0;
};

inline Time operator+(Time l, Duration r) {
    return Time::fromMilliticks(l.milliticks() + r.milliticks());
}

// We don't provide operator+(Duration, Time)

inline Time operator-(Time l, Duration r) {
    return Time::fromMilliticks(l.milliticks() - r.milliticks());
}

inline Duration operator-(Time l, Time r) {
    return Duration::fromMilliticks(l.milliticks() - r.milliticks());
}

const inline Time gameStartingTime = Time(0, 0, 9); // Game starts at 9am.
