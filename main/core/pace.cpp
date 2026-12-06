#include "pace.h"

#include <cmath>
#include <cstdlib>

namespace hud {

void Pace::feed(const Reading &reading, int64_t ms)
{
    const bool moved = !have_last_ || std::fabs(reading.x - last_.x) > kMovingG ||
                       std::fabs(reading.y - last_.y) > kMovingG || std::fabs(reading.z - last_.z) > kMovingG;
    if (moved) {
        moved_ms_ = ms;
        by_input_ = false;
    }
    have_last_ = true;
    last_ = reading;
}

void Pace::input(int64_t ms)
{
    moved_ms_ = ms;
    by_input_ = true;
}

bool Pace::slow(bool external, int64_t ms) const
{
    return !external && have_last_ && ms - moved_ms_ >= kStillMs;
}

std::string Pace::take_change(bool external, int64_t ms)
{
    const bool now_slow = slow(external, ms);
    if (now_slow == was_slow_) return {};
    was_slow_ = now_slow;
    if (now_slow) return "STILL AFTER " + std::to_string((ms - active_ms_) / 1000) + "S";
    active_ms_ = ms;
    return std::string("ACTIVE ") + (external ? "CABLE" : by_input_ ? "INPUT" : "MOTION");
}

namespace {

const char *const kVariantNames[] = {"BASE", "TOUCH OFF", "SD ON", "IMU 104HZ"};
const char kVariantLetters[] = {'B', 'T', 'S', 'I'};

long average(int64_t sum, int count) { return std::lround(static_cast<double>(sum) / count); }

}  // namespace

ProbeVariant PowerProbe::update(int64_t ms, bool external, std::optional<int> ma, uint32_t interrupts, bool active)
{
    interrupts_ = interrupts;
    if (external) {
        if (running_) finish_period();
        running_ = false;
        return ProbeVariant::Base;
    }
    if (!running_) {
        running_ = true;
        start_ms_ = ms;
        sampled_ms_ = ms - kSampleMs;
        period_ = 0;
        cycle_interrupts_ = interrupts;
        cycle_active_ = false;
    }
    const int64_t elapsed = ms - start_ms_;
    const int64_t period = elapsed / kPeriodMs;
    if (period != period_) {
        finish_period();
        period_ = period;
    }
    if (active) cycle_active_ = true;
    const int variant = static_cast<int>(period_ % kVariants);
    if (ma && elapsed % kPeriodMs >= kSettleMs && ms - sampled_ms_ >= kSampleMs) {
        sampled_ms_ = ms;
        sum_[variant] += *ma;
        ++count_[variant];
        cycle_sum_ += *ma;
        ++cycle_count_;
    }
    return static_cast<ProbeVariant>(variant);
}

void PowerProbe::finish_period()
{
    if (cycle_count_ > 0) {
        cycle_ = std::string("PROBE ") + kVariantNames[period_ % kVariants] + " " +
                 std::to_string(average(cycle_sum_, cycle_count_)) + "MA " + std::to_string(cycle_count_) + " I" +
                 std::to_string(interrupts_ - cycle_interrupts_) + (cycle_active_ ? " ACT" : "");
    }
    cycle_sum_ = 0;
    cycle_count_ = 0;
    cycle_interrupts_ = interrupts_;
    cycle_active_ = false;
}

std::string PowerProbe::take_cycle()
{
    std::string cycle;
    cycle.swap(cycle_);
    return cycle;
}

std::string PowerProbe::line() const
{
    std::string line;
    for (int variant = 0; variant < kVariants; ++variant) {
        if (count_[variant] == 0) continue;
        line += (line.empty() ? "PROBE " : " ") + std::string(1, kVariantLetters[variant]) +
                std::to_string(average(sum_[variant], count_[variant]));
    }
    return line;
}

}  // namespace hud
