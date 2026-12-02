// aHerald HUD firmware for the reTerminal Sticky: shows aHerald's read-only snapshot of agent
// sessions and quota, received over USB or polled over Wi-Fi (aHerald docs/hud-protocol.md).
#include <cstring>

#include "app_event.h"
#include "board.h"
#include "canvas.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_pm.h"
#include "model.h"
#include "render.h"
#include "settings.h"
#include "sticky_buttons.h"
#include "sticky_buzzer.h"
#include "sticky_charger.h"
#include "sticky_display.h"
#include "sticky_sht40.h"
#include "usb_link.h"
#include "wifi_link.h"

namespace {

constexpr char kTag[] = "ahud";
// Durations and countdowns are drawn to the minute; redraw often enough to keep them current.
constexpr TickType_t kRedraw = pdMS_TO_TICKS(30'000);

void optional(const char *name, esp_err_t result)
{
    if (result != ESP_OK) ESP_LOGW(kTag, "%s unavailable: %s", name, esp_err_to_name(result));
}

// Light sleep on battery only: with the cable in, the UART must keep receiving.
class PowerPolicy {
public:
    void init()
    {
#if CONFIG_PM_ENABLE
        esp_pm_config_t config = {};
        config.max_freq_mhz = 160;
        config.min_freq_mhz = 40;
        config.light_sleep_enable = true;
        optional("Power management", esp_pm_configure(&config));
        optional("Power lock", esp_pm_lock_create(ESP_PM_NO_LIGHT_SLEEP, 0, "usb", &lock_));
#endif
    }

    void update()
    {
#if CONFIG_PM_ENABLE
        bool external = true;
        sticky_charger_read(external);
        if (lock_ == nullptr || external == held_) return;
        if (external) esp_pm_lock_acquire(lock_);
        else esp_pm_lock_release(lock_);
        held_ = external;
#endif
    }

private:
#if CONFIG_PM_ENABLE
    esp_pm_lock_handle_t lock_ = nullptr;
    bool held_ = false;
#endif
};

}  // namespace

extern "C" void app_main()
{
    ESP_LOGI(kTag, "aHerald HUD %s", AHUD_FIRMWARE_VERSION);
    ESP_ERROR_CHECK(board_init());
    ESP_ERROR_CHECK(app::settings_init());
    optional("SHT40", sticky_sht40_init(board_sensor_i2c_bus()));
    ESP_ERROR_CHECK(sticky_display_init());
    ESP_ERROR_CHECK(app_event_init());
    app::model_init();
    optional("Buttons", sticky_buttons_init());
    optional("Buzzer", sticky_buzzer_init());
    optional("Power detection", sticky_charger_init());
    PowerPolicy power;
    power.init();
    power.update();

    Canvas *canvas = sticky_display_canvas();
    ESP_ERROR_CHECK(canvas != nullptr ? ESP_OK : ESP_ERR_INVALID_STATE);
    const size_t frame_size = canvas->stride() * canvas->height();
    auto *shown = static_cast<uint8_t *>(heap_caps_calloc(1, frame_size, MALLOC_CAP_SPIRAM));
    ESP_ERROR_CHECK(shown != nullptr ? ESP_OK : ESP_ERR_NO_MEM);

    // The links log little from here on: their lines share the cable with the frames.
    ESP_ERROR_CHECK(app::usb_link_start());
    optional("Wi-Fi", app::wifi_link_start());
    esp_log_level_set("*", ESP_LOG_WARN);

    hud::Page page = hud::Page::Sessions;
    bool full = true;
    while (true) {
        app::model_read([&](const hud::HudState &state, hud::Transport transport) {
            hud::render(*canvas, state, page, transport, app::now_ms());
        });
        if (full || std::memcmp(shown, canvas->data(), frame_size) != 0) {
            const esp_err_t result =
                full ? sticky_display_refresh_monochrome() : sticky_display_refresh_partial();
            if (result == ESP_OK) std::memcpy(shown, canvas->data(), frame_size);
            else ESP_LOGE(kTag, "refresh failed: %s", esp_err_to_name(result));
            optional("Display standby", sticky_display_standby());
        }
        full = false;
        if (app::model_take_cue()) optional("Buzzer", sticky_buzzer_beep());
        power.update();

        AppEvent event;
        if (!app_event_wait(event, kRedraw)) continue;
        switch (event) {
        case AppEvent::PreviousPage:
        case AppEvent::NextPage:
            page = page == hud::Page::Sessions ? hud::Page::Quota : hud::Page::Sessions;
            break;
        case AppEvent::RefreshPage:
            full = true;
            break;
        case AppEvent::EnterDeepSleep:
        case AppEvent::DataChanged:
            break;
        }
    }
}
