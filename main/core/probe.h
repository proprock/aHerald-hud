#pragma once

#include <cstdint>

namespace hud {

// A sensor missing at boot (the fuel gauge, the RTC) is looked for again (HUD-083): on 2026-12-13
// a restart left the sensor bus without them for hours, until the next restart. The display loop
// asks with each draw, so looking never wakes the device by itself; the pause between tries starts
// at kProbeFirstPauseMs after boot and doubles up to kProbeMaxPauseMs.
constexpr int64_t kProbeFirstPauseMs = 60 * 1000;
constexpr int64_t kProbeMaxPauseMs = 15 * 60 * 1000;

class ProbeRetry {
public:
    // Whether to look for the sensor now (milliseconds since boot, when the boot's own probe ran);
    // a sensor present is never looked for. A true answer counts as a try.
    bool due(bool missing, int64_t now_ms);

private:
    int64_t last_ms_ = 0;
    int64_t pause_ms_ = kProbeFirstPauseMs;
};

}  // namespace hud
