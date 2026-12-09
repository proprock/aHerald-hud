#pragma once

// The cable plugged in wakes the device at once (HUD-043): on battery, GPIO 9 (external power)
// going high is an interrupt and a light-sleep wakeup, and posts AppEvent::Cable.

#include "esp_err.h"

namespace app {

// Turns off every GPIO's interrupt and light-sleep wakeup (HUD-066). A software restart (a panic,
// the task watchdog) leaves the GPIO matrix as it was, so with the cable in, the level-high
// interrupt armed before would fire again and again once the ISR service is installed, and the
// interrupt watchdog would restart the device in a loop. Call first thing at boot.
void gpio_interrupts_off();

// Adds the interrupt; call after the charger's init configured the pin.
esp_err_t cable_watch_start();
// On battery, arms the wakeup and the interrupt for the cable; on the cable, turns them off (the
// level would keep the CPU awake and fire again and again).
void cable_watch_arm(bool external);

}  // namespace app
