#include "sticky_imu.h"

#include <algorithm>
#include <cmath>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <string>

#include "app_event.h"
#include <cstdio>

#include "debug_log.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "orientation.h"
#include "pin_config.h"

namespace {

constexpr char kTag[] = "sticky_imu";
constexpr uint32_t kI2cClockHz = 400000;
constexpr int kI2cTimeoutMs = 100;
constexpr uint8_t kWhoAmIRegister = 0x0F;
constexpr uint8_t kExpectedWhoAmI = 0x6A;
constexpr uint8_t kAccelerometerControlRegister = 0x10;
constexpr uint8_t kControlRegister3 = 0x12;
// 12.5 Hz, +/-2 g; with XL_HM_MODE set in CTRL6_C, low-power mode (HUD-043: the app reads it at most
// every 100 ms).
constexpr uint8_t kAccelerometer12Hz2g = 0x10;
constexpr uint8_t kControlRegister6 = 0x15;
constexpr uint8_t kAccelerometerLowPower = 0x10;  // XL_HM_MODE: high-performance off
constexpr uint8_t kAccelerometer104Hz2g = 0x40;  // Seeed's rate, for the probe build
constexpr uint8_t kRegisterAutoIncrement = 0x44;  // BDU + IF_INC; keep +/-2g scale.
// The FIFO keeps every sample of the 12.5 Hz between the task's reads, so the turn detection
// smooths all of them while the CPU still wakes only every 500 ms or 2 s on battery (HUD-060).
// Register addresses and values from the LSM6DS3TR-C datasheet, as ST's lsm6ds3tr-c-pid driver
// (BSD-3-Clause) names them.
constexpr uint8_t kFifoControl3 = 0x08;      // FIFO_CTRL3
constexpr uint8_t kFifoAccelerometerNoDecimation = 0x01;  // DEC_FIFO_XL = 1
constexpr uint8_t kFifoControl5 = 0x0A;      // FIFO_CTRL5
constexpr uint8_t kFifoStream12Hz = (1 << 3) | 6;  // ODR_FIFO 12.5 Hz, FIFO_MODE continuous
constexpr uint8_t kFifoBypass = 0;           // FIFO_MODE bypass: empties and stops it
// With no sample for this long while monitoring, the FIFO is started again (HUD-060).
constexpr int64_t kFifoStallMs = 1000;
constexpr uint8_t kFifoStatus1 = 0x3A;       // FIFO_STATUS1..4: unread words, pattern
constexpr uint8_t kFifoDataOut = 0x3E;       // FIFO_DATA_OUT_L
constexpr uint8_t kFifoEmpty = 0x10;         // FIFO_STATUS2
constexpr int kSamplePeriodMs = 80;
// Samples taken from the FIFO per read: 2 s of 12.5 Hz and some to spare.
constexpr size_t kFifoBatch = 32;
// Samples kept for the app between its reads.
constexpr size_t kSampleRing = 64;
constexpr float kAccelerationScaleG = 0.000061F;
constexpr float kOrientationThresholdG = 0.70F;
constexpr int kStableSampleCount = 5;
constexpr TickType_t kPollInterval = pdMS_TO_TICKS(100);
// The interval in use: kPollInterval unless the app slows it on battery (HUD-043).
std::atomic<TickType_t> s_interval{kPollInterval};
constexpr uint32_t kTaskStackSize = 3072;
constexpr UBaseType_t kTaskPriority = 4;

i2c_master_dev_handle_t s_device = nullptr;
TaskHandle_t s_monitor_task = nullptr;
portMUX_TYPE s_state_lock = portMUX_INITIALIZER_UNLOCKED;
StickyImuState s_latest_state = {};
SemaphoreHandle_t s_monitor_lock = nullptr;
// Times the samples at the FIFO's rate (HUD-060).
hud::SampleClock s_clock(kSamplePeriodMs);
// Samples for sticky_imu_take_samples(), oldest first, under s_state_lock (HUD-060).
StickyImuSample s_ring[kSampleRing];
size_t s_ring_first = 0;
size_t s_ring_count = 0;
std::atomic<bool> s_monitor_enabled{false};

esp_err_t write_register(uint8_t reg, uint8_t value)
{
    const uint8_t data[] = {reg, value};
    return i2c_master_transmit(
        s_device, data, sizeof(data), kI2cTimeoutMs);
}

esp_err_t read_registers(uint8_t reg, uint8_t *data, size_t length)
{
    return i2c_master_transmit_receive(
        s_device, &reg, 1, data, length, kI2cTimeoutMs);
}

int16_t read_int16_le(const uint8_t *data)
{
    return static_cast<int16_t>(
        (static_cast<uint16_t>(data[1]) << 8) | data[0]);
}

StickyImuOrientation classify_orientation(float x, float y, float z)
{
    const float abs_x = std::fabs(x);
    const float abs_y = std::fabs(y);
    const float abs_z = std::fabs(z);

    if (abs_z >= kOrientationThresholdG && abs_z > abs_x && abs_z > abs_y) {
        return z >= 0.0F ? StickyImuOrientation::FaceUp
                         : StickyImuOrientation::FaceDown;
    }
    if (abs_x >= kOrientationThresholdG && abs_x > abs_y) {
        // Calibration: -X is the normal landscape down direction.
        return x < 0.0F ? StickyImuOrientation::ArrowDown
                        : StickyImuOrientation::ArrowUp;
    }
    if (abs_y >= kOrientationThresholdG) {
        // Calibration: portrait -Y points toward the physical ground.
        return y < 0.0F ? StickyImuOrientation::ArrowRight
                        : StickyImuOrientation::ArrowLeft;
    }
    return StickyImuOrientation::Unknown;
}

// Starts the FIFO again, bypass then continuous: once the accelerometer was powered down (deep
// sleep, sticky_imu_stop_monitoring) the FIFO in continuous mode stayed empty after it came back,
// and the page no longer turned (HUD-060). The sensor keeps its registers through the ESP32's deep
// sleep, so this is done at every start.
esp_err_t restart_fifo()
{
    esp_err_t result = write_register(kFifoControl3, kFifoAccelerometerNoDecimation);
    if (result == ESP_OK) result = write_register(kFifoControl5, kFifoBypass);
    if (result == ESP_OK) result = write_register(kFifoControl5, kFifoStream12Hz);
    return result;
}

// Reads the samples the FIFO gathered since the last read, oldest first, each with its time
// at the FIFO's rate on from the sample before (s_clock). Returns how many it put into `out`.
esp_err_t read_fifo(StickyImuSample *out, size_t max, size_t &count, int64_t now_ms)
{
    count = 0;
    uint8_t status[4] = {};
    esp_err_t result = read_registers(kFifoStatus1, status, sizeof status);
    if (result != ESP_OK || (status[1] & kFifoEmpty) != 0) return result;
    size_t words = static_cast<size_t>(((status[1] & 0x07) << 8) | status[0]);
    size_t pattern = static_cast<size_t>(((status[3] & 0x03) << 8) | status[2]);
    // Line up on an X word: with only the accelerometer in the FIFO the pattern counts X, Y, Z.
    while (pattern % 3 != 0 && words > 0) {
        uint8_t skip[2];
        result = read_registers(kFifoDataOut, skip, sizeof skip);
        if (result != ESP_OK) return result;
        --words;
        pattern = (pattern + 1) % 3;
    }
    size_t samples = words / 3;
    // When more waited than fit, the older ones are dropped by reading them into the same place.
    uint8_t data[kFifoBatch * 6];
    while (samples > max) {
        const size_t drop = std::min(samples - max, kFifoBatch);
        result = read_registers(kFifoDataOut, data, drop * 6);
        if (result != ESP_OK) return result;
        samples -= drop;
    }
    if (samples == 0) return ESP_OK;
    result = read_registers(kFifoDataOut, data, samples * 6);
    if (result != ESP_OK) return result;
    for (size_t i = 0; i < samples; ++i) {
        StickyImuSample &sample = out[i];
        sample.ms = s_clock.stamp(now_ms, i, samples);
        sample.x_g = read_int16_le(data + i * 6) * kAccelerationScaleG;
        sample.y_g = read_int16_le(data + i * 6 + 2) * kAccelerationScaleG;
        sample.z_g = read_int16_le(data + i * 6 + 4) * kAccelerationScaleG;
    }
    count = samples;
    return ESP_OK;
}

void store_state(const StickyImuState &state)
{
    taskENTER_CRITICAL(&s_state_lock);
    s_latest_state = state;
    taskEXIT_CRITICAL(&s_state_lock);
}

void monitor_task(void *)
{
    StickyImuOrientation candidate = StickyImuOrientation::Unknown;
    StickyImuOrientation stable = StickyImuOrientation::Unknown;
    int candidate_count = 0;
    TickType_t next_read = xTaskGetTickCount();
    int64_t last_sample_ms = esp_timer_get_time() / 1000;

    while (true) {
        xSemaphoreTake(s_monitor_lock, portMAX_DELAY);
        if (!s_monitor_enabled.load()) {
            xSemaphoreGive(s_monitor_lock);
            vTaskDelay(kPollInterval);
            next_read = xTaskGetTickCount();
            continue;
        }
        StickyImuSample batch[kFifoBatch];
        size_t count = 0;
        const int64_t now_ms = esp_timer_get_time() / 1000;
        const esp_err_t result = read_fifo(batch, kFifoBatch, count, now_ms);
        if (result == ESP_OK && count > 0) {
            last_sample_ms = now_ms;
        } else if (result == ESP_OK &&
                   now_ms - last_sample_ms > std::max<int64_t>(kFifoStallMs, 2 * pdTICKS_TO_MS(s_interval.load()))) {
            // A FIFO that stopped giving samples: start it again, and say so (HUD-060).
            const esp_err_t restarted = restart_fifo();
            AHUD_EVENT(std::string("imu: fifo stalled, restart ") + esp_err_to_name(restarted));
            last_sample_ms = now_ms;
        }
        if (result == ESP_OK) {
            for (size_t i = 0; i < count; ++i) {
                const StickyImuSample &taken = batch[i];
#if AHUD_IMU_TRACE
                // Every sample in mg into the debug log, for tuning the turn detection (HUD-060).
                char line[48];
                std::snprintf(line, sizeof line, "imu %lld %d %d %d", static_cast<long long>(taken.ms),
                              static_cast<int>(std::lround(taken.x_g * 1000)),
                              static_cast<int>(std::lround(taken.y_g * 1000)),
                              static_cast<int>(std::lround(taken.z_g * 1000)));
                AHUD_EVENT(line);
#endif
                StickyImuState sample = {};
                sample.acceleration_x_g = taken.x_g;
                sample.acceleration_y_g = taken.y_g;
                sample.acceleration_z_g = taken.z_g;
                sample.orientation = classify_orientation(taken.x_g, taken.y_g, taken.z_g);
                sample.valid = true;
                if (sample.orientation == candidate) {
                    if (candidate_count < kStableSampleCount) ++candidate_count;
                } else {
                    candidate = sample.orientation;
                    candidate_count = 1;
                }

                bool changed = false;
                if (candidate_count >= kStableSampleCount && candidate != stable) {
                    stable = candidate;
                    changed = true;
                }
                sample.orientation = stable;
                taskENTER_CRITICAL(&s_state_lock);
                s_latest_state = sample;
                s_ring[(s_ring_first + s_ring_count) % kSampleRing] = taken;
                if (s_ring_count < kSampleRing) {
                    ++s_ring_count;
                } else {
                    s_ring_first = (s_ring_first + 1) % kSampleRing;
                }
                taskEXIT_CRITICAL(&s_state_lock);
                if (changed) app_event_post(AppEvent::OrientationChanged);
            }
        } else {
            store_state({});
            ESP_LOGE(kTag, "Accelerometer read failed: %s",
                     esp_err_to_name(result));
            AHUD_EVENT(std::string("imu: read failed ") + esp_err_to_name(result));
        }
        xSemaphoreGive(s_monitor_lock);

        vTaskDelayUntil(&next_read, s_interval.load());
    }
}

}  // namespace

