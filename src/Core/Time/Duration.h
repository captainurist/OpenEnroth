#pragma once

#include <cstdint>
#include <cassert>
#include <compare>
#include <type_traits>

class RandomEngine;

struct CivilDuration {
    int days = 0;
    int hours = 0;
    int minutes = 0;
    int seconds = 0;
};

struct LongCivilDuration {
    int years = 0;
    int months = 0;
    int days = 0;
    int hours = 0;
    int minutes = 0;
    int seconds = 0;
};

class Duration {
 public:
    static constexpr int64_t TICKS_PER_REALTIME_SECOND = 128;
    static constexpr int64_t MILLITICKS_PER_TICK = 1000;
    static constexpr int64_t MILLITICKS_PER_REALTIME_SECOND = TICKS_PER_REALTIME_SECOND * MILLITICKS_PER_TICK;
    static constexpr int64_t GAME_SECONDS_IN_REALTIME_SECOND = 30; // Game time runs 30x faster than real time.

    constexpr Duration() = default;
    constexpr Duration(int seconds, int minutes, int hours, int days, int weeks, int months, int years) {
        _milliticks = seconds + 60ll * minutes + 3600ll * hours + 86400ll * days + 604800ll * weeks + 2419200ll * months + 29030400ll * years;
        _milliticks = _milliticks * MILLITICKS_PER_REALTIME_SECOND / GAME_SECONDS_IN_REALTIME_SECOND;
    }

    [[nodiscard]] constexpr static Duration fromMilliticks(int64_t milliticks) {
        Duration result;
        result._milliticks = milliticks;
        return result;
    }

    [[nodiscard]] constexpr static Duration fromTicks(int64_t ticks) { return fromMilliticks(ticks * MILLITICKS_PER_TICK); }

    [[nodiscard]] constexpr static Duration fromSeconds(int seconds) { return Duration(seconds, 0, 0, 0, 0, 0, 0); }
    [[nodiscard]] constexpr static Duration fromMinutes(int minutes) { return Duration(0, minutes, 0, 0, 0, 0, 0); }
    [[nodiscard]] constexpr static Duration fromHours(int hours) { return Duration(0, 0, hours, 0, 0, 0, 0); }
    [[nodiscard]] constexpr static Duration fromDays(int days) { return Duration(0, 0, 0, days, 0, 0, 0); }
    [[nodiscard]] constexpr static Duration fromMonths(int months) { return Duration(0, 0, 0, 0, 0, months, 0); }
    [[nodiscard]] constexpr static Duration fromYears(int years) { return Duration(0, 0, 0, 0, 0, 0, years); }

    [[nodiscard]] constexpr int64_t milliticks() const { return _milliticks; }
    [[nodiscard]] constexpr int64_t ticks() const { return _milliticks / MILLITICKS_PER_TICK; }
    [[nodiscard]] constexpr float ticksFloat() const { return _milliticks / static_cast<float>(MILLITICKS_PER_TICK); }
    [[nodiscard]] constexpr int64_t seconds() const { return _milliticks * GAME_SECONDS_IN_REALTIME_SECOND / MILLITICKS_PER_REALTIME_SECOND; }
    [[nodiscard]] constexpr int64_t minutes() const { return seconds() / 60; }
    [[nodiscard]] constexpr int64_t hours() const { return minutes() / 60; }
    [[nodiscard]] constexpr int days() const { return hours() / 24; }
    [[nodiscard]] constexpr int weeks() const { return days() / 7; }
    [[nodiscard]] constexpr int months() const { return weeks() / 4; }
    [[nodiscard]] constexpr int years() const { return months() / 12; }

    [[nodiscard]] constexpr static Duration fromRealtimeSeconds(int64_t seconds) { return fromMilliticks(seconds * MILLITICKS_PER_REALTIME_SECOND); }
    [[nodiscard]] constexpr static Duration fromRealtimeMilliseconds(int64_t msec) { return fromMilliticks(msec * MILLITICKS_PER_REALTIME_SECOND / 1000); }

    [[nodiscard]] constexpr int64_t realtimeSeconds() const { return _milliticks / MILLITICKS_PER_REALTIME_SECOND; }
    [[nodiscard]] constexpr int64_t realtimeMilliseconds() const { return _milliticks * 1000 / MILLITICKS_PER_REALTIME_SECOND; }
    [[nodiscard]] constexpr float realtimeMillisecondsFloat() const { return _milliticks / static_cast<float>(MILLITICKS_PER_REALTIME_SECOND); }

    // Unlike with RandomEngine::randomInSegment, two-arg functions below generate a duration in [lo, hi) open interval,
    // not in [lo, hi] segment.

