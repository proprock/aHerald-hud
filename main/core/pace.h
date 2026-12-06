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
    // Once per change between active and still, for the problem log (HUD-043): `ACTIVE MOTION`,
    // `ACTIVE INPUT` or `ACTIVE CABLE` when it stops being slow, `STILL AFTER 12S` (how long it was
    // active) when it becomes slow; empty while nothing changed. It starts active.
    std::string take_change(bool external, int64_t ms);

private:
    bool have_last_ = false;
    Reading last_;
    int64_t moved_ms_ = 0;
    bool by_input_ = false;  // the last activity was a button or touch, not motion
    bool was_slow_ = false;
    int64_t active_ms_ = 0;  // when it last became active
};

// What the probe build changes in each period (HUD-043 steps 8 and 9): nothing, the touch panel
// asleep, the SD slot powered, the accelerometer at 104 Hz in high-performance mode.
enum class ProbeVariant { Base, TouchOff, SdOn, Imu104 };

// The probe build's measurement (HUD-043): on battery the variants take turns of kPeriodMs, and
// the gauge's current is averaged for each from samples every kSampleMs, skipping kSettleMs after
// each switch while the gauge's average catches up. While the device is active (moved or used, see
// Pace) the caller keeps the touch panel awake; such periods are marked.
class PowerProbe {
public:
    static constexpr int kVariants = 4;
    static constexpr int64_t kPeriodMs = 240000;
    static constexpr int64_t kSettleMs = 90000;
    static constexpr int64_t kSampleMs = 10000;

    // Takes the time, the power, the gauge's current (none when unknown), the touch panel's
    // interrupts since boot and whether the device is active; returns the variant to apply now.
    // On the cable it is Base and nothing is sampled; the turns start again when the battery takes
    // over.
    ProbeVariant update(int64_t ms, bool external, std::optional<int> ma, uint32_t interrupts, bool active);
    // `PROBE B-71 T-59 S-70 I-72`: each variant's average so far; empty before the first sample.
    std::string line() const;
    // Once, after the update that ended a period (or the cable cut it), for the problem log:
    // `PROBE TOUCH OFF -59MA 15 I3 ACT`, the variant, its average and samples, the touch panel's
    // interrupts in the period and ACT when the device was active in it. Empty otherwise or when
    // the period had no sample.
    std::string take_cycle();

private:
    void finish_period();

    bool running_ = false;
    int64_t start_ms_ = 0;
    int64_t sampled_ms_ = 0;
    int64_t period_ = 0;
    int64_t sum_[kVariants] = {};
    int count_[kVariants] = {};
    int64_t cycle_sum_ = 0;
    int cycle_count_ = 0;
    uint32_t cycle_interrupts_ = 0;  // the total at the period's start
    uint32_t interrupts_ = 0;        // the latest total
    bool cycle_active_ = false;
    std::string cycle_;
};

}  // namespace hud
