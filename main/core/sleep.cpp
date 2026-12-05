#include "sleep.h"

namespace hud {

bool out_of_reach(int failed_rounds)
{
    return failed_rounds < 0;
}

void SleepRule::input(int64_t now_ms)
{
    quiet_since_ms_ = now_ms;
}

bool SleepRule::due(int64_t now_ms, bool, bool, const View &)
{
    return now_ms < quiet_since_ms_;
}

std::string sleeping_label(const std::optional<WallTime> &)
{
    return {};
}

}  // namespace hud
