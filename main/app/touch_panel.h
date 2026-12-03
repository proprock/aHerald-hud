#pragma once

// The GT911 touch panel (HUD-009): powers it, polls it every 30 ms like Seeed's dashboard, and turns
// each press-to-release stroke into a point pair on the panel's own 800 x 480 canvas.

#include "esp_err.h"
#include "touch.h"

namespace app {

// A stroke from press to release, in panel coordinates.
struct Stroke {
    hud::Point from;
    hud::Point to;
};

esp_err_t touch_start();
// The next finished stroke; false when there is none. Each is announced by AppEvent::Touched.
bool touch_take(Stroke &stroke);

}  // namespace app
