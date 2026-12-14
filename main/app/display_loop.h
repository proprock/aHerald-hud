#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

#include "about.h"
#include "app_event.h"
#include "canvas.h"
#include "charge.h"
#include "diag.h"
#include "esp_err.h"
#include "esp_pm.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "sdkconfig.h"
#include "nav.h"
#include "orientation.h"
#include "pace.h"
#include "prefs.h"
#include "probe.h"
#include "render.h"
#include "show.h"
#include "sleep.h"
#include "station.h"
#include "weather.h"

namespace app {

// An optional part that did not start: a warning and a problem in the log, and the device goes on.
void optional(const char *name, esp_err_t result);

// Why the device last started, in the diagnostics' words (HUD-059).
const char *reset_code(esp_reset_reason_t reason);

// Light sleep on battery only: with the cable in, the UART must keep receiving. The CPU may go
// down to 40 MHz, with APB, only while hud::Pace lets it (still on battery, app::pace_fast()); a
// beep holds APB at 80 MHz for the LEDC, SPI and I2C take their own locks, and the UART counts from
// the crystal (HUD-043).
class PowerPolicy {
public:
    void init();
    void update();

private:
    bool armed_ = false;
    bool armed_external_ = false;
#if CONFIG_PM_ENABLE
    esp_pm_lock_handle_t lock_ = nullptr;
    bool held_ = false;
#endif
};

// What boot made for the display loop.
struct LoopParts {
    Canvas *canvas;
    size_t frame_size;
    uint8_t *shown;          // the panel's frame as last refreshed
    uint8_t *upright;        // the page drawn upright, then turned onto the canvas
    uint8_t *upright_shown;  // the upright frame last sent to the panel (HUD-008)
    bool imu_found;
    PowerPolicy *power;
};

// The display loop (HUD-068): its state as members, so it lives in one static instance and not on
// the main task's stack, and each pass as stages in a fixed order, marked for the watchdog
// (HUD-066): draw, sleep or off, power and pace, wait, the event, after the event.
class DisplayLoop {
public:
    explicit DisplayLoop(const LoopParts &parts);
    [[noreturn]] void run();

private:
    void draw_frame();
    void sleep_or_off();
    void take_cue();
    TickType_t power_and_pace();
    void on_event(AppEvent event);
    void answer_diag();
    void after_event();
    void track_battery_run();
    void look_for_sensors();
    void weather_station();
    void station_sleep_check();
    void keep_forecast();
    void restore_forecast();
    void keep_page(bool now);
    hud::PowerReading power_reading();

    Canvas *canvas;
    size_t frame_size;
    uint8_t *shown;
    uint8_t *upright;
    uint8_t *upright_shown;
    PowerPolicy &power;
    const bool imu_found;
    bool imu;

    hud::Orientation orientation_shown = hud::Orientation::Landscape;
    hud::Nav nav;
    hud::Device device;
    int setting_items = 0;
    std::optional<hud::BatteryRun> battery_run;
    std::optional<bool> run_external;
    // The minute the Clock page last showed, to redraw it when the next one begins.
    int64_t minute_shown = -1;
    // The weather (HUD-014): when to ask Open-Meteo, and the room's reading, taken once a minute.
    hud::WeatherPoll weather_poll;
    int64_t room_read_ms = 0;
    bool forecast_asked = false;
    hud::StationRadio station_radio;  // the weather station mode's radio (HUD-087)
    // The weather station's deep sleep on Weather (HUD-089): the last button or touch (the start
    // counts, a timer wake does not), whether to keep the panel's picture until the forecast
    // comes, and how long to sleep when it is due.
    int64_t last_input_ms = 0;
    bool hold_draw = false;
    std::optional<int64_t> station_sleep;  // 0: no timer
    std::string forecast_json;             // the forecast's reply, kept through the sleep
    hud::Orientation orientation = hud::Orientation::Landscape;
    hud::Settler settler;
    hud::Pace pace;  // the CPU's clock by motion (HUD-043)
    // For the debug log (HUD-059): why the device goes to sleep, and the link it last logged.
    const char *sleep_why = "";
    [[maybe_unused]] std::optional<hud::Transport> transport_logged;
#if AHUD_POWER_PROBE
    hud::PowerProbe probe;  // the draw of touch, SD and accelerometer (HUD-043 steps 8 and 9)
    bool touch_asleep = false;
    hud::ProbeVariant applied = hud::ProbeVariant::Base;
#endif
    // What the accelerometer settled on, and the orientation a request over USB holds instead until
    // it asks for auto (HUD-019); never stored, so a restart follows the accelerometer again.
    hud::Orientation sensed = hud::Orientation::Landscape;
    std::optional<hud::Orientation> held;
    // The request to answer once the page it asked for is on the panel; 0 for none.
    uint32_t answer_show = 0;
    bool full = true;
    bool draw = true;
    hud::Power power_shown;
    hud::ChargeGate charge_gate;
    // The fuel gauge and the RTC when boot did not find them (HUD-083).
    hud::ProbeRetry gauge_retry;
    hud::ProbeRetry rtc_retry;
    std::optional<bool> charge_set;  // the charger pin's level as last set (HUD-045)
    std::string battery_line;  // the run on battery's line (HUD-043)
    int full_refreshes = 0;  // since boot, for the debug pages (HUD-046)
    int partial_refreshes = 0;
    // Deep sleep on battery out of reach (HUD-044); the start counts as input.
    hud::SleepRule sleep_rule;
    hud::PageKeeper page_keeper{hud::Page::Home};  // the page kept in NVS (HUD-072)
    TickType_t drawn = 0;
    // The power log's period (HUD-059): read when it closes, and once more before deep sleep.
    hud::PowerMeter meter{0};
#if AHUD_DEBUG_LOG
    hud::CurrentWatch current_watch;  // HUD-064
#endif
    // Why the next draw happens, for the measurement build (HUD-008).
    const char *cause = "boot";
};

}  // namespace app
