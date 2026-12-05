#pragma once

#include <optional>

namespace hud {

// Eco charge (HUD-045): on the cable the charger stops at kChargeStopPercent and starts again at
// kChargeStartPercent, so a Sticky that stands on the cable does not sit at 100 %. The owner chose
// 60 to 80 % on 2026-12-05.
constexpr int kChargeStopPercent = 80;
constexpr int kChargeStartPercent = 60;

// Whether the charger may charge, with hysteresis: between the two limits it keeps its last
// decision, so it does not toggle; the first decision there is not to charge. Without eco charge, or
// without a reading from the fuel gauge, it charges, as the board does on its own.
class ChargeGate {
public:
    bool update(bool eco, std::optional<int> percent);
    bool charging() const { return charging_.value_or(true); }

private:
    std::optional<bool> charging_;
};

}  // namespace hud
