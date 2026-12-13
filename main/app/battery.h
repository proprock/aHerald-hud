#pragma once

// The battery's state of charge from the BQ27220 fuel gauge on the sensor I2C bus.

#include "driver/i2c_master.h"
#include "esp_err.h"

#include <optional>

namespace app {

esp_err_t battery_init(i2c_master_bus_handle_t bus);
// The state of charge, 0..100, or -1 when the gauge is missing or the read failed.
int battery_percent();
// Whether the gauge answered at its last init (HUD-083).
bool battery_found();
// The gauge's average current in mA (negative drawn, positive charging), or nothing when the gauge
// is missing or the read failed (HUD-043).
std::optional<int> battery_current_ma();
// The gauge's remaining charge in mAh, or nothing as above (HUD-043).
// The cell's voltage in mV; none when the gauge cannot be read (HUD-046).
std::optional<int> battery_voltage_mv();
std::optional<int> battery_remaining_mah();

}  // namespace app
