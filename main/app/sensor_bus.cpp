#include "sensor_bus.h"

#include <string>

#include "debug_log.h"
#include "driver/gpio.h"
#include "pin_config.h"

namespace app {

namespace {

std::string levels()
{
    // SDA/SCL, short: a problem and an event hold under 60 characters.
    return std::to_string(gpio_get_level(static_cast<gpio_num_t>(PIN_SENSOR_SDA))) + "/" +
           std::to_string(gpio_get_level(static_cast<gpio_num_t>(PIN_SENSOR_SCL)));
}

bool held()
{
    return gpio_get_level(static_cast<gpio_num_t>(PIN_SENSOR_SDA)) == 0 ||
           gpio_get_level(static_cast<gpio_num_t>(PIN_SENSOR_SCL)) == 0;
}

}  // namespace

void sensor_bus_check(i2c_master_bus_handle_t bus)
{
    if (bus == nullptr || !held()) return;
    const std::string before = levels();
    // On the ESP32-S3 the controller clocks SCL until SDA is let go, then sends a STOP.
    const esp_err_t result = i2c_master_bus_reset(bus);
    debug_problem("bus held " + before + ", reset " + esp_err_to_name(result) + ", now " + levels());
}

}  // namespace app
