#pragma once

#include <cstdint>

#include "esp_err.h"

// Initializes the onboard buzzer for a single short feedback tone.
esp_err_t sticky_buzzer_init();

// Plays one short, blocking button-feedback beep.
esp_err_t sticky_buzzer_beep();

// Plays one blocking beep of `duration_ms` (HUD-042: the click sound).
esp_err_t sticky_buzzer_beep_ms(uint32_t duration_ms);
