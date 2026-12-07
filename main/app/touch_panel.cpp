// Adapted from Seeed's examples/esp-idf/dashboard/main/devices/sticky_touch.cpp (MIT, see
// NOTICE.md): the power-up, the bus, the polling and the coordinate transform are theirs; strokes
// go to a queue for the display loop instead of being classified here, since what a stroke means
// depends on how the device stands. Between strokes the task waits for the GT911's INT line, which
// also wakes the CPU from light sleep, instead of reading every 30 ms (HUD-043).
#include "touch_panel.h"

#include <algorithm>
#include <atomic>
#include <cstdint>

#include "app_event.h"
#include "buttons.h"
#include "debug_log.h"
#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "esp_attr.h"
#include "esp_log.h"
#include "esp_sleep.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "gt911.h"
#include "pin_config.h"
#include "touch.h"

namespace app {

namespace {

constexpr char kTag[] = "touch";
constexpr uint16_t kDisplayWidth = 800;
constexpr uint16_t kDisplayHeight = 480;
constexpr uint16_t kPortraitWidth = 480;
constexpr uint16_t kPortraitHeight = 800;
constexpr TickType_t kPollInterval = pdMS_TO_TICKS(30);
// Module_Switch1, the configuration byte that holds INT's trigger.
constexpr uint16_t kModuleSwitch1 = 0x804D;
constexpr gpio_num_t kInt = static_cast<gpio_num_t>(PIN_TOUCH_INT);

i2c_master_bus_handle_t s_bus = nullptr;
GT911 s_controller;
QueueHandle_t s_strokes = nullptr;
SemaphoreHandle_t s_report = nullptr;
// touch_sleep()'s state, and what use_int() set up, to restore on waking.
std::atomic<bool> s_asleep{false};
std::atomic<uint32_t> s_interrupts{0};
bool s_interrupt = false;
bool s_active_high = false;

uint16_t scale_coordinate(uint16_t value, uint16_t source_max, uint16_t target_max)
{
    const uint16_t clamped = std::min(value, source_max);
    return static_cast<uint16_t>(
        (static_cast<uint32_t>(clamped) * target_max + source_max / 2U) / source_max);
}

// Seeed's transform: GT911's portrait coordinates to the canvas the app draws on (the display turns
// that canvas by 180 degrees on its way to the panel, and so does this).
hud::Point to_canvas(uint16_t touch_x, uint16_t touch_y)
{
    const uint16_t portrait_x = scale_coordinate(touch_x, kDisplayWidth, kPortraitWidth - 1U);
    const uint16_t mapped_y = std::min(touch_y, kDisplayHeight);
    const uint16_t portrait_y =
        scale_coordinate(kDisplayHeight - mapped_y, kDisplayHeight, kPortraitHeight - 1U);
    const uint16_t framebuffer_x = kDisplayWidth - portrait_y - 1U;
    const uint16_t framebuffer_y = portrait_x;
    return {kDisplayWidth - framebuffer_x - 1, kDisplayHeight - framebuffer_y - 1};
}

void IRAM_ATTR on_int(void *)
{
    BaseType_t woken = pdFALSE;
    s_interrupts.fetch_add(1, std::memory_order_relaxed);
    gpio_intr_disable(kInt);
    xSemaphoreGiveFromISR(s_report, &woken);
    portYIELD_FROM_ISR(woken);
}

// INT on its active level, as an interrupt and as a light-sleep wakeup (both are level only).
bool use_int()
{
    uint8_t module_switch1 = 0;
    if (!s_controller.readRegisters(kModuleSwitch1, &module_switch1, 1)) return false;
    const bool active_high = hud::touch_int_active_high(module_switch1);
    s_active_high = active_high;
    esp_err_t result = gpio_install_isr_service(ESP_INTR_FLAG_IRAM);
    if (result == ESP_ERR_INVALID_STATE) result = ESP_OK;  // the buttons installed it
    if (result == ESP_OK) result = gpio_isr_handler_add(kInt, on_int, nullptr);
    if (result == ESP_OK) result = gpio_wakeup_enable(kInt, active_high ? GPIO_INTR_HIGH_LEVEL : GPIO_INTR_LOW_LEVEL);
    if (result == ESP_OK) result = esp_sleep_enable_gpio_wakeup();
    if (result != ESP_OK) {
        ESP_LOGW(kTag, "INT unused, polling: %s", esp_err_to_name(result));
        debug_problem("touch INT unused, polling", result);
        gpio_intr_disable(kInt);
        return false;
    }
    gpio_intr_disable(kInt);
    return true;
}

class Reader {
public:
    // Reads the controller once and follows the stroke; returns read_points()'s count.
    int8_t read()
    {
        GTPoint point = {};
        const int8_t count = s_controller.read_points(&point, 1);
        const int64_t now = esp_timer_get_time() / 1000;
        if (count == GT911::kNoUpdate) {
            // No fresh report is not a release.
        } else if (count > 0) {
            stroke_.to = to_canvas(point.x, point.y);
            if (!touching_) {
                stroke_.from = stroke_.to;
                stroke_.hold = false;
                down_ms_ = now;
            }
            touching_ = true;
        } else if (count == 0 && touching_) {
            touching_ = false;
            // A long tap was taken while the finger rested; its release is not a tap as well.
            if (!stroke_.hold) send();
        } else if (count < 0) {
            touching_ = false;
        }
        if (touching_ && !stroke_.hold && hud::held(stroke_.from, stroke_.to, now - down_ms_)) {
            stroke_.hold = true;
            send();
        }
        return count;
    }

