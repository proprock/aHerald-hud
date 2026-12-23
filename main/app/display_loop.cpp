// The display loop (HUD-068), moved from main.cpp: its state as members of one static
// instance, each pass as stages. The bodies are main.cpp's, unchanged.
#include "display_loop.h"

#include <cstring>
#include <algorithm>
#include <cmath>
#include <optional>
#include "app_event.h"
#include "board.h"
#include "buttons.h"
#include "charge.h"
#include "debug_log.h"
#include "loop_watch.h"
#include "deep_sleep.h"
#include "driver/gpio.h"
#include "esp_system.h"
#include "build_info.h"
#include "canvas.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_pm.h"
#include "esp_timer.h"
#include "firmware_info.h"
#include "frame.h"
#include "model.h"
#include "nav.h"
#include "orientation.h"
#include "pace.h"
#include "pin_config.h"
#include "render.h"
#include "settings.h"
#include "awake.h"
#include "battery.h"
#include "cable.h"
#include "sticky_buttons.h"
#include "sticky_buzzer.h"
#include "sticky_charger.h"
#include "sticky_display.h"
#include "sticky_imu.h"
#include "sticky_sht40.h"
#include "sleep.h"
#include "station.h"
#include "touch.h"
#include "touch_panel.h"
#include "refresh.h"
#include "screen.h"
#include "show.h"
#include "rtc.h"
#include "weather_link.h"
#include "usb_link.h"
#include "wifi_link.h"

namespace {

using app::optional;


constexpr char kTag[] = "ahud";
// A DEBUG screen switch (HUD-065); always on in a release build, which leaves the screen out.
#if AHUD_SWITCHES
#define AHUD_SWITCH(name) (device.switches.name)
#else
#define AHUD_SWITCH(name) true
#endif
// How often the accelerometer's latest reading is looked at for a turn.
// How often the SHT40 is read for the Weather page.
constexpr int64_t kRoomEveryMs = 60'000;


// Why the device last started, for the debug pages (HUD-046).
const char *reset_name(esp_reset_reason_t reason)
{
    switch (reason) {
    case ESP_RST_POWERON: return "POWER ON";
    case ESP_RST_EXT: return "EXTERNAL PIN";
    case ESP_RST_SW: return "SOFTWARE";
    case ESP_RST_PANIC: return "PANIC";
    case ESP_RST_INT_WDT: return "INTERRUPT WATCHDOG";
    case ESP_RST_TASK_WDT: return "TASK WATCHDOG";
    case ESP_RST_WDT: return "WATCHDOG";
    case ESP_RST_DEEPSLEEP: return "DEEP SLEEP";
    case ESP_RST_BROWNOUT: return "BROWNOUT";
    case ESP_RST_SDIO: return "SDIO";
    case ESP_RST_USB: return "USB";
    case ESP_RST_JTAG: return "JTAG";
    default: return "UNKNOWN";
    }
}


// What the debug pages show (HUD-046), read as one is drawn: never a secret or snapshot content.
void fill_debug(hud::DebugInfo &info, const char *cause, const hud::Power &power, const std::string &run)
{
    info.reset = reset_name(esp_reset_reason());
    info.uptime_ms = app::now_ms();
    info.heap_k = static_cast<int>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024);
    info.heap_min_k = static_cast<int>(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL) / 1024);
    info.psram_k = static_cast<int>(heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024);
    // The display loop runs in the main task: in ESP-IDF the high-water mark is the least stack
    // left free since the start, in bytes (HUD-071).
    info.stack_size = CONFIG_ESP_MAIN_TASK_STACK_SIZE;
    info.stack_used = info.stack_size - static_cast<int>(uxTaskGetStackHighWaterMark(nullptr));
    info.woke = cause;
    info.rssi = app::wifi_link_rssi();
    info.poll_ms = app::wifi_link_last_poll_ms();
    info.mv = app::battery_voltage_mv();
    info.ma = app::battery_current_ma();
    info.percent = power.percent;
    info.external = power.external;
    info.charging = power.charging;
    info.run = run;
    app::debug_problems(info.problems, info.problems_total);
}

// One tone of the buzzer, the CPU kept awake for it.
void beep(const hud::Tone &tone)
{
    if (tone.ms <= 0) return;
    const app::Awake awake;  // light sleep would stop the LEDC mid-beep (HUD-043)
    const app::FastClock fast;  // and a slower APB would lower its pitch
    optional("Buzzer", sticky_buzzer_tone(static_cast<uint32_t>(tone.hz), static_cast<uint32_t>(tone.duty),
                                          static_cast<uint32_t>(tone.ms)));
}

// The click sound (HUD-042), before the press or gesture redraws anything.
void click(hud::Click kind) { beep(hud::click_tone(kind)); }


// The button an event stands for. Seeed's button code posts its own names: a long OK press is
// EnterDeepSleep, which here goes Home.
std::optional<hud::Button> button_of(AppEvent event)
{
    switch (event) {
    case AppEvent::PreviousPage: return hud::Button::Up;
    case AppEvent::NextPage: return hud::Button::Down;
    case AppEvent::RefreshPage: return hud::Button::Ok;
    case AppEvent::EnterDeepSleep: return hud::Button::LongOk;
    case AppEvent::DataChanged:
    case AppEvent::OrientationChanged:
    case AppEvent::Touched:
    case AppEvent::WeatherReady:
    case AppEvent::WifiReady:
    case AppEvent::Cable:
    case AppEvent::Diag:
    case AppEvent::Show: break;
    }
    return std::nullopt;
}

const char *event_name(AppEvent event)
{
    switch (event) {
    case AppEvent::PreviousPage: return "up";
    case AppEvent::NextPage: return "down";
    case AppEvent::RefreshPage: return "ok";
    case AppEvent::EnterDeepSleep: return "long-ok";
    case AppEvent::DataChanged: return "data";
    case AppEvent::OrientationChanged: return "imu-event";
    case AppEvent::Touched: return "touch";
    case AppEvent::WeatherReady: return "weather";
    case AppEvent::Show: return "show";
    case AppEvent::WifiReady: return "wifi";
    case AppEvent::Cable: return "cable";
    case AppEvent::Diag: return "diag";
    }
    return "?";
}

