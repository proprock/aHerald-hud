#pragma once

// How a drawn frame reaches the panel (HUD-010). The panel shows four grey levels only after a full
// greyscale refresh. A black-and-white partial refresh is quicker and does not flash; it drives only
// the pixels that differ from the frame shown, all over the panel (a window does not confine it on
// the SSD1677, seen on the Sticky), so greys survive it as long as none of them changes.

#include <cstdint>
#include <optional>

#include "weather.h"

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

// What may ask the display loop for a redraw after an event, once a pass (HUD-068).
struct RedrawInput {
    bool turned = false;               // the orientation shown changed
    bool room_changed = false;         // the room's reading changed as the Weather page shows it
    std::optional<int64_t> utc;        // the wall clock in seconds, when known
    bool minute_on = true;             // the DEBUG screen's MINUTE switch (HUD-065)
    int64_t minute_shown = -1;         // the minute the page was last drawn in
    int64_t since_drawn_ms = 0;
    bool cable_changed = false;        // external power came or went
    bool disarmed = false;             // a first press on SLEEP or POWER OFF ran out (HUD-049)
    bool falls_asleep = false;         // the sleep rule is due and the device is not asleep yet
};

// Why to redraw, for the debug log and the debug pages, or nothing. When several hold, the later
// one in this order wins, as each used to overwrite the one before: turn, room, minute, timer,
// power, disarm, sleep.
std::optional<const char *> redraw_cause(const RedrawInput &input);

// Whether the room's reading changed as the Weather page shows it: temperature to 0.1 degree,
// humidity to 1 %. The first reading is a change.
bool indoor_changed(const std::optional<Indoor> &before, const Indoor &now);

// How long the display loop waits for the next event (HUD-068): the accelerometer's poll with it,
// else the timer redraw; with a clock and the MINUTE switch on, no later than 20 ms past the next
// minute, so the status bar's time turns over on time (HUD-015).
int64_t loop_wait_ms(bool imu, int turn_poll_ms, std::optional<int64_t> utc, bool minute_on);

}  // namespace hud