esp_err_t sticky_imu_init(i2c_master_bus_handle_t bus)
{
    if (bus == nullptr) {
        return ESP_ERR_INVALID_ARG;
    }
    if (s_device != nullptr) {
        return ESP_OK;
    }

    i2c_device_config_t config = {};
    config.dev_addr_length = I2C_ADDR_BIT_LEN_7;
    config.device_address = LSM6DS3_I2C_ADDR;
    config.scl_speed_hz = kI2cClockHz;

    esp_err_t result = i2c_master_bus_add_device(bus, &config, &s_device);
    if (result != ESP_OK) {
        return result;
    }

    uint8_t who_am_i = 0;
    result = read_registers(kWhoAmIRegister, &who_am_i, 1);
    if (result != ESP_OK || who_am_i != kExpectedWhoAmI) {
        ESP_LOGE(kTag, "Unexpected WHO_AM_I: 0x%02X", who_am_i);
        i2c_master_bus_rm_device(s_device);
        s_device = nullptr;
        return result != ESP_OK ? result : ESP_ERR_NOT_FOUND;
    }

    result = write_register(
        kAccelerometerControlRegister, kAccelerometer12Hz2g);
    if (result == ESP_OK) {
        result = write_register(kControlRegister3, kRegisterAutoIncrement);
    }
    if (result == ESP_OK) {
        result = write_register(kControlRegister6, kAccelerometerLowPower);
    }
    if (result == ESP_OK) {
        result = restart_fifo();
    }
    if (result != ESP_OK) {
        i2c_master_bus_rm_device(s_device);
        s_device = nullptr;
        return result;
    }

    vTaskDelay(pdMS_TO_TICKS(100));
    ESP_LOGI(kTag, "Initialized: address=0x%02X, accelerometer=12.5Hz low-power +/-2g",
             LSM6DS3_I2C_ADDR);
    return ESP_OK;
}

