#pragma once

// Keeping the CPU out of light sleep while work that sleep would cut short goes on (HUD-043): a
// panel refresh with its BUSY wait, and a beep, whose LEDC clock stops in light sleep. Without
// power management (CONFIG_PM_ENABLE unset) it does nothing.

#include <cstdint>

#include "esp_err.h"

namespace app {

// Creates the lock; call once at boot before any Awake. Without it, Awake does nothing.
esp_err_t awake_init();

// Keeps the board's outputs at their levels through light sleep. IDF's workaround for an ESP32-S3
// erratum (ESP_SLEEP_GPIO_RESET_WORKAROUND) releases every pin while asleep, and that would let go
// of POWER_HOLD and POWER_LOCK (the board's power on battery), the panel's power, reset and select,
// the SD card's, the touch panel's and the charger's enable. Inputs keep the workaround. Call once
// every output is configured.
esp_err_t keep_outputs_in_sleep();

// Holds the lock while it lives; holds nest.
class Awake {
public:
    Awake();
    ~Awake();
    Awake(const Awake &) = delete;
    Awake &operator=(const Awake &) = delete;
};

// How long Awake held the CPU since boot, in milliseconds (HUD-059).
int64_t awake_held_ms();

// Holds the APB clock at 80 MHz while it lives, for a beep: the LEDC counts from APB, which follows
// the CPU down to 40 MHz when nothing holds it (HUD-043). Holds nest.
class FastClock {
public:
    FastClock();
    ~FastClock();
    FastClock(const FastClock &) = delete;
    FastClock &operator=(const FastClock &) = delete;
};

// Holds 80 MHz (true) or lets the CPU drop to 40 MHz (false) as hud::Pace decides; repeated calls
// with the same value do nothing.
void pace_fast(bool fast);

}  // namespace app
