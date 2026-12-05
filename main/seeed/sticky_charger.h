#pragma once

#include "esp_err.h"

// Enables the onboard charger and configures external-power detection.
esp_err_t sticky_charger_init();

// Lets the charger charge or holds it off (HUD-045: eco charge); the board still runs from the
// cable through the charger's power path.
esp_err_t sticky_charger_enable(bool enable);

// Returns true while USB/external power is present. The legacy parameter name
// does not mean that battery charging current or full-charge status is measured.
esp_err_t sticky_charger_read(bool &charging);
