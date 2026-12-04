#pragma once

#include "nav.h"
#include "prefs.h"
#include "touch.h"

namespace hud {

// Button timings (HUD-041), handed to Espressif's button component by `seeed/sticky_buttons.cpp`.
// The component scans every CONFIG_BUTTON_PERIOD_TIME_MS (5 ms) and debounces over two scans.
//
// A press released within kShortPressMs (and not followed by another) is a short press; the
// component waits that long after the release to rule out a double click. A press still held
// kLongPressMs after it went down is a long one: it fires then, without waiting for the release,
// and its release sends nothing more. Everything between is a short press.
constexpr int kShortPressMs = 180;
constexpr int kLongPressMs = 800;

// Whether a press held `held_ms` from going down is a long press.
constexpr bool is_long_press(int held_ms)
{
    return held_ms >= kLongPressMs;
}

// The click sound (HUD-042): what a press or a gesture sounds like, and for how long.
enum class Click { None, Short, Long };
Click click_for(const Prefs &prefs, Button button);
Click click_for(const Prefs &prefs, GestureKind gesture);
int click_ms(Click click);

}  // namespace hud
