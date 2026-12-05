#include "sleep.h"

#include <vector>

#include "links.h"

namespace hud {

bool out_of_reach(int failed_rounds)
{
    // The delay before the latest round is the one after the round before it.
    if (failed_rounds < 2) return false;
    return reconnect_delay_ms(failed_rounds - 2) >= reconnect_delay_ms(1'000);
}

void SleepRule::input(int64_t now_ms)
{
    quiet_since_ms_ = now_ms;
}

bool SleepRule::due(int64_t now_ms, bool external, bool out_of_reach, const View &view)
{
    if (external) quiet_since_ms_ = now_ms;
    const bool wifi_waits = view.scanning || view.wifi == WifiStep::Joining;
    return !external && out_of_reach && !wifi_waits && now_ms - quiet_since_ms_ >= kSleepQuietMs;
}

std::string sleeping_label(const std::optional<WallTime> &time)
{
    if (!time) return "SLEEPING";
    return "SLEEPING SINCE " + clock_lines(time).front();
}

uint32_t encode_resume(const Resume &)
{
    return 0;
}

std::optional<Resume> decode_resume(uint32_t)
{
    return std::nullopt;
}

std::string off_label(const std::optional<WallTime> &time)
{
    if (!time) return "OFF";
    return "OFF SINCE " + clock_lines(time).front();
}

}  // namespace hud