    [[nodiscard]] static Duration random(RandomEngine *rng, Duration hi);
    [[nodiscard]] static Duration randomRealtimeMilliseconds(RandomEngine *rng, int64_t hi);
    [[nodiscard]] static Duration randomRealtimeMilliseconds(RandomEngine *rng, int64_t lo, int64_t hi);
    [[nodiscard]] static Duration randomRealtimeSeconds(RandomEngine *rng, int64_t hi);
    [[nodiscard]] static Duration randomRealtimeSeconds(RandomEngine *rng, int64_t lo, int64_t hi);

    [[nodiscard]] constexpr CivilDuration toCivilDuration() const {
        CivilDuration result;
        result.days = days();
        result.hours = hours() % 24;
        result.minutes = minutes() % 60;
        result.seconds = seconds() % 60;
        return result;
    }

    [[nodiscard]] constexpr LongCivilDuration toLongCivilDuration() const {
        LongCivilDuration result;
        result.years = years();
        result.months = months() % 12;
        result.days = days() % 28;
        result.hours = hours() % 24;
        result.minutes = minutes() % 60;
        result.seconds = seconds() % 60;
        return result;
    }

    // TODO(captainurist): #time add unit tests.

    [[nodiscard]] constexpr Duration roundedUp(Duration period) const {
        assert(period._milliticks > 0);

        int64_t t = _milliticks;
        int64_t p = period._milliticks;
        return Duration::fromMilliticks((t + p - 1) / p * p);
    }

    [[nodiscard]] constexpr Duration roundedDown(Duration period) const {
        assert(period._milliticks > 0);

        int64_t t = _milliticks;
        int64_t p = period._milliticks;
        return Duration::fromMilliticks(t / p * p);
    }

    [[nodiscard]] constexpr friend Duration operator+(Duration l, Duration r) {
        return Duration::fromMilliticks(l._milliticks + r._milliticks);
    }

    [[nodiscard]] constexpr friend Duration operator-(Duration l, Duration r) {
        return Duration::fromMilliticks(l._milliticks - r._milliticks);
    }

    template<class L> requires std::is_arithmetic_v<L>
    [[nodiscard]] constexpr friend Duration operator*(L l, Duration r) {
        return Duration::fromMilliticks(scaled(r._milliticks, l));
    }

    template<class R> requires std::is_arithmetic_v<R>
    [[nodiscard]] constexpr friend Duration operator*(Duration l, R r) {
        return Duration::fromMilliticks(scaled(l._milliticks, r));
    }

    template<class R> requires std::is_arithmetic_v<R>
    [[nodiscard]] constexpr friend Duration operator/(Duration l, R r) {
        if constexpr (std::is_floating_point_v<R>) {
            return Duration::fromMilliticks(static_cast<int64_t>(static_cast<double>(l._milliticks) / r));
        } else {
            return Duration::fromMilliticks(l._milliticks / r);
        }
    }

    [[nodiscard]] constexpr friend int64_t operator/(Duration l, Duration r) {
        return l._milliticks / r._milliticks;
    }

    [[nodiscard]] constexpr friend Duration operator%(Duration l, Duration r) {
        return Duration::fromMilliticks(l._milliticks % r._milliticks);
    }

    constexpr Duration &operator+=(Duration rhs) {
        _milliticks += rhs._milliticks;
        return *this;
    }

    constexpr Duration &operator-=(Duration rhs) {
        _milliticks -= rhs._milliticks;
        return *this;
    }

    template<class R> requires std::is_arithmetic_v<R>
    constexpr Duration &operator*=(R r) {
        _milliticks = scaled(_milliticks, r);
        return *this;
    }

    template<class R> requires std::is_arithmetic_v<R>
    constexpr Duration &operator/=(R r) {
        *this = *this / r;
        return *this;
    }

    [[nodiscard]] constexpr friend bool operator==(Duration l, Duration r) = default;
    [[nodiscard]] constexpr friend auto operator<=>(Duration l, Duration r) = default;

    [[nodiscard]] constexpr explicit operator bool() const {
        return _milliticks != 0;
    }

 private:
    template<class T>
    [[nodiscard]] constexpr static int64_t scaled(int64_t milliticks, T factor) {
        if constexpr (std::is_floating_point_v<T>) {
            return static_cast<int64_t>(static_cast<double>(milliticks) * factor);
        } else {
            return milliticks * factor;
        }
    }

 private:
    int64_t _milliticks = 0;
};

constexpr Duration operator""_ticks(unsigned long long ticks) {
    return Duration::fromTicks(ticks);
}
