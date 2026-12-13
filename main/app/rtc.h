#pragma once

// The board's PCF8563 real-time clock (HUD-013), kept in UTC: read once at boot so the Clock page
// has a time before any data, and set from the host's clock when they drift apart.

#include <cstdint>

#include "driver/i2c_master.h"
#include "esp_err.h"

namespace app {

esp_err_t rtc_init(i2c_master_bus_handle_t bus);
// Whether the chip answered at its last init (HUD-083).
bool rtc_found();
// UTC seconds; ESP_ERR_INVALID_STATE when the chip lost its time (low voltage) or holds none.
esp_err_t rtc_read(int64_t &utc_seconds);
esp_err_t rtc_write(int64_t utc_seconds);

}  // namespace app