// Sets the device's clock, the RTC and the stored offset from `host` seconds and `offset` minutes
// at `now`, by the rule of hud::clock_sync.
void set_clock(hud::Device &device, int64_t now, std::optional<int64_t> host, std::optional<int> offset)
{
    const hud::ClockSync sync = hud::clock_sync(device.clock.utc(now), host, offset, device.utc_offset);
    if (sync.set_rtc) {
        device.clock.set(*host, now);
        optional("Setting the RTC", app::rtc_write(*host));
    }
    if (sync.save_offset) {
        device.utc_offset = offset;
        optional("Saving the UTC offset", app::utc_offset_save(*offset));
    }
}

// Keeps the device's clock, the RTC and the stored offset in step with the host's (HUD-013): this
// reads the snapshot.
void sync_clock(hud::Device &device)
{
    const int64_t now = app::now_ms();
    std::optional<int64_t> host;
    std::optional<int> offset;
    app::model_read([&](const hud::HudState &state, hud::Transport) {
        if (const hud::Snapshot *snapshot = state.snapshot()) {
            host = state.host_now(now);
            offset = snapshot->utc_offset;
        }
    });
    set_clock(device, now, host, offset);
}

// The usage agents a snapshot brings join the AGENTS screen's list, kept in NVS (HUD-080).
void learn_agents(hud::Device &device, hud::Nav &nav)
{
    bool learnt = false;
    app::model_read([&](const hud::HudState &state, hud::Transport) {
        if (const hud::Snapshot *snapshot = state.snapshot()) learnt = hud::learn_usage(device.agents, *snapshot);
    });
    nav.set_agent_entries(hud::agent_entries(device.agents));
    if (learnt) optional("Saving the agents", app::agents_save(device.agents));
}

// What the city picker asked (HUD-014): a search, a city chosen from the last one, or none. The
// state changes are hud's (HUD-068); here the request and NVS.
void apply_city_action(hud::Action action, const hud::View &view, hud::Device &device, hud::WeatherPoll &poll)
{
    hud::WeatherState &weather = device.weather;
    if (action == hud::Action::SearchCity) {
        hud::on_search(weather, !device.provisioned                    ? hud::SearchStart::NoWifi
                                : app::weather_link_search(view.typed) ? hud::SearchStart::Started
                                                                       : hud::SearchStart::Busy);
    } else if (action == hud::Action::ChooseCity) {
        if (const std::optional<hud::City> city = hud::choose_city(weather, view.choice)) {
            optional("Saving the city", app::city_save(*city));
            poll.on_city_changed();
        }
    } else if (action == hud::Action::ClearCity) {
        hud::clear_city(weather);
        optional("Clearing the city", app::city_erase());
        poll.on_city_changed();
    }
}

// A finished weather request: the cities found go to the picker, a forecast to the page. Returns
// whether it was a forecast.
// `kept` takes the reply of a forecast that came, for the deep sleep (HUD-089); `ok` says whether
// it came.
bool take_weather(hud::Device &device, hud::Nav &nav, hud::WeatherPoll &poll, std::string &kept, bool &ok)
{
    ok = false;
    app::WeatherReply reply;
    if (!app::weather_link_take(reply)) return false;
    hud::WeatherState &weather = device.weather;
    if (reply.search) {
        hud::on_search_reply(weather, reply.ok, reply.cities, reply.problem);
        nav.on_search_result(static_cast<int>(weather.found.size()));
        return false;
    }
    const int64_t now = app::now_ms();
    hud::on_forecast(weather, reply.ok, reply.weather, reply.problem, now);
    ok = reply.ok;
    if (reply.ok) kept = std::move(reply.json);
    // In the weather station mode, with no aHerald to give it, the time and the city's offset come
    // from the forecast's reply (HUD-088).
    if (reply.ok && device.station && reply.date_utc) {
        set_clock(device, now, *reply.date_utc + (now - reply.date_ms) / 1000,
                  reply.weather ? reply.weather->utc_offset : std::nullopt);
    }
    if (reply.ok) {
        poll.on_success(now, device.station);
    } else {
        poll.on_failure(now, device.station);
        // The debug log does not live through the deep sleep; the problem log does (HUD-090).
        if (device.station) app::debug_problem("weather station: " + reply.problem);
    }
    return true;
}

}  // namespace

