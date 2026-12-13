#pragma once

// Deep sleep on battery when no network is in reach (HUD-044): hud::SleepRule decides when; this
// puts the board to sleep until UP, DOWN, OK or the cable, and waking is a restart.

#include <cstdint>
#include <optional>
#include <vector>

#include "esp_err.h"

namespace app {

// Holds the board's power and its outputs, arms the wakeups and sleeps; returns only when it could
// not (an error, or the cable or a button is already there), having armed nothing that stays.
// Call with the panel in standby and the last frame on it. `resume` (hud::encode_resume) is kept in
// RTC memory for the wake. With `timer_ms`, a timer wakes it too (the weather station, HUD-089).
esp_err_t deep_sleep_start(uint32_t resume, std::optional<int64_t> timer_ms = std::nullopt);
// After a wake from deep sleep, the word deep_sleep_start() kept, once; empty after any other start.
std::optional<uint32_t> deep_sleep_resume();

// Switches the board off (HUD-049) as Seeed's peripherals example does: POWER_HOLD low, then a
// pulse on POWER_LOCK, which clocks the power latch off; on battery the board loses power and comes
// back as its power button brings it. Returns only when it is still running 2 s later (the
// cable powers it), having held its power again.
esp_err_t power_off();

// What woke the device from deep sleep, in the debug log's words (HUD-059): "up", "down", "ok",
// "cable", "timer" (HUD-089), or "none" after any other start.
const char *deep_sleep_wake_source();
// The weather station's forecast kept in RTC fast memory through the deep sleep (HUD-089),
// hud::encode_kept_forecast's bytes; empty clears it. Main task only.
void deep_sleep_keep(const std::vector<uint8_t> &bytes);
// After a wake from deep sleep, what deep_sleep_keep() kept (hud::decode_kept_forecast checks it);
// nothing after any other start.
const uint8_t *deep_sleep_kept(size_t &size);
// Whether the weather station's timer woke the device (HUD-089).
bool deep_sleep_timer_wake();
// After a wake by a button: waits, at most a few seconds, until no button is down, so the press
// that woke the device only wakes it. Call before the buttons start.
void deep_sleep_wait_released();

}  // namespace app
