// The device handle and bus settings follow Seeed's examples/esp-idf/dashboard sticky_rtc.cpp
// (MIT, see NOTICE.md); the chip itself is driven by their pcf8563 component, unchanged.
#include "rtc.h"

#include <ctime>

#include "clock.h"
#include "pcf8563.h"
#include "pin_config.h"

namespace app {

namespace {

i2c_master_dev_handle_t s_device = nullptr;

}  // namespace

esp_err_t rtc_init(i2c_master_bus_handle_t bus)
{
    if (bus == nullptr) return ESP_ERR_INVALID_ARG;
    if (s_device != nullptr) return ESP_OK;
    i2c_device_config_t config = {};
    config.dev_addr_length = I2C_ADDR_BIT_LEN_7;
    config.device_address = PCF8563_I2C_ADDR;
    config.scl_speed_hz = 400000;
    esp_err_t result = i2c_master_bus_add_device(bus, &config, &s_device);
    if (result != ESP_OK) return result;
    if (!pcf8563_probe(s_device)) {
        i2c_master_bus_rm_device(s_device);
        s_device = nullptr;
        return ESP_ERR_NOT_FOUND;
    }
    return ESP_OK;
}

bool rtc_found()
{
    return s_device != nullptr;
}

esp_err_t rtc_read(int64_t &utc_seconds)
{
    if (s_device == nullptr) return ESP_ERR_INVALID_STATE;
    std::tm time = {};
    if (!pcf8563_get_time(s_device, time)) return ESP_ERR_INVALID_STATE;
    hud::CivilTime civil;
    civil.year = time.tm_year + 1900;
    civil.month = time.tm_mon + 1;
    civil.day = time.tm_mday;
    civil.hour = time.tm_hour;
    civil.minute = time.tm_min;
    civil.second = time.tm_sec;
    utc_seconds = hud::unix_seconds(civil);
    return ESP_OK;
}

esp_err_t rtc_write(int64_t utc_seconds)
{
    if (s_device == nullptr) return ESP_ERR_INVALID_STATE;
    const hud::CivilTime civil = hud::civil_time(utc_seconds);
    std::tm time = {};
    time.tm_year = civil.year - 1900;
    time.tm_mon = civil.month - 1;
    time.tm_mday = civil.day;
    time.tm_hour = civil.hour;
    time.tm_min = civil.minute;
    time.tm_sec = civil.second;
    time.tm_wday = (civil.weekday + 1) % 7;  // Sunday is 0 in std::tm
    return pcf8563_set_time(s_device, time) ? ESP_OK : ESP_FAIL;
}

}  // namespace app