namespace app {

void optional(const char *name, esp_err_t result)
{
    if (result == ESP_OK) return;
    ESP_LOGW(kTag, "%s unavailable: %s", name, esp_err_to_name(result));
    app::debug_problem(name, result);
}

// Why the device last started, in the diagnostics' words (HUD-059).
const char *reset_code(esp_reset_reason_t reason)
{
    switch (reason) {
    case ESP_RST_POWERON: return "power_on";
    case ESP_RST_SW: return "software";
    case ESP_RST_PANIC: return "panic";
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT: return "watchdog";
    case ESP_RST_DEEPSLEEP: return "deep_sleep";
    case ESP_RST_BROWNOUT: return "brownout";
    default: return "other";
    }
}

void PowerPolicy::init()
{
#if CONFIG_PM_ENABLE
    esp_pm_config_t config = {};
    config.max_freq_mhz = 160;
    config.min_freq_mhz = 40;
    config.light_sleep_enable = true;
    optional("Power management", esp_pm_configure(&config));
    optional("Power lock", esp_pm_lock_create(ESP_PM_NO_LIGHT_SLEEP, 0, "usb", &lock_));
#endif
    optional("Awake lock", app::awake_init());
    optional("Cable watch", app::cable_watch_start());
}

void PowerPolicy::update()
{
    bool external = true;
    sticky_charger_read(external);
    // On battery the cable's coming wakes the device at once (HUD-043).
    if (!armed_ || external != armed_external_) {
        app::cable_watch_arm(external);
        armed_ = true;
        armed_external_ = external;
    }
#if CONFIG_PM_ENABLE
    if (lock_ == nullptr || external == held_) return;
    if (external) esp_pm_lock_acquire(lock_);
    else esp_pm_lock_release(lock_);
    held_ = external;
#endif
}

DisplayLoop::DisplayLoop(const LoopParts &parts)
    : canvas(parts.canvas), frame_size(parts.frame_size), shown(parts.shown), upright(parts.upright),
      upright_shown(parts.upright_shown), power(*parts.power), imu_found(parts.imu_found),
      imu(parts.imu_found)
{
#if AHUD_SWITCHES
    // The DEBUG screen of switches, last on Settings (HUD-065); a release build leaves it out.
    nav.set_debug_menu(true);
    device.debug_menu = true;
#endif
    setting_items = hud::kSettingItems + (device.debug_menu ? 1 : 0);
    device.prefs = app::prefs_load();
    device.agents = app::agents_load();
    nav.set_agent_entries(hud::agent_entries(device.agents));
    device.firmware = app::firmware_info();
    device.provisioned = !app::networks_copy().list.empty();
    device.token_set = !app::hud_token().empty();
    device.wifi_problem = app::wifi_link_problem();
    // The Clock's time before any data comes (HUD-013).
    device.utc_offset = app::utc_offset_load();
    {
        int64_t utc = 0;
        const esp_err_t read = app::rtc_read(utc);
        optional("Reading the RTC", read);
        if (read == ESP_OK) device.clock.set(utc, app::now_ms());
    }
    // The last run on battery for About (HUD-043): the gauge's charge is read only when the cable
    // goes or comes, so measuring wakes nothing; the first look, at boot, closes a run that the
    // restart from opening the USB port interrupted.
    battery_run = app::battery_run_load();
    track_battery_run();
    // The weather (HUD-014): the chosen city; the room is read at once.
    device.weather.city = app::city_load();
    room_read_ms = -kRoomEveryMs;
    // A wake from deep sleep comes back on the page it fell asleep on (HUD-049); any other start on
    // the page kept in NVS (HUD-072), else Home. Every start in landscape until the accelerometer
    // settles (HUD-074).
    const std::optional<uint32_t> resume_word = app::deep_sleep_resume();
    const std::optional<hud::Resume> resume = resume_word ? hud::decode_resume(*resume_word) : std::nullopt;
    const std::optional<hud::Page> kept = app::page_load();
    page_keeper = hud::PageKeeper(kept.value_or(hud::Page::Home));
    if (resume) {
        nav.show(resume->page);
        // The weather station's forecast and failures in a row before it slept (HUD-089).
        restore_forecast();
        weather_poll.restore_failures(resume->failures);
    } else if (kept) {
        nav.show(*kept);
    }
    // The weather station's timer woke it (HUD-089): nobody is at it, and the panel still shows the
    // last forecast, so nothing is drawn until the next one comes; if it fails, the device sleeps
    // again with the old picture.
    // The timer and the buttons ask for the forecast at once, the timer since it may fire a few
    // seconds early, a button since someone wants it fresh (HUD-090).
    const hud::StationWake wake = hud::station_wake_of(app::deep_sleep_wake_source());
    if (wake != hud::StationWake::Other) {
        bool external = true;
        sticky_charger_read(external);
        const bool station = hud::station_active(device.prefs, external);
        hud::station_wake(weather_poll, wake, station, app::now_ms());
        if (wake == hud::StationWake::Timer) {
            last_input_ms = -hud::kStationQuietMs;
            hold_draw = station && nav.page() == hud::Page::Weather;
        }
    }
    orientation = hud::Orientation::Landscape;
    // The first frame stands as the device does (HUD-074): wait for the accelerometer's first
    // reading, at most half a second, rather than draw in landscape and turn after it settles.
    if (imu) {
        StickyImuState first;
        for (int waited = 0; waited < 500; waited += 20) {
            if (sticky_imu_get_state(first) == ESP_OK && first.valid) {
                orientation = hud::orientation_for(
                    hud::gravity_of(first.acceleration_x_g, first.acceleration_y_g, first.acceleration_z_g),
                    orientation);
                break;
            }
            vTaskDelay(pdMS_TO_TICKS(20));
        }
    }
    settler = hud::Settler(orientation);
    sensed = orientation;
    // Deep sleep on battery out of reach (HUD-044); the start counts as input.
    sleep_rule.input(app::now_ms());
    drawn = xTaskGetTickCount();
    // The power log's period (HUD-059): read when it closes, and once more before deep sleep.
    meter = hud::PowerMeter(app::now_ms());
}

void DisplayLoop::run()
{
    // A display loop that does not pass within the task watchdog's timeout restarts the device,
    // keeping the logs; its stages are marked so the next start says where it stood (HUD-066).
    optional("Loop watchdog", app::loop_watch_start());
    while (true) {
        app::loop_watch_pass();
        app::loop_watch_stage(hud::LoopStage::Draw);
        if (draw && !hold_draw) {
            draw_frame();
            app::loop_watch_stage(hud::LoopStage::Sleep);
            sleep_or_off();
        } else if (station_sleep) {
            // The weather station sleeps with the picture it has (HUD-089).
            app::loop_watch_stage(hud::LoopStage::Sleep);
            sleep_or_off();
        }
        take_cue();
        app::loop_watch_stage(hud::LoopStage::Power);
        const TickType_t wait = power_and_pace();
        AppEvent event;
        app::loop_watch_stage(hud::LoopStage::Wait);
        if (app_event_wait(event, wait)) {
            app::loop_watch_stage(hud::LoopStage::Event);
            on_event(event);
        }
        after_event();
    }
}

void DisplayLoop::draw_frame()
{
    // Settings saved since boot change NVS's use, which About shows (HUD-023).
    if (nav.page() == hud::Page::About) {
        app::firmware_nvs(device.firmware);
        // The last run on battery, for the LINK & BATTERY view (HUD-043, HUD-046).
        const auto now_utc = device.clock.utc(app::now_ms());
        battery_line = hud::battery_run_line(
            battery_run, now_utc.value_or(battery_run ? battery_run->start_utc : 0),
            battery_run && !battery_run->end_utc ? app::battery_remaining_mah() : std::nullopt);
    }
    device.wifi_joined = app::wifi_link_joined();
    device.wifi_problem = app::wifi_link_problem();
#if AHUD_MEASURE
    const int64_t t_start = esp_timer_get_time();
    int64_t t_locked = 0;
    int64_t t_rendered = 0;
#endif
    Canvas frame(static_cast<uint16_t>(hud::frame_width(orientation)),
                 static_cast<uint16_t>(hud::frame_height(orientation)), upright,
                 frame_size);
    look_for_sensors();
    power_shown.percent = app::battery_percent();
    bool external = false;
    if (sticky_charger_read(external) == ESP_OK) power_shown.external = external;
    nav.on_power(power_shown.external);  // UNPLUG FIRST drawn as it is (HUD-049)
#if AHUD_DEBUG_LOG
    // Spikes of the gauge's current on battery, about once a minute (HUD-064).
    {
        const std::string spike =
            current_watch.update(app::now_ms(), power_shown.external, app::battery_current_ma(),
                                 app::battery_remaining_mah());
        if (!spike.empty()) AHUD_EVENT(spike);
    }
#endif
    // Eco charge (HUD-045): decided with each draw, at least once a minute.
    const bool may_charge = charge_gate.update(
        device.prefs.eco,
        power_shown.percent >= 0 ? std::optional<int>(power_shown.percent) : std::nullopt);
    if (may_charge != charge_set) {
        optional("Charger", sticky_charger_enable(may_charge));
        charge_set = may_charge;
    }
    power_shown.charging = may_charge;
    if (nav.page() == hud::Page::About) {
        fill_debug(device.debug, cause, power_shown, battery_line);
        device.debug.full_refreshes = full_refreshes;
        device.debug.partial_refreshes = partial_refreshes;
    }
    app::model_read([&](const hud::HudState &state, hud::Transport transport) {
#if AHUD_MEASURE
        t_locked = esp_timer_get_time();
#endif
        hud::render(frame, state, nav.view(state), transport, app::now_ms(), power_shown,
                    device);
        if (transport != transport_logged) {
            transport_logged = transport;
            AHUD_EVENT(std::string("link: ") + (transport == hud::Transport::Usb    ? "usb"
                                                      : transport == hud::Transport::WiFi ? "wifi"
                                                                                          : "none"));
        }
#if AHUD_MEASURE
        t_rendered = esp_timer_get_time();
#endif
    });
#if AHUD_MEASURE
    const int64_t t_unlocked = esp_timer_get_time();
#endif
    const bool unchanged = !full && orientation == orientation_shown &&
                           std::memcmp(upright_shown, upright, frame_size) == 0;
    if (!unchanged) hud::rotate_into(frame, *canvas, orientation);
#if AHUD_MEASURE
    const int64_t t_rotated = esp_timer_get_time();
    int64_t t_refreshed = t_rotated;
    int64_t t_standby = t_rotated;
    const char *mode = "same";
#endif
    // A grey mascot gets a Gray4 full refresh; text beside it a partial one, which drives
    // only the changed pixels, so the greys stay (HUD-010).
    const hud::RefreshPlan plan =
        unchanged ? hud::RefreshPlan{}
                  : hud::plan_refresh(shown, canvas->data(), canvas->width(), canvas->height(),
                                      canvas->stride(), full);
    if (plan.kind != hud::Refresh::None) {
        // No light sleep from the first byte to standby: on battery it cut refreshes short
        // during the BUSY wait and left the panel grey (HUD-043).
        const app::Awake awake;
        [[maybe_unused]] const int64_t refresh_start = esp_timer_get_time();
        esp_err_t result = ESP_OK;
        if (plan.kind == hud::Refresh::Full) {
            result = plan.grey ? sticky_display_refresh() : sticky_display_refresh_monochrome();
        } else {
            result = sticky_display_refresh_partial(plan.grey);
        }
        if (result == ESP_OK) {
            ++(plan.kind == hud::Refresh::Full ? full_refreshes : partial_refreshes);
            std::memcpy(shown, canvas->data(), frame_size);
            // The frame a screenshot over USB sends (HUD-018).
            app::screen_update(frame.width(), frame.height(), [&] {
                std::memcpy(upright_shown, upright, frame_size);
            });
            orientation_shown = orientation;
            AHUD_EVENT(std::string("refresh ") +
                             (plan.kind == hud::Refresh::Full ? "full" : "partial") +
                             (plan.grey ? " grey " : " ") +
                             std::to_string((esp_timer_get_time() - refresh_start) / 1000) + " ms (" +
                             cause + ")");
        } else {
            ESP_LOGE(kTag, "refresh failed: %s", esp_err_to_name(result));
            app::debug_problem("panel refresh", result);
        }
#if AHUD_MEASURE
        t_refreshed = esp_timer_get_time();
        mode = sticky_display_last_refresh_mode();
#endif
        optional("Display standby", sticky_display_standby());
#if AHUD_MEASURE
        t_standby = esp_timer_get_time();
#endif
    }
#if AHUD_MEASURE
    // Times in microseconds: waiting for the model's lock, holding it (render), turning,
    // the panel refresh and its standby.
    ESP_LOGW("measure", "cause=%s wait=%lld hold=%lld render=%lld rotate=%lld refresh=%lld(%s) standby=%lld",
             cause, t_locked - t_start, t_unlocked - t_locked, t_rendered - t_locked,
             t_rotated - t_unlocked, t_refreshed - t_rotated, mode,
             t_standby - t_refreshed);
#else
    (void)cause;
#endif
    full = false;
    draw = false;
    drawn = xTaskGetTickCount();
    if (const auto utc = device.clock.utc(app::now_ms())) minute_shown = *utc / 60;
    if (answer_show != 0) {
        const hud::Page page = nav.page();
        app::usb_link_send(hud::make_frame(hud::shown_record(
            answer_show, page,
            nav.own_view().value_or(device.prefs.view(page, hud::stand_of(orientation))), orientation,
            !held.has_value())));
        answer_show = 0;
    }
}

void DisplayLoop::sleep_or_off()
{
    if (device.off) {
        // OFF SINCE is on the panel: the board lets its power go (HUD-049).
        keep_page(true);
        app::debug_milestone("off: by hand");
        const esp_err_t off = app::power_off();
        app::debug_problem("power off", off);
        device.off = false;
        draw = true;
        cause = "awake";
    }
    if (station_sleep && !device.asleep) {
        // The weather station on Weather (HUD-089): WEATHER HH:MM stays on the panel; a timer wakes
        // it for the next forecast, as do a button and the cable.
        const int64_t sleep_ms = *station_sleep;
        station_sleep.reset();
        keep_page(true);
        app::power_log_add(meter.take(app::now_ms(), power_reading(), true));
        app::debug_milestone(sleep_ms > 0 ? "sleep: weather station, " + std::to_string(sleep_ms / 60'000) + " min"
                                          : std::string("sleep: weather station, no forecast to fetch"));
        keep_forecast();
        const esp_err_t slept = app::deep_sleep_start(hud::encode_resume({nav.page(), weather_poll.failures()}),
                                                      sleep_ms > 0 ? std::optional<int64_t>(sleep_ms) : std::nullopt);
        // Here only when it could not: stay awake, try again after a quiet minute.
        app::debug_problem("deep sleep", slept);
        last_input_ms = app::now_ms();
        hold_draw = false;
        draw = true;
        cause = "awake";
    }
    if (device.asleep) {
        // SLEEPING SINCE is on the panel: sleep until a button or the cable, which restarts.
        keep_page(true);
        app::power_log_add(meter.take(app::now_ms(), power_reading(), true));
        app::debug_milestone(std::string("sleep: ") + sleep_why);
#if AHUD_RTC_PATTERN
        app::debug_rtc_pattern();
#endif
        const esp_err_t slept = app::deep_sleep_start(hud::encode_resume({nav.page()}));
        // Here only when it could not: stay awake, try again after the quiet minutes.
        app::debug_problem("deep sleep", slept);
        device.asleep = false;
        sleep_rule.input(app::now_ms());
        draw = true;
        cause = "awake";
    }
}

void DisplayLoop::take_cue()
{
    if (app::model_take_cue()) {
        // A new wait: the screen shows it until a button is pressed, with one beep unless the
        // sound is off.
        draw = true;
        cause = "wait";
        if (nav.on_new_wait(device.prefs)) beep(hud::wait_tone(device.prefs.sound));
    }
}

TickType_t DisplayLoop::power_and_pace()
{
    power.update();

    // With the accelerometer, its latest reading is looked at as often as Seeed's task takes
    // one, between events.
    // Every page shows the time in the status bar (HUD-015): wake up for the next minute at
    // the latest.
    // The accelerometer every 100 ms on the cable or while a turn settles, else once a second
    // so the CPU can sleep (HUD-043).
    bool on_cable = true;
    sticky_charger_read(on_cable);
    // 40 MHz only while the device lies still on battery (HUD-043).
    app::pace_fast(!pace.slow(on_cable, app::now_ms()));
    // Active or still, into the debug log (HUD-059).
    const std::string pace_change = pace.take_change(on_cable, app::now_ms());
    if (!pace_change.empty()) AHUD_EVENT(pace_change);
#if AHUD_POWER_PROBE
    {
        // The probe build turns through its variants on battery, 4 minutes each; the touch
        // panel sleeps in its period only while the device lies still (HUD-043 steps 8, 9).
        const int64_t now = app::now_ms();
        const bool active = !pace.slow(on_cable, now);
        if (!pace_change.empty()) app::debug_problem(pace_change);
        const hud::ProbeVariant variant =
            probe.update(now, on_cable, app::battery_current_ma(), app::touch_interrupts(), active);
        const bool sleep_touch = variant == hud::ProbeVariant::TouchOff && !active;
        if (sleep_touch != touch_asleep) {
            optional("Probe touch", app::touch_sleep(sleep_touch));
            touch_asleep = sleep_touch;
        }
        if (variant != applied) {
            optional("Probe SD", gpio_set_level(static_cast<gpio_num_t>(PIN_SD_EN),
                                                variant == hud::ProbeVariant::SdOn ? 1 : 0));
            if (imu) optional("Probe IMU", sticky_imu_set_high_rate(variant == hud::ProbeVariant::Imu104));
            applied = variant;
        }
        device.debug.probe = probe.line();
        // Each finished period into the problem log, for screenshots of its screens.
        if (const std::string cycle = probe.take_cycle(); !cycle.empty()) app::debug_problem(cycle);
    }
#endif
    // The power log: this wake, whether the device lies still until the next, and the row
    // when its period is over (HUD-059).
    app::debug_clock(device.clock.utc(app::now_ms()));
    meter.pass(app::now_ms(), pace.slow(on_cable, app::now_ms()));
    if (meter.due(app::now_ms())) app::power_log_add(meter.take(app::now_ms(), power_reading()));
    const int turn_poll = hud::turn_poll_ms(on_cable, settler.pending(), pace.slow(on_cable, app::now_ms()));
    if (imu) sticky_imu_set_interval_ms(static_cast<uint32_t>(turn_poll));
    return pdMS_TO_TICKS(
        hud::loop_wait_ms(imu, turn_poll, device.clock.utc(app::now_ms()),
                          AHUD_SWITCH(minute) && hud::minute_redraw(device.station, nav.page())));
}

void DisplayLoop::on_event(AppEvent event)
{
    draw = true;
    cause = event_name(event);
    if (event != AppEvent::DataChanged) AHUD_EVENT(std::string("event: ") + cause);
    if (event == AppEvent::DataChanged) {
        app_event_drop_data_changes();
        sync_clock(device);
        learn_agents(device, nav);
    }
    // What a press or a stroke asks besides redrawing; `selected` is the Settings item.
    hud::Action action = hud::Action::None;
    hud::View after;  // the view the press or stroke left, for the action's details
    if (button_of(event) || event == AppEvent::Touched) {
        pace.input(app::now_ms());
        sleep_rule.input(app::now_ms());
        hud::station_input(weather_poll, device.station, app::now_ms() - last_input_ms, app::now_ms());
        last_input_ms = app::now_ms();
        hold_draw = false;  // someone is at it: show what it has
    }
    nav.tick(app::now_ms());  // a first press on SLEEP or POWER OFF is timed (HUD-049)
    if (const auto button = button_of(event)) {
        click(hud::click_for(device.prefs, *button));
        app::model_read([&](const hud::HudState &state, hud::Transport) {
            action = nav.press(*button, state, setting_items);
            after = nav.view(state);
        });
    }
    app::Stroke stroke;
    while (event == AppEvent::Touched && action == hud::Action::None &&
           app::touch_take(stroke)) {
        // What the stroke means on the page as it stands now.
        const hud::Gesture gesture =
            stroke.hold ? hud::Gesture{hud::GestureKind::Hold, {}}
                        : hud::classify(hud::upright_point(stroke.from, orientation),
                                        hud::upright_point(stroke.to, orientation));
        const hud::Rect page{0, 0, hud::frame_width(orientation),
                             hud::frame_height(orientation)};
        click(hud::click_for(device.prefs, gesture.kind));
        app::model_read([&](const hud::HudState &state, hud::Transport) {
            switch (gesture.kind) {
            case hud::GestureKind::Tap:
                action = nav.tap(hud::tap_target(nav.view(state), page, gesture.at.x, gesture.at.y),
                                 state, setting_items);
                break;
            case hud::GestureKind::Home: nav.go_home(state); break;
            case hud::GestureKind::Hold:
                action = nav.press(hud::Button::LongOk, state, setting_items);
                break;
            case hud::GestureKind::Refresh: action = nav.refresh(state); break;
            case hud::GestureKind::Next:
                action = nav.press(hud::Button::Down, state, setting_items);
                break;
            case hud::GestureKind::Previous:
                action = nav.press(hud::Button::Up, state, setting_items);
                break;
            case hud::GestureKind::None: break;
            }
            after = nav.view(state);
        });
    }
    // The AGENTS screen (HUD-080): a switch changed and kept, or a third refused with a warning
    // that the next press or tap takes away.
    if (button_of(event) || event == AppEvent::Touched) device.agents_refused = false;
    if (action == hud::Action::ChangeAgent) {
        const hud::Toggle toggle = hud::toggle_agent(device.agents, after.agent_item);
        device.agents_refused = toggle == hud::Toggle::TooMany;
        if (toggle == hud::Toggle::Changed) optional("Saving the agents", app::agents_save(device.agents));
    }
    if (action == hud::Action::ChangeSetting) {
        device.prefs = hud::change_setting(device.prefs, after.setting);
        beep(hud::setting_tone(device.prefs, after.setting));  // the choice, heard (HUD-047)
        optional("Saving the settings", app::prefs_save(device.prefs));
    }
    // SLEEP or POWER OFF confirmed on Settings: the status bar says so, then it acts (HUD-049).
    if (action == hud::Action::Sleep) {
        device.asleep = true;
        sleep_why = "by hand";
        cause = "sleep";
    }
    if (action == hud::Action::PowerOff) {
        device.off = true;
        cause = "off";
    }
    if (action == hud::Action::ChangeView) {
        // The page's other view, drawn with a full refresh, which also clears any trace of
        // earlier partial ones; the choice is the page's default from now on.
        device.prefs = hud::change_view(device.prefs, nav.page(), hud::stand_of(orientation));
        optional("Saving the view", app::prefs_save(device.prefs));
        full = true;
    }
    apply_city_action(action, after, device, weather_poll);
#if AHUD_SWITCHES
    // The DEBUG screen (HUD-065): a switch changed, into the debug log, and applied.
    if (action == hud::Action::ChangeSwitch) {
        device.switches = hud::change_switch(device.switches, after.switch_item);
        const auto lines = hud::switch_lines(device.switches, -1);
        if (after.switch_item >= 0 && after.switch_item < static_cast<int>(lines.size()))
            AHUD_EVENT("switch: " + lines[static_cast<size_t>(after.switch_item)].substr(2));
        app::wifi_link_switches(device.switches.polls, device.switches.wifi, device.switches.save);
        if (imu_found && device.switches.imu != imu) {
            optional("IMU switch", device.switches.imu ? sticky_imu_start_monitoring()
                                                       : sticky_imu_stop_monitoring());
            imu = device.switches.imu;
        }
    }
#endif
    // A swipe down (HUD-056): aHerald is polled and the forecast asked for now.
    if (action == hud::Action::Refresh) {
        app::wifi_link_refresh();
        weather_poll.on_refresh(app::now_ms());
    }
    // The Wi-Fi screen (HUD-035): a radio that cannot start answers at once.
    if (action == hud::Action::ScanWifi && !app::wifi_link_scan()) nav.on_wifi_scan({});
    if (action == hud::Action::JoinWifi &&
        !app::wifi_link_join(after.wifi_ssid, after.with_password
                                                  ? std::optional<std::string>(after.keyboard.typed)
                                                  : std::nullopt)) {
        nav.on_wifi_join(false);
    }
    app::WifiReply wifi;
    if (event == AppEvent::WifiReady && app::wifi_link_take(wifi)) {
        if (wifi.scan) {
            nav.on_wifi_scan(hud::wifi_list(app::networks_copy(), wifi.heard));
        } else {
            nav.on_wifi_join(wifi.joined);
            device.provisioned = !app::networks_copy().list.empty();
            hud::station_joined(weather_poll, wifi.joined, device.station, app::now_ms());
        }
    }
    if (event == AppEvent::Diag) answer_diag();
    hud::ShowRequest show;
    if (event == AppEvent::Show && app::usb_link_take_show(show)) {
        if (show.page) nav.show(*show.page);
        // In memory only: the buttons' choice stays the one kept in NVS.
        held = hud::held_after(held, show.layout);
        orientation = hud::shown_orientation(held, sensed);
        // In the orientation the page is shown in (HUD-024).
        // About's views are its debug screens, held by Nav (HUD-051).
        if (show.view && !nav.show_view(*show.view))
            device.prefs = hud::with_view(device.prefs, nav.page(), *show.view, hud::stand_of(orientation));
        // A full refresh, as for OK's view change, so the screenshot after it is clean.
        full = true;
        answer_show = show.id;
    }
    bool forecast_ok = false;
    if (event == AppEvent::WeatherReady && take_weather(device, nav, weather_poll, forecast_json, forecast_ok)) {
        forecast_asked = false;
        // The new forecast is drawn; a failed one leaves the picture the panel kept (HUD-089).
        if (forecast_ok) hold_draw = false;
    }
}

// The diagnostics over USB (HUD-059): never a secret or snapshot content.
void DisplayLoop::answer_diag()
{
    if (const uint32_t id = app::usb_link_take_diag()) {
        // The diagnostics over USB (HUD-059): never a secret or snapshot content.
        hud::DiagInput input;
        input.id = id;
        input.fw = AHUD_FIRMWARE_VERSION;
        input.reset = reset_code(esp_reset_reason());
        input.local_ms = app::now_ms();
        const auto now_utc = device.clock.utc(input.local_ms);
        const std::string run = hud::battery_run_line(
            battery_run, now_utc.value_or(battery_run ? battery_run->start_utc : 0),
            battery_run && !battery_run->end_utc ? app::battery_remaining_mah() : std::nullopt);
        fill_debug(input.info, cause, power_shown, run);
        input.info.full_refreshes = full_refreshes;
        input.info.partial_refreshes = partial_refreshes;
        app::model_read([&](const hud::HudState &, hud::Transport transport) {
            input.link = transport == hud::Transport::Usb    ? "usb"
                         : transport == hud::Transport::WiFi ? "wifi"
                                                             : "none";
        });
        input.token = device.token_set;
        app::debug_problems_sent(input.problems, input.problems_total);
        input.rows = app::power_log_rows();
        for (const std::string &record : hud::diag_records(input))
            app::usb_link_send(hud::make_frame(record));
    }
}

void DisplayLoop::after_event()
{
    hud::RedrawInput redraw;
    StickyImuState reading;
    if (imu && sticky_imu_get_state(reading) == ESP_OK && reading.valid) {
        const hud::Reading g{reading.acceleration_x_g, reading.acceleration_y_g, reading.acceleration_z_g};
        // Every sample since the last pass, which the turn detection smooths (HUD-060).
        StickyImuSample samples[64];
        const size_t taken = sticky_imu_take_samples(samples, 64);
        for (size_t i = 0; i < taken; ++i) {
            sensed = settler.feed(hud::Reading{samples[i].x_g, samples[i].y_g, samples[i].z_g}, samples[i].ms);
        }
        pace.feed(g, app::now_ms());
        const hud::Orientation turned = hud::shown_orientation(held, sensed);
        if (turned != orientation) {
            orientation = turned;
            // A partial refresh: about 1 s instead of 2 s, and no ghost of the old layout was
            // seen on the Sticky (AH-338). Every 20th is full anyway, and OK forces one.
            redraw.turned = true;
        }
    }
    weather_station();
    station_sleep_check();
    // The forecast when due, once Wi-Fi is up; the worker takes one request at a time.
    if (!forecast_asked && AHUD_SWITCH(weather) && device.provisioned &&
        app::wifi_link_connected() && weather_poll.due(device.weather.city.has_value(), app::now_ms()) && device.weather.city &&
        app::weather_link_forecast(*device.weather.city)) {
        // Not again until the reply tells WeatherPoll when.
        forecast_asked = true;
    }
    if (app::now_ms() - room_read_ms >= hud::room_every_ms(device.station)) {
        room_read_ms = app::now_ms();
        Sht40Reading room;
        if (sticky_sht40_read(room) == ESP_OK) {
            const hud::Indoor now{room.temperature_c, room.humidity_percent};
            redraw.room_changed =
                nav.page() == hud::Page::Weather && hud::indoor_changed(device.weather.indoor, now);
            device.weather.indoor = now;
        }
    }
    redraw.utc = device.clock.utc(app::now_ms());
    redraw.minute_on = AHUD_SWITCH(minute) && hud::minute_redraw(device.station, nav.page());
    redraw.minute_shown = minute_shown;
    redraw.since_drawn_ms = static_cast<int64_t>(pdTICKS_TO_MS(xTaskGetTickCount() - drawn));
    track_battery_run();
    // The bolt follows the cable at once; the charge itself changes slowly and waits for the next minute's redraw.
    bool external = power_shown.external;
    redraw.cable_changed = sticky_charger_read(external) == ESP_OK && external != power_shown.external;
    // No cable, no USB link: its icon goes now, not when its data stops being fresh (HUD-069). The
    // Wi-Fi task still polls when the USB window would have ended.
    if (redraw.cable_changed && !external) app::model_cable_out();
    // SLEEP and POWER OFF are off on the cable; a first press runs out after 5 s (HUD-049).
    nav.on_power(external);
    redraw.disarmed = nav.tick(app::now_ms());
    // On battery with no network in reach and nobody at it: say so on the panel, then sleep.
    bool sleep_due = false;
    app::model_read([&](const hud::HudState &state, hud::Transport) {
        sleep_due = sleep_rule.due(app::now_ms(), external, app::wifi_link_out_of_reach(), nav.view(state),
                                   device.station);
    });
    if (sleep_due && !device.asleep) {
        device.asleep = true;
        sleep_why = "out of reach";
        redraw.falls_asleep = true;
    }
    keep_page(false);
    if (const auto why = hud::redraw_cause(redraw)) {
        draw = true;
        cause = *why;
    }
}

// The weather station mode (HUD-087): on battery with the mode chosen the pages wait for aHerald,
// which is not asked, and the radio runs only for a forecast or the Wi-Fi screen.
void DisplayLoop::weather_station()
{
    const int64_t now = app::now_ms();
    bool external = true;
    sticky_charger_read(external);
    const bool station = hud::station_active(device.prefs, external);
    if (station != device.station) {
        device.station = station;
        // The last snapshot goes: Sessions, Agent, Quota and the Dashboard wait for aHerald.
        app::model_station(station);
        if (!station) hold_draw = false;  // the cable came during a timer wake (HUD-089)
        AHUD_EVENT(std::string("weather station: ") + (station ? "on" : "off"));
        draw = true;
        cause = "station";
    }
    bool radio = true;
    if (station) {
        // The Wi-Fi screen and the city picker need the radio while they are open.
        bool wifi_screen = false;
        app::model_read([&](const hud::HudState &state, hud::Transport) {
            const hud::View view = nav.view(state);
            wifi_screen = view.wifi != hud::WifiStep::Off || view.city;
        });
        const bool wanted = AHUD_SWITCH(weather) && device.provisioned && device.weather.city.has_value() &&
                            (forecast_asked || weather_poll.due(true, now));
        switch (station_radio.step(now, wanted, app::wifi_link_connected())) {
        case hud::RadioCall::On: break;
        case hud::RadioCall::Off: radio = false; break;
        case hud::RadioCall::GiveUp:
            // No network joined in time: the forecast counts as failed and the radio rests.
            hud::on_forecast(device.weather, false, std::nullopt, "NO WI-FI CONNECTION", now);
            weather_poll.on_failure(now, true);
            app::debug_problem("weather station: no join in 90 s");
            radio = false;
            draw = true;
            cause = "station";
            break;
        }
        radio = radio || wifi_screen;
    }
    app::wifi_link_station(station, radio);
}

// The weather station sleeps deeply on Weather between forecasts (HUD-089); the rule is
// hud::station_sleep_due.
void DisplayLoop::station_sleep_check()
{
    const int64_t now = app::now_ms();
    hud::StationSleepInput input;
    input.station = device.station;
    input.page = nav.page();
    app::model_read([&](const hud::HudState &state, hud::Transport) {
        const hud::View view = nav.view(state);
        input.covered = view.takeover || view.wifi != hud::WifiStep::Off || view.city;
    });
    input.forecast_wanted = AHUD_SWITCH(weather) && device.provisioned && device.weather.city.has_value() &&
                            (forecast_asked || weather_poll.due(true, now));
    input.quiet_ms = now - last_input_ms;
    // With nothing to fetch (no city, no network saved) no timer: only a button or the cable wake it.
    const bool fetches = AHUD_SWITCH(weather) && device.provisioned && device.weather.city.has_value();
    if (!device.asleep && hud::station_sleep_due(input))
        station_sleep = fetches ? hud::station_sleep_ms(weather_poll.due_in(now)) : 0;
    else
        station_sleep.reset();
}

// The forecast shown, into RTC memory for the wake (HUD-089); nothing when there is none.
void DisplayLoop::keep_forecast()
{
    std::vector<uint8_t> bytes;
    const auto fetched = device.clock.utc(device.weather.fetched_ms);
    if (device.weather.weather && fetched && !forecast_json.empty())
        bytes = hud::encode_kept_forecast({*fetched, device.weather.weather->air, forecast_json});
    app::deep_sleep_keep(bytes);
}

// After a wake from deep sleep, the forecast kept before it (HUD-089): shown at once, and asked for
// again when the next one is due.
void DisplayLoop::restore_forecast()
{
    size_t size = 0;
    const uint8_t *data = app::deep_sleep_kept(size);
    const auto kept = hud::decode_kept_forecast(data, size);
    const int64_t now = app::now_ms();
    const auto utc = device.clock.utc(now);
    if (!kept || !device.weather.city || !utc) return;
    auto weather = hud::parse_weather(kept->json);
    if (!weather) return;
    weather->air = kept->air;
    device.weather.weather = std::move(weather);
    device.weather.fetched_ms = now - (*utc - kept->fetched_utc) * 1000;
    forecast_json = kept->json;
    bool external = true;
    sticky_charger_read(external);
    weather_poll.on_success(device.weather.fetched_ms, hud::station_active(device.prefs, external));
}

// A restart on 2026-12-13 left the sensor bus without the gauge and the RTC for hours (HUD-083):
// each draw, at least once a minute, may look for them again; never a wake of its own.
void DisplayLoop::look_for_sensors()
{
    const int64_t now = app::now_ms();
    if (gauge_retry.due(!app::battery_found(), now) &&
        app::battery_init(board_sensor_i2c_bus()) == ESP_OK) {
        app::debug_problem("Fuel gauge: found after " + std::to_string(now / 1000) + " s");
    }
    if (rtc_retry.due(!app::rtc_found(), now) && app::rtc_init(board_sensor_i2c_bus()) == ESP_OK) {
        app::debug_problem("RTC: found after " + std::to_string(now / 1000) + " s");
        // The RTC's time only when the device has none yet; aHerald's, if it came, is newer.
        int64_t utc = 0;
        if (!device.clock.utc(now) && app::rtc_read(utc) == ESP_OK) device.clock.set(utc, now);
    }
}

void DisplayLoop::track_battery_run()
{
    bool external = false;
    if (sticky_charger_read(external) != ESP_OK) return;
    if (run_external == external) return;
    run_external = external;
    if (hud::battery_run_update(battery_run, external, device.clock.utc(app::now_ms()),
                                app::battery_remaining_mah())) {
        optional("Saving the battery run", app::battery_run_save(*battery_run));
    }
}

// The page shown goes to NVS once it stayed (HUD-072), or at once before the device sleeps or
// switches off.
void DisplayLoop::keep_page(bool now)
{
    const hud::Page shown = nav.page();
    std::optional<hud::Page> due = page_keeper.due(shown, app::now_ms());
    if (now && shown != page_keeper.written_page()) due = shown;
    if (!due) return;
    optional("Saving the page", app::page_save(*due));
    page_keeper.written(*due);
}

hud::PowerReading DisplayLoop::power_reading()
{
    hud::PowerReading reading;
    reading.utc = device.clock.utc(app::now_ms());
    reading.ma = app::battery_current_ma();
    reading.mah = app::battery_remaining_mah();
    reading.mv = app::battery_voltage_mv();
    reading.percent = app::battery_percent();
    bool external = power_shown.external;
    sticky_charger_read(external);
    reading.external = external;
    reading.charging = power_shown.charging;
    reading.rssi = app::wifi_link_rssi();
    reading.totals.held_ms = app::awake_held_ms();
    app::power_polls(reading.totals.polls, reading.totals.failed);
    reading.totals.touch = app::touch_interrupts();
    reading.totals.full = static_cast<uint32_t>(full_refreshes);
    reading.totals.partial = static_cast<uint32_t>(partial_refreshes);
    return reading;
}

}  // namespace app
