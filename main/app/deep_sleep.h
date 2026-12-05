#pragma once

// Deep sleep on battery when no network is in reach (HUD-044): hud::SleepRule decides when; this
// puts the board to sleep until UP, DOWN, OK or the cable, and waking is a restart.

#include "esp_err.h"

namespace app {

// Holds the board's power and its outputs, arms the wakeups and sleeps; returns only when it could
// not (an error, or the cable or a button is already there), having armed nothing that stays.
// Call with the panel in standby and the last frame on it.
esp_err_t deep_sleep_start();

// After a wake by a button: waits, at most a few seconds, until no button is down, so the press
// that woke the device only wakes it. Call before the buttons start.
void deep_sleep_wait_released();

}  // namespace app
