#include "awake.h"

#include "driver/gpio.h"
#include "esp_pm.h"
#include "pin_config.h"
#include "sdkconfig.h"

namespace app {

namespace {

#if CONFIG_PM_ENABLE
esp_pm_lock_handle_t s_lock = nullptr;
#endif

}  // namespace

esp_err_t awake_init()
{
#if CONFIG_PM_ENABLE
    if (s_lock != nullptr) return ESP_OK;
    return esp_pm_lock_create(ESP_PM_NO_LIGHT_SLEEP, 0, "awake", &s_lock);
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
#if CONFIG_PM_ENABLE
    if (s_lock != nullptr) esp_pm_lock_acquire(s_lock);
#endif
}

Awake::~Awake()
{
#if CONFIG_PM_ENABLE
    if (s_lock != nullptr) esp_pm_lock_release(s_lock);
#endif
}

}  // namespace app
