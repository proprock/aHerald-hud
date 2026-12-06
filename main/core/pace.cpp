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

bool TouchProbe::update(int64_t ms, bool external, std::optional<int> ma)
{
    if (external) {
        running_ = false;
        return false;
    }
    if (!running_) {
        running_ = true;
        start_ms_ = ms;
        sampled_ms_ = ms - kSampleMs;
    }
    const int64_t elapsed = ms - start_ms_;
    const int state = static_cast<int>((elapsed / kPeriodMs) % 2);
    if (ma && elapsed % kPeriodMs >= kSettleMs && ms - sampled_ms_ >= kSampleMs) {
        sampled_ms_ = ms;
        sum_[state] += *ma;
        ++count_[state];
    }
    return state == 1;
}

std::string TouchProbe::take_cycle() { return period_ + cycle_sum_ + cycle_count_ < 0 ? cycle_ : std::string(); }

std::string TouchProbe::line() const
{
    std::string line;
    const char *names[] = {"ON", "OFF"};
    for (int state = 0; state < 2; ++state) {
        if (count_[state] == 0) continue;
        const long average = std::lround(static_cast<double>(sum_[state]) / count_[state]);
        line += (line.empty() ? "TOUCH " : ", ") + std::string(names[state]) + " " + std::to_string(average) +
                "MA " + std::to_string(count_[state]);
    }
    return line;
}

}  // namespace hud