esp_err_t sticky_imu_start_monitoring()
{
    if (s_device == nullptr) {
        return ESP_ERR_INVALID_STATE;
    }
    if (s_monitor_task != nullptr) {
        xSemaphoreTake(s_monitor_lock, portMAX_DELAY);
        esp_err_t result = write_register(kAccelerometerControlRegister,
                                          kAccelerometer12Hz2g);
        if (result == ESP_OK) result = restart_fifo();
        s_monitor_enabled.store(result == ESP_OK);
        xSemaphoreGive(s_monitor_lock);
        return result;
    }
    if (s_monitor_lock == nullptr) {
        s_monitor_lock = xSemaphoreCreateMutex();
        if (s_monitor_lock == nullptr) return ESP_ERR_NO_MEM;
    }
    esp_err_t result = write_register(kAccelerometerControlRegister,
                                      kAccelerometer12Hz2g);
    if (result == ESP_OK) result = restart_fifo();
    if (result != ESP_OK) return result;
    s_monitor_enabled.store(true);
    const BaseType_t created = xTaskCreate(monitor_task,
                       "imu_monitor", kTaskStackSize, nullptr,
                       kTaskPriority, &s_monitor_task);
    if (created != pdPASS) {
        s_monitor_enabled.store(false);
        s_monitor_task = nullptr;
        return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}

esp_err_t sticky_imu_stop_monitoring()
{
    if (s_monitor_task == nullptr) {
        return s_device != nullptr
            ? write_register(kAccelerometerControlRegister, 0) : ESP_OK;
    }
    if (xSemaphoreTake(s_monitor_lock, pdMS_TO_TICKS(500)) != pdTRUE) {
        return ESP_ERR_TIMEOUT;
    }
    s_monitor_enabled.store(false);
    const esp_err_t result = write_register(kAccelerometerControlRegister, 0);
    xSemaphoreGive(s_monitor_lock);
    return result;
}

esp_err_t sticky_imu_get_state(StickyImuState &state)
{
    taskENTER_CRITICAL(&s_state_lock);
    state = s_latest_state;
    taskEXIT_CRITICAL(&s_state_lock);
    return state.valid ? ESP_OK : ESP_ERR_INVALID_STATE;
}

size_t sticky_imu_take_samples(StickyImuSample *out, size_t max)
{
    taskENTER_CRITICAL(&s_state_lock);
    // The newest `max` when more wait.
    while (s_ring_count > max) {
        s_ring_first = (s_ring_first + 1) % kSampleRing;
        --s_ring_count;
    }
    const size_t count = s_ring_count;
    for (size_t i = 0; i < count; ++i) out[i] = s_ring[(s_ring_first + i) % kSampleRing];
    s_ring_first = (s_ring_first + count) % kSampleRing;
    s_ring_count = 0;
    taskEXIT_CRITICAL(&s_state_lock);
    return count;
}

void sticky_imu_set_interval_ms(uint32_t ms)
{
    const TickType_t ticks = pdMS_TO_TICKS(ms);
    s_interval.store(ticks > 0 ? ticks : 1);
}

esp_err_t sticky_imu_set_high_rate(bool high)
{
    if (s_device == nullptr || s_monitor_lock == nullptr) return ESP_ERR_INVALID_STATE;
    xSemaphoreTake(s_monitor_lock, portMAX_DELAY);
    esp_err_t result = write_register(kAccelerometerControlRegister,
                                      high ? kAccelerometer104Hz2g : kAccelerometer12Hz2g);
    if (result == ESP_OK) {
        result = write_register(kControlRegister6, high ? 0 : kAccelerometerLowPower);
    }
    xSemaphoreGive(s_monitor_lock);
    return result;
}
