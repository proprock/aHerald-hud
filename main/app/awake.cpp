#include "awake.h"

#include <atomic>

#include "driver/gpio.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "esp_pm.h"
#include "pin_config.h"
#include "sdkconfig.h"

namespace app {

namespace {

#if CONFIG_PM_ENABLE
esp_pm_lock_handle_t s_lock = nullptr;
esp_pm_lock_handle_t s_beep = nullptr;  // FastClock's
esp_pm_lock_handle_t s_pace = nullptr;  // pace_fast()'s
bool s_pace_held = false;
#endif

// How long Awake held the CPU since boot, for the power log (HUD-059): the time from the outer
// hold's start to its end.
portMUX_TYPE s_held_mux = portMUX_INITIALIZER_UNLOCKED;
int s_held_depth = 0;
int64_t s_held_since_us = 0;
int64_t s_held_us = 0;

void held_begin()
{
    const int64_t now = esp_timer_get_time();
    portENTER_CRITICAL(&s_held_mux);
    if (s_held_depth++ == 0) s_held_since_us = now;
    portEXIT_CRITICAL(&s_held_mux);
}

void held_end()
{
    const int64_t now = esp_timer_get_time();
    portENTER_CRITICAL(&s_held_mux);
    if (s_held_depth > 0 && --s_held_depth == 0) s_held_us += now - s_held_since_us;
    portEXIT_CRITICAL(&s_held_mux);
}

}  // namespace

int64_t awake_held_ms()
{
    const int64_t now = esp_timer_get_time();
    portENTER_CRITICAL(&s_held_mux);
    const int64_t held = s_held_us + (s_held_depth > 0 ? now - s_held_since_us : 0);
    portEXIT_CRITICAL(&s_held_mux);
    return held / 1000;
}

esp_err_t awake_init()
{
#if CONFIG_PM_ENABLE
    if (s_lock != nullptr) return ESP_OK;
    esp_err_t result = esp_pm_lock_create(ESP_PM_NO_LIGHT_SLEEP, 0, "awake", &s_lock);
    if (result == ESP_OK) result = esp_pm_lock_create(ESP_PM_APB_FREQ_MAX, 0, "beep", &s_beep);
    if (result == ESP_OK) result = esp_pm_lock_create(ESP_PM_APB_FREQ_MAX, 0, "pace", &s_pace);
    // Fast until hud::Pace says otherwise, as before HUD-043's step 9.
    if (result == ESP_OK) result = esp_pm_lock_acquire(s_pace);
    s_pace_held = result == ESP_OK;
    return result;
#else
    return ESP_OK;
#endif
}

esp_err_t keep_outputs_in_sleep()
{
    constexpr int kOutputs[] = {
        PIN_POWER_HOLD, PIN_POWER_LOCK, PIN_EPD_EN, PIN_EPD_CS, PIN_EPD_DC, PIN_EPD_RST,
        PIN_SD_CS,      PIN_SD_EN,      PIN_TOUCH_EN, PIN_TOUCH_RST, PIN_MIC_EN, PIN_BAT_CHG_EN,
        PIN_BUZZER,
    };
    esp_err_t first = ESP_OK;
    for (int pin : kOutputs) {
        const esp_err_t result = gpio_sleep_sel_dis(static_cast<gpio_num_t>(pin));
        if (first == ESP_OK) first = result;
    }
    return first;
}

Awake::Awake()
{
    held_begin();
#if CONFIG_PM_ENABLE
    if (s_lock != nullptr) esp_pm_lock_acquire(s_lock);
#endif
}

Awake::~Awake()
{
#if CONFIG_PM_ENABLE
    if (s_lock != nullptr) esp_pm_lock_release(s_lock);
#endif
    held_end();
}

FastClock::FastClock()
{
#if CONFIG_PM_ENABLE
    if (s_beep != nullptr) esp_pm_lock_acquire(s_beep);
#endif
}

FastClock::~FastClock()
{
#if CONFIG_PM_ENABLE
    if (s_beep != nullptr) esp_pm_lock_release(s_beep);
#endif
}

void pace_fast(bool fast)
{
#if CONFIG_PM_ENABLE
    if (s_pace == nullptr || fast == s_pace_held) return;
    if ((fast ? esp_pm_lock_acquire(s_pace) : esp_pm_lock_release(s_pace)) == ESP_OK) s_pace_held = fast;
#else
    (void)fast;
#endif
}

}  // namespace app
