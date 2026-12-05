#pragma once

#include <cstdint>

#include "esp_err.h"

// Initializes the onboard buzzer for a single short feedback tone.
esp_err_t sticky_buzzer_init();

// Plays one short, blocking button-feedback beep.
esp_err_t sticky_buzzer_beep();

// Plays one blocking beep of `hz`, at `duty` of 1024 (512, half, is the loudest), for `duration_ms`
// (HUD-047: the wait beep's volume and the quiet click).
esp_err_t sticky_buzzer_tone(uint32_t hz, uint32_t duty, uint32_t duration_ms);
