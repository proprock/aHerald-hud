#pragma once

// How fast the CPU runs, and the touch panel's probe (HUD-043 steps 8 and 9). Pure, so both are
// tested on the host with controlled time.

#include <cstdint>
#include <optional>
#include <string>

#include "orientation.h"

namespace hud {

// Whether the CPU may run slow (40 MHz) on battery: only once the accelerometer has seen no
// movement for kStillMs and no button or touch came in that time. Any movement, input or the cable
// makes it fast (80 MHz) again at once (owner, 2026-12-06).
class Pace {
public:
    static constexpr int64_t kStillMs = 5000;
    // A change of acceleration between readings that counts as movement, in g: well above the
    // sensor's noise, well below a pick-up.
    static constexpr float kMovingG = 0.05F;

    // An accelerometer reading at local time `ms`.
    void feed(const Reading &reading, int64_t ms);
    // A button press or a touch at `ms`.
    void input(int64_t ms);
    // Whether the CPU may run slow at `ms`. Never on the cable, nor before the first reading.
    bool slow(bool external, int64_t ms) const;

private:
    bool have_last_ = false;
    Reading last_;
    int64_t moved_ms_ = 0;
};

// The probe build's measurement of the touch panel's draw (HUD-043 step 8): on battery the panel
// sleeps every other kPeriodMs, and the gauge's current is averaged for each state from samples
// every kSampleMs, skipping kSettleMs after each switch while the gauge's average catches up.
class TouchProbe {
public:
    static constexpr int64_t kPeriodMs = 180000;
    static constexpr int64_t kSettleMs = 60000;
    static constexpr int64_t kSampleMs = 10000;

    // Takes the time, the power and the gauge's current (none when unknown); returns whether the
    // touch panel should sleep now. On the cable it never sleeps and nothing is sampled; the
    // period starts again, awake, when the battery takes over.
    bool update(int64_t ms, bool external, std::optional<int> ma);
    // `TOUCH ON -73MA 12, OFF -70MA 12`: each state's average and its sample count; empty before
    // the first sample.
    std::string line() const;
    // Once, after the update that ended a period (or the cable cut it): that period's state, average
    // and sample count, `PROBE ON -80MA 12`, for the problem log; empty otherwise or when the period
    // had no sample.
    std::string take_cycle();

private:
    void finish_period();

    bool running_ = false;
    int64_t start_ms_ = 0;
    int64_t sampled_ms_ = 0;
    int64_t sum_[2] = {0, 0};
    int count_[2] = {0, 0};
    int64_t period_ = 0;      // the running period's index
    int64_t cycle_sum_ = 0;   // its samples
    int cycle_count_ = 0;
    std::string cycle_;       // the last finished period's line, until taken
};

}  // namespace hud
