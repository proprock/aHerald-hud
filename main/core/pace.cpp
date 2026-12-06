#include "pace.h"

#include <cmath>
#include <cstdlib>

namespace hud {

void Pace::feed(const Reading &reading, int64_t ms)
{
    const bool moved = !have_last_ || std::fabs(reading.x - last_.x) > kMovingG ||
                       std::fabs(reading.y - last_.y) > kMovingG || std::fabs(reading.z - last_.z) > kMovingG;
    if (moved) moved_ms_ = ms;
    have_last_ = true;
    last_ = reading;
}

void Pace::input(int64_t ms) { moved_ms_ = ms; }

bool Pace::slow(bool external, int64_t ms) const
{
    return !external && have_last_ && ms - moved_ms_ >= kStillMs;
}

std::string Pace::take_change(bool external, int64_t ms)
{
    return was_slow_ || by_input_ || active_ms_ != 0 || external || ms < 0 ? std::string() : std::string();
}

ProbeVariant PowerProbe::update(int64_t ms, bool external, std::optional<int> ma, uint32_t interrupts, bool active)
{
    running_ = external || active || ma || interrupts || ms;
    start_ms_ = sampled_ms_ = period_ = cycle_sum_ = cycle_count_ = 0;
    cycle_interrupts_ = interrupts_ = 0;
    cycle_active_ = false;
    sum_[0] = count_[0] = 0;
    return ProbeVariant::Base;
}

void PowerProbe::finish_period() {}

std::string PowerProbe::take_cycle() { return cycle_; }

std::string PowerProbe::line() const { return {}; }

}  // namespace hud
