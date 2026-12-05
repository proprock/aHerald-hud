#include "charge.h"

namespace hud {

bool ChargeGate::update(bool eco, std::optional<int> percent)
{
    if (!eco || !percent) {
        charging_ = true;
    } else if (*percent >= kChargeStopPercent) {
        charging_ = false;
    } else if (*percent <= kChargeStartPercent) {
        charging_ = true;
    } else if (!charging_) {
        charging_ = false;
    }
    return *charging_;
}

}  // namespace hud
