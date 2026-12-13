#pragma once

// The sensor I2C bus at boot (HUD-083): a restart does not power the sensors off, so one cut short
// in a transfer may still hold SDA low; the bus is checked before the sensors are probed.

#include "driver/i2c_master.h"

namespace app {

// Frees the bus if SDA or SCL is held low (SCL pulses, then a STOP) and logs the lines' levels
// before and after as a problem, "bus held 0/1, reset ESP_OK, now 1/1" (SDA/SCL); a free bus is
// left alone and logs nothing.
void sensor_bus_check(i2c_master_bus_handle_t bus);

}  // namespace app
