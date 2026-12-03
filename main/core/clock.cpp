#include "clock.h"

#include "text.h"

namespace hud {

namespace {

constexpr int64_t kDay = 86400;

// Floor division, also for times before 1970.
int64_t floor_div(int64_t a, int64_t b) { return a / b - ((a % b != 0) && ((a < 0) != (b < 0))); }

// Howard Hinnant's days_from_civil and civil_from_days (public domain).
int64_t days_from_civil(int64_t y, int m, int d)
{
    y -= m <= 2;
    const int64_t era = floor_div(y, 400);
    const int64_t yoe = y - era * 400;
    const int64_t doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const int64_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}

void civil_from_days(int64_t z, int &year, int &month, int &day)
{
    z += 719468;
    const int64_t era = floor_div(z, 146097);
    const int64_t doe = z - era * 146097;
    const int64_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const int64_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const int64_t mp = (5 * doy + 2) / 153;
    day = static_cast<int>(doy - (153 * mp + 2) / 5 + 1);
    month = static_cast<int>(mp < 10 ? mp + 3 : mp - 9);
    year = static_cast<int>(yoe + era * 400 + (month <= 2));
}

std::string two_digits(int value)
{
    return std::string(1, static_cast<char>('0' + value / 10)) + static_cast<char>('0' + value % 10);
}

std::string zone(const std::optional<int> &offset)
{
    if (!offset || *offset == 0) return "UTC";
    const int minutes = *offset < 0 ? -*offset : *offset;
    std::string out = std::string("UTC") + (*offset < 0 ? "-" : "+") + std::to_string(minutes / 60);
    if (minutes % 60 != 0) out += ":" + two_digits(minutes % 60);
    return out;
}

}  // namespace

CivilTime civil_time(int64_t seconds)
{
    const int64_t days = floor_div(seconds, kDay);
    const int64_t rest = seconds - days * kDay;
    CivilTime t;
    civil_from_days(days, t.year, t.month, t.day);
    t.hour = static_cast<int>(rest / 3600);
    t.minute = static_cast<int>(rest / 60 % 60);
    t.second = static_cast<int>(rest % 60);
    // 1970-01-01 was a Thursday (3 when Monday is 0).
    t.weekday = static_cast<int>(((days + 3) % 7 + 7) % 7);
    return t;
}

int64_t unix_seconds(const CivilTime &t)
{
    return days_from_civil(t.year, t.month, t.day) * kDay + t.hour * 3600 + t.minute * 60 + t.second;
}

bool valid_utc_offset(int64_t minutes) { return minutes >= kMinUtcOffset && minutes <= kMaxUtcOffset; }

void Clock::set(int64_t utc_seconds, int64_t local_ms)
{
    base_ = utc_seconds;
    base_ms_ = local_ms;
}

std::optional<int64_t> Clock::utc(int64_t local_ms) const
{
    if (!base_) return std::nullopt;
    return *base_ + floor_div(local_ms - base_ms_, 1000);
}

std::optional<WallTime> wall_time(const HudState &state, const Clock &kept, std::optional<int> stored,
                                  int64_t local_ms)
{
    if (const Snapshot *snapshot = state.snapshot()) {
        return WallTime{state.host_now(local_ms), snapshot->utc_offset ? snapshot->utc_offset : stored};
    }
    if (const auto utc = kept.utc(local_ms)) return WallTime{*utc, stored};
    return std::nullopt;
}

std::vector<std::string> clock_lines(const std::optional<WallTime> &time)
{
    if (!time) return {"--:--", "NO TIME YET"};
    static const char *const kDays[] = {"MON", "TUE", "WED", "THU", "FRI", "SAT", "SUN"};
    static const char *const kMonths[] = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN",
                                          "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};
    const CivilTime t = civil_time(time->utc + int64_t{time->offset.value_or(0)} * 60);
    return {two_digits(t.hour) + ":" + two_digits(t.minute),
            std::string(kDays[t.weekday]) + " " + std::to_string(t.day) + " " + kMonths[t.month - 1] +
                " " + std::to_string(t.year),
            zone(time->offset)};
}

std::vector<std::string> reset_lines(const HudState &state, int64_t local_ms)
{
    std::vector<std::string> lines;
    const Snapshot *snapshot = state.snapshot();
    if (snapshot == nullptr) return lines;
    const int64_t now = state.host_now(local_ms);
    for (const Quota &quota : snapshot->usage) {
        const std::string agent = upper(ascii_fold(quota.agent, 8));
        if (quota.five_hour.present && quota.five_hour.has_resets)
            lines.push_back(agent + " 5H " + format_duration(quota.five_hour.resets - now));
        if (quota.seven_day.present && quota.seven_day.has_resets)
            lines.push_back(agent + " 7D " + format_duration(quota.seven_day.resets - now));
    }
    return lines;
}

int64_t ms_to_next_minute(int64_t utc_seconds)
{
    return (60 - (utc_seconds % 60 + 60) % 60) * 1000;
}

}  // namespace hud
