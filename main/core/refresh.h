#pragma once

// How a drawn frame reaches the panel (HUD-010). The panel shows four grey levels only after a full
// greyscale refresh. A black-and-white partial refresh is quicker and does not flash; it drives only
// the pixels that differ from the frame shown, all over the panel (a window does not confine it on
// the SSD1677, seen on the Sticky), so greys survive it as long as none of them changes.

#include <cstdint>

namespace hud {

enum class Refresh { None, Partial, Full };

struct RefreshPlan {
    Refresh kind = Refresh::None;
    // The frame to show has grey pixels: a full refresh is a greyscale one.
    bool grey = false;
};

// Compares the frame on the panel (`shown`) with the next one, both canvases of `width` x `height`
// packed four pixels a byte with `stride` bytes a row. `force_full` asks for a full refresh anyway
// (the first frame, OK pressed, after a failure).
RefreshPlan plan_refresh(const uint8_t *shown, const uint8_t *next, int width, int height, int stride,
                         bool force_full);

// Durations and countdowns are drawn to the minute. With a known clock each new minute redraws the
// page; without one a timer does it every kTimerRedrawMs (HUD-043: no wake-up the clock makes
// needless).
constexpr int64_t kTimerRedrawMs = 30'000;
bool timer_redraw_due(bool clock_known, int64_t since_drawn_ms);

}  // namespace hud
