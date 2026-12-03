// Adapted from Seeed's examples/esp-idf/dashboard/main/devices/sticky_touch.cpp (MIT, see
// NOTICE.md): the power-up, the bus, the polling and the coordinate transform are theirs; strokes
// go to a queue for the display loop instead of being classified here, since what a stroke means
// depends on how the device stands.
#include "touch_panel.h"

#include <algorithm>
#include <cstdint>

#include "app_event.h"
#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "gt911.h"
#include "pin_config.h"

namespace app {

namespace {

constexpr char kTag[] = "touch";
constexpr uint16_t kDisplayWidth = 800;
constexpr uint16_t kDisplayHeight = 480;
constexpr uint16_t kPortraitWidth = 480;
constexpr uint16_t kPortraitHeight = 800;
constexpr TickType_t kPollInterval = pdMS_TO_TICKS(30);

i2c_master_bus_handle_t s_bus = nullptr;
GT911 s_controller;
QueueHandle_t s_strokes = nullptr;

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

void task(void *)
{
    bool touching = false;
    Stroke stroke;
    TickType_t next_poll = xTaskGetTickCount();
    while (true) {
        GTPoint point = {};
        const int8_t count = s_controller.read_points(&point, 1);
        if (count == GT911::kNoUpdate) {
            // No fresh report is not a release.
        } else if (count > 0) {
            stroke.to = to_canvas(point.x, point.y);
            if (!touching) stroke.from = stroke.to;
            touching = true;
        } else if (count == 0 && touching) {
            touching = false;
            if (xQueueSend(s_strokes, &stroke, 0) == pdTRUE) app_event_post(AppEvent::Touched);
        } else if (count < 0) {
            touching = false;
        }
        vTaskDelayUntil(&next_poll, kPollInterval);
    }
}

}  // namespace

esp_err_t touch_start()
{
    s_strokes = xQueueCreate(4, sizeof(Stroke));
    if (s_strokes == nullptr) return ESP_ERR_NO_MEM;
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

}  // namespace app
