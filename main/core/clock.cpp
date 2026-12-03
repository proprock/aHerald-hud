#include "clock.h"

namespace hud {

CivilTime civil_time(int64_t) { return {}; }

int64_t unix_seconds(const CivilTime &) { return 0; }

bool valid_utc_offset(int64_t) { return false; }

void Clock::set(int64_t, int64_t) {}

std::optional<int64_t> Clock::utc(int64_t) const { return std::nullopt; }

std::optional<WallTime> wall_time(const HudState &, const Clock &, std::optional<int>, int64_t)
{
    return std::nullopt;
}

std::vector<std::string> clock_lines(const std::optional<WallTime> &) { return {}; }

std::vector<std::string> reset_lines(const HudState &, int64_t) { return {}; }

int64_t ms_to_next_minute(int64_t) { return 0; }

}  // namespace hud
