#pragma once

#include "driver/i2c_master.h"
#include "esp_err.h"

enum class StickyImuOrientation {
    Unknown,
    ArrowUp,
    ArrowDown,
    ArrowLeft,
    ArrowRight,
    FaceUp,
    FaceDown,
};

struct StickyImuState {
    float acceleration_x_g = 0.0F;
    float acceleration_y_g = 0.0F;
    float acceleration_z_g = 0.0F;
    StickyImuOrientation orientation = StickyImuOrientation::Unknown;
    bool valid = false;
};

// Initializes the LSM6DS3TR-C accelerometer on the shared sensor I2C bus.
esp_err_t sticky_imu_init(i2c_master_bus_handle_t bus);

// Starts stable-orientation monitoring and posts AppEvent::OrientationChanged.
esp_err_t sticky_imu_start_monitoring();
// Pauses monitoring and powers down the accelerometer. start_monitoring()
// restores sampling if deep-sleep preparation fails.
esp_err_t sticky_imu_stop_monitoring();

// Copies the latest stable state collected by the monitoring task.
esp_err_t sticky_imu_get_state(StickyImuState &state);
// How often the monitoring task reads the accelerometer; 100 ms until set (HUD-043).
void sticky_imu_set_interval_ms(uint32_t ms);
// The accelerometer at 104 Hz in high-performance mode (true) or 12.5 Hz in low-power mode, for the
// probe build's measurement (HUD-043).
esp_err_t sticky_imu_set_high_rate(bool high);