    bool touching() const { return touching_; }

private:
    void send()
    {
        if (xQueueSend(s_strokes, &stroke_, 0) == pdTRUE) app_event_post(AppEvent::Touched);
    }

    bool touching_ = false;
    int64_t down_ms_ = 0;
    Stroke stroke_;
};

void task(void *)
{
    Reader reader;
    // Polling only when INT could not be set up; it was checked on the Sticky on 2026-12-05.
    const bool interrupt = use_int();
    s_interrupt = interrupt;
    while (true) {
        if (s_asleep.load()) {
            // Asleep (touch_sleep()): nothing to read until it wakes the panel and this task.
            xSemaphoreTake(s_report, portMAX_DELAY);
            continue;
        }
        if (!interrupt || reader.touching()) {
            // Polling: without INT, or following a stroke to its release.
            reader.read();
            vTaskDelay(kPollInterval);
            continue;
        }
        xSemaphoreTake(s_report, 0);  // a pulse from before, while INT was off
        gpio_intr_enable(kInt);
        xSemaphoreTake(s_report, portMAX_DELAY);
        // A report may come a moment after the pulse; then INT has its idle level again.
        if (reader.read() == GT911::kNoUpdate) vTaskDelay(pdMS_TO_TICKS(5));
    }
}

}  // namespace

esp_err_t touch_start()
{
    s_strokes = xQueueCreate(4, sizeof(Stroke));
    s_report = xSemaphoreCreateBinary();
    if (s_strokes == nullptr || s_report == nullptr) return ESP_ERR_NO_MEM;
    gpio_config_t power = {};
    power.pin_bit_mask = 1ULL << PIN_TOUCH_EN;
    power.mode = GPIO_MODE_OUTPUT;
    esp_err_t result = gpio_config(&power);
    if (result == ESP_OK) result = gpio_set_level(static_cast<gpio_num_t>(PIN_TOUCH_EN), 1);
    if (result != ESP_OK) return result;
    vTaskDelay(pdMS_TO_TICKS(250));

    i2c_master_bus_config_t bus = {};
    bus.i2c_port = I2C_NUM_0;
    bus.sda_io_num = static_cast<gpio_num_t>(PIN_TOUCH_SDA);
    bus.scl_io_num = static_cast<gpio_num_t>(PIN_TOUCH_SCL);
    bus.clk_source = I2C_CLK_SRC_DEFAULT;
    bus.glitch_ignore_cnt = 7;
    bus.flags.enable_internal_pullup = 1;
    result = i2c_new_master_bus(&bus, &s_bus);
    if (result != ESP_OK) return result;
    if (!s_controller.begin(PIN_TOUCH_INT, PIN_TOUCH_RST, kDisplayWidth, kDisplayHeight, s_bus)) {
        s_controller.deinit();
        i2c_del_master_bus(s_bus);
        s_bus = nullptr;
        return ESP_ERR_NOT_FOUND;
    }
    ESP_LOGI(kTag, "GT911 at 0x%02X", s_controller.address());
    return xTaskCreate(task, "touch", 4096, nullptr, 5, nullptr) == pdPASS ? ESP_OK : ESP_ERR_NO_MEM;
}

bool touch_take(Stroke &stroke)
{
    return s_strokes != nullptr && xQueueReceive(s_strokes, &stroke, 0) == pdTRUE;
}

esp_err_t touch_sleep(bool sleep)
{
    if (!s_controller.isReady() || s_report == nullptr) return ESP_ERR_INVALID_STATE;
    if (sleep == s_asleep.load()) return ESP_OK;
    if (sleep) {
        s_asleep.store(true);
        gpio_intr_disable(kInt);
        gpio_wakeup_disable(kInt);
        // The driver holds INT low after the command; keep it so through light sleep, where IDF's
        // GPIO workaround would let it float and a high level would wake the GT911.
        if (!s_controller.enterSleepMode()) return ESP_FAIL;
        return gpio_sleep_sel_dis(kInt);
    }
    // Woken by a hardware reset and set up again as at boot: waking by an INT pulse left every second
    // wake drawing about 110 mA more (the probe run of 2026-12-06).
    gpio_sleep_sel_en(kInt);
    s_controller.deinit();
    if (!s_controller.begin(PIN_TOUCH_INT, PIN_TOUCH_RST, kDisplayWidth, kDisplayHeight, s_bus)) {
        debug_problem("touch wake", ESP_ERR_NOT_FOUND);
    }
    esp_err_t result = ESP_OK;
    uint8_t module_switch1 = 0;
    if (s_controller.readRegisters(kModuleSwitch1, &module_switch1, 1))
        s_active_high = hud::touch_int_active_high(module_switch1);
    if (s_interrupt) result = gpio_wakeup_enable(kInt, s_active_high ? GPIO_INTR_HIGH_LEVEL : GPIO_INTR_LOW_LEVEL);
    s_asleep.store(false);
    xSemaphoreGive(s_report);  // the task re-arms INT
    return result;
}

uint32_t touch_interrupts() { return s_interrupts.load(std::memory_order_relaxed); }

}  // namespace app
