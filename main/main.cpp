// aHerald HUD firmware for the reTerminal Sticky: shows aHerald's read-only snapshot of agent
// sessions and quota, received over USB or polled over Wi-Fi (aHerald docs/hud-protocol.md).
// Boot: the subsystems start here, then the display loop runs (main/app/display_loop.*, HUD-068).
#include <string>

#include "app_event.h"
#include "awake.h"
#include "battery.h"
#include "board.h"
#include "build_info.h"
#include "cable.h"
#include "core_dump.h"
#include "canvas.h"
#include "debug_log.h"
#include "deep_sleep.h"
#include "display_loop.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_system.h"
#include "loop_watch.h"
#include "model.h"
#include "rtc.h"
#include "screen.h"
#include "sensor_bus.h"
#include "settings.h"
#include "station.h"
#include "sticky_buttons.h"
#include "sticky_buzzer.h"
#include "sticky_charger.h"
#include "sticky_display.h"
#include "sticky_imu.h"
#include "sticky_sht40.h"
#include "touch_panel.h"
#include "usb_link.h"
#include "weather_link.h"
#include "wifi_link.h"

namespace {

constexpr char kTag[] = "ahud";

}  // namespace

extern "C" void app_main()
{
    ESP_LOGI(kTag, "aHerald HUD %s", AHUD_FIRMWARE_VERSION);
    // The kept logs first, so this boot is counted before anything is logged (HUD-059).
    // Before anything installs the GPIO ISR service: no interrupt left from before a software
    // restart may fire (HUD-066).
    app::gpio_interrupts_off();
    app::debug_log_open();
    app::debug_milestone(std::string("start: ") + app::reset_code(esp_reset_reason()) + " " +
                         app::deep_sleep_wake_source());
    // Where a panic stopped, from its core dump in a debug build (HUD-082).
    app::core_dump_report(esp_reset_reason());
    // Where the display loop stood, after a restart by the watchdog (HUD-066).
    app::loop_watch_report();
    ESP_ERROR_CHECK(board_init());
    app::panic_test_start();  // only in a build with AHUD_PANIC_TEST (HUD-082)
    ESP_ERROR_CHECK(app::settings_init());
    // A transfer cut short by a restart may still hold the sensor bus (HUD-083).
    app::sensor_bus_check(board_sensor_i2c_bus());
    app::optional("SHT40", sticky_sht40_init(board_sensor_i2c_bus()));
    app::optional("Fuel gauge", app::battery_init(board_sensor_i2c_bus()));
    app::optional("RTC", app::rtc_init(board_sensor_i2c_bus()));
    // Without the accelerometer the HUD stays in landscape.
    const bool imu_found = sticky_imu_init(board_sensor_i2c_bus()) == ESP_OK &&
                           sticky_imu_start_monitoring() == ESP_OK;
    if (!imu_found) {
        ESP_LOGW(kTag, "Accelerometer unavailable: landscape only");
        app::debug_problem("accelerometer: unavailable");
    }
    ESP_ERROR_CHECK(sticky_display_init());
    ESP_ERROR_CHECK(app_event_init());
    app::model_init();
    // The press that woke the device from deep sleep only wakes it (HUD-044).
    app::deep_sleep_wait_released();
    app::optional("Buttons", sticky_buttons_init());
    app::optional("Buzzer", sticky_buzzer_init());
    app::optional("Power detection", sticky_charger_init());
    app::optional("Touch", app::touch_start());
    // Every output is configured by now; light sleep must not let go of them (HUD-043).
    app::optional("Outputs in sleep", app::keep_outputs_in_sleep());
    static app::PowerPolicy power;
    power.init();
    power.update();

    Canvas *canvas = sticky_display_canvas();
    ESP_ERROR_CHECK(canvas != nullptr ? ESP_OK : ESP_ERR_INVALID_STATE);
    const size_t frame_size = canvas->stride() * canvas->height();
    auto *shown = static_cast<uint8_t *>(heap_caps_calloc(1, frame_size, MALLOC_CAP_SPIRAM));
    ESP_ERROR_CHECK(shown != nullptr ? ESP_OK : ESP_ERR_NO_MEM);
    // The page is drawn upright here, 800 x 480 or 480 x 800 (the same bytes), then turned onto the
    // panel's canvas.
    auto *upright = static_cast<uint8_t *>(heap_caps_calloc(1, frame_size, MALLOC_CAP_SPIRAM));
    ESP_ERROR_CHECK(upright != nullptr ? ESP_OK : ESP_ERR_NO_MEM);
    // The upright frame last sent to the panel: an unchanged page is neither turned nor compared
    // again (HUD-008).
    auto *upright_shown = static_cast<uint8_t *>(heap_caps_calloc(1, frame_size, MALLOC_CAP_SPIRAM));
    ESP_ERROR_CHECK(upright_shown != nullptr ? ESP_OK : ESP_ERR_NO_MEM);
    app::optional("Screenshot", app::screen_init(upright_shown, frame_size));

    // The links log little from here on: their lines share the cable with the frames.
    ESP_ERROR_CHECK(app::usb_link_start());
    // The weather station mode (HUD-087) from the start, so no poll of aHerald comes before the
    // display loop takes over the radio.
    {
        bool external = true;
        sticky_charger_read(external);
        app::wifi_link_station(hud::station_active(app::prefs_load(), external), true);
    }
    app::optional("Wi-Fi", app::wifi_link_start());
    app::optional("Weather", app::weather_link_start());
    esp_log_level_set("*", ESP_LOG_WARN);

    // The loop's state lives in this one static instance, not on the main task's stack (HUD-068).
    static app::DisplayLoop loop(
        app::LoopParts{canvas, frame_size, shown, upright, upright_shown, imu_found, &power});
    loop.run();
}
