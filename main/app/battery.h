#pragma once

// The battery's state of charge from the BQ27220 fuel gauge on the sensor I2C bus.

#include "driver/i2c_master.h"
#include "esp_err.h"

namespace app {

esp_err_t battery_init(i2c_master_bus_handle_t bus);
// The state of charge, 0..100, or -1 when the gauge is missing or the read failed.
int battery_percent();

}  // namespace app
