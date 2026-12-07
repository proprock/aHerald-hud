#pragma once

// The GT911 touch panel (HUD-009): powers it, polls it every 30 ms like Seeed's dashboard, and turns
// each press-to-release stroke into a point pair on the panel's own 800 x 480 canvas.

#include <cstdint>

#include "esp_err.h"
#include "touch.h"

namespace app {

// A stroke from press to release, in panel coordinates.
struct Stroke {
    hud::Point from;
    hud::Point to;
    bool hold = false;  // a finger held still (HUD-056), sent while it rests; its release sends nothing
};

esp_err_t touch_start();
// The next finished stroke; false when there is none. Each is announced by AppEvent::Touched.
bool touch_take(Stroke &stroke);

// Puts the GT911 into its sleep mode (true) or wakes it (false), for the probe build's measurement
// (HUD-043 step 8). Asleep, a touch does nothing and wakes nothing.
esp_err_t touch_sleep(bool sleep);

// How many times INT has fired since boot, for the probe build.
uint32_t touch_interrupts();

}  // namespace app
