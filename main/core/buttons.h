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

// Whether a finger that went down at `from`, rests at `now` and has stayed `held_ms` makes a long
// tap (HUD-056): still within a tap's reach after as long as OK held.
bool held(Point from, Point now, int64_t held_ms);

// The click sound (HUD-042): what a press or a gesture sounds like, and for how long.
enum class Click { None, Short, Long };
Click click_for(const Prefs &prefs, Button button);
Click click_for(const Prefs &prefs, GestureKind gesture);
int click_ms(Click click);

// A beep: the buzzer's frequency, its duty in 1024ths (512, half, is the loudest a piezo gives) and
// how long (HUD-047).
struct Tone {
    int hz = 0;
    int duty = 0;
    int ms = 0;
};
// The wait beep at its volume, on the buzzer's resonance; the volume's steps grow to HIGH, the
// loudest; no sound for Volume::Off.
Tone wait_tone(Volume volume);
// A click is only feedback that a press or tap was taken: quiet, off the resonance, the same at any
// wait volume; no sound for Click::None.
Tone click_tone(Click click);
// What changing Settings item `item` to `after` plays, so the owner hears the choice (HUD-047): the
// wait beep at its new volume, a click when the click sound comes on; nothing otherwise.
Tone setting_tone(const Prefs &after, int item);

}  // namespace hud
