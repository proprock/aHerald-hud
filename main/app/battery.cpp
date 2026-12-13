#include "battery.h"

#include <algorithm>
#include <cstdint>

#include "pin_config.h"

namespace app {

namespace {

// StateOfCharge(), a standard command: two bytes, little-endian, in percent (TI SLUUBD4).
constexpr uint8_t kStateOfCharge = 0x2C;
// AverageCurrent(), a standard command: two bytes, little-endian, signed, in mA (TI SLUUBD4).
constexpr uint8_t kAverageCurrent = 0x0C;
constexpr uint8_t kVoltage = 0x08;  // the cell's voltage, mV (HUD-046)
// RemainingCapacity(), a standard command: two bytes, little-endian, unsigned, in mAh (TI SLUUBD4).
constexpr uint8_t kRemainingCapacity = 0x10;
constexpr uint32_t kI2cClockHz = 400000;
constexpr int kTimeoutMs = 50;

i2c_master_dev_handle_t s_gauge = nullptr;

}  // namespace

esp_err_t battery_init(i2c_master_bus_handle_t bus)
{
    if (bus == nullptr) return ESP_ERR_INVALID_ARG;
    if (s_gauge != nullptr) return ESP_OK;
    i2c_device_config_t config = {};
    config.dev_addr_length = I2C_ADDR_BIT_LEN_7;
    config.device_address = BQ27220_I2C_ADDR;
    config.scl_speed_hz = kI2cClockHz;
    esp_err_t result = i2c_master_bus_add_device(bus, &config, &s_gauge);
    if (result != ESP_OK) return result;
    if (battery_percent() < 0) {
        i2c_master_bus_rm_device(s_gauge);
        s_gauge = nullptr;
        return ESP_ERR_NOT_FOUND;
    }
    return ESP_OK;
}

bool battery_found()
{
    return s_gauge != nullptr;
}

int battery_percent()
{
    if (s_gauge == nullptr) return -1;
    uint8_t bytes[2] = {};
    if (i2c_master_transmit_receive(s_gauge, &kStateOfCharge, 1, bytes, sizeof bytes, kTimeoutMs) !=
        ESP_OK) {
        return -1;
    }
    const int percent = bytes[0] | (bytes[1] << 8);
    return std::clamp(percent, 0, 100);
}

namespace {

// A standard command's two bytes, little-endian; nothing without the gauge or on a failed read.
std::optional<uint16_t> read_word(uint8_t command)
{
    if (s_gauge == nullptr) return std::nullopt;
    uint8_t bytes[2] = {};
    if (i2c_master_transmit_receive(s_gauge, &command, 1, bytes, sizeof bytes, kTimeoutMs) != ESP_OK) {
        return std::nullopt;
    }
    return static_cast<uint16_t>(bytes[0] | (bytes[1] << 8));
}

}  // namespace

std::optional<int> battery_current_ma()
{
    const auto word = read_word(kAverageCurrent);
    if (!word) return std::nullopt;
    return static_cast<int16_t>(*word);
}

std::optional<int> battery_voltage_mv()
{
    const auto word = read_word(kVoltage);
    if (!word) return std::nullopt;
    return static_cast<int>(*word);
}

std::optional<int> battery_remaining_mah()
{
    const auto word = read_word(kRemainingCapacity);
    if (!word) return std::nullopt;
    return static_cast<int>(*word);
}

}  // namespace app
