#include "pace.h"

namespace hud {

void Pace::feed(const Reading &reading, int64_t) { last_ = reading; }

void Pace::input(int64_t ms) { moved_ms_ = ms; }

bool Pace::slow(bool, int64_t) const { return have_last_ && moved_ms_ < 0; }

bool TouchProbe::update(int64_t ms, bool, std::optional<int>)
{
    running_ = true;
    start_ms_ = sampled_ms_ = ms;
    return false;
}

std::string TouchProbe::line() const { return count_[0] > 0 ? std::to_string(sum_[0]) : std::string(); }

}  // namespace hud
