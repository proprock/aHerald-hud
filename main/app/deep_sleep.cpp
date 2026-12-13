#include "deep_sleep.h"

#include <cstring>


#include "driver/gpio.h"
#include "driver/rtc_io.h"
#include "esp_attr.h"
#include "esp_rom_sys.h"
#include "esp_sleep.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "pin_config.h"
#include "station.h"

namespace app {

namespace {

constexpr gpio_num_t kButtons[] = {
    static_cast<gpio_num_t>(PIN_BTN_UP),
    static_cast<gpio_num_t>(PIN_BTN_DOWN),
    static_cast<gpio_num_t>(PIN_BTN_OK),
};
constexpr gpio_num_t kCable = static_cast<gpio_num_t>(PIN_EXTERNAL_POWER);

// The outputs held through deep sleep at their levels: the board's power above all (without
// POWER_HOLD on battery the board switches itself off), then the rest so nothing floats. board_init()
// releases them on waking.
constexpr gpio_num_t kHeld[] = {
    static_cast<gpio_num_t>(PIN_POWER_HOLD), static_cast<gpio_num_t>(PIN_POWER_LOCK),
    static_cast<gpio_num_t>(PIN_EPD_EN),     static_cast<gpio_num_t>(PIN_TOUCH_EN),
    static_cast<gpio_num_t>(PIN_TOUCH_RST),  static_cast<gpio_num_t>(PIN_MIC_EN),
    static_cast<gpio_num_t>(PIN_SD_EN),      static_cast<gpio_num_t>(PIN_BUZZER),
};

// What the wake resumes; RTC memory keeps it through deep sleep.
RTC_DATA_ATTR uint32_t s_resume = 0;
// The weather station's forecast (HUD-089), in RTC fast memory: the slow one is nearly full with
// the logs. Powered through deep sleep (IDF keeps it on, it also holds heap) and not reloaded by
// the bootloader on a deep sleep wake; hud::decode_kept_forecast() refuses what a power cycle
// left. Only the main task, on the first core, touches it.
RTC_FAST_ATTR uint8_t s_kept[hud::kKeptForecastBytes];

bool any_button_down()
{
    for (gpio_num_t pin : kButtons) {
        if (gpio_get_level(pin) == 0) return true;
    }
    return false;
}

}  // namespace

esp_err_t deep_sleep_start(uint32_t resume, std::optional<int64_t> timer_ms)
{
    // Either would wake it at once: let the display loop see them instead.
    if (gpio_get_level(kCable) != 0 || any_button_down()) return ESP_ERR_INVALID_STATE;
    uint64_t mask = 0;
    for (gpio_num_t pin : kButtons) mask |= 1ULL << pin;
    esp_err_t result = esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
    // The buttons pull to ground against the RTC pull-ups, kept powered through sleep.
    for (gpio_num_t pin : kButtons) {
        if (result == ESP_OK) result = rtc_gpio_pullup_en(pin);
        if (result == ESP_OK) result = rtc_gpio_pulldown_dis(pin);
    }
    if (result == ESP_OK) result = esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_PERIPH, ESP_PD_OPTION_ON);
    if (result == ESP_OK) result = esp_sleep_enable_ext1_wakeup_io(mask, ESP_EXT1_WAKEUP_ANY_LOW);
    // The cable's detect line goes high when power comes, as it reads awake (no pulls).
    if (result == ESP_OK) result = esp_sleep_enable_ext0_wakeup(kCable, 1);
    if (result == ESP_OK && timer_ms) result = esp_sleep_enable_timer_wakeup(static_cast<uint64_t>(*timer_ms) * 1000);
    if (result != ESP_OK) {
        esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
        return result;
    }
    // The panel's power and the touch panel's off: the picture stays without power, and a touch
    // must not wake it anyway.
    gpio_set_level(static_cast<gpio_num_t>(PIN_EPD_EN), 0);
    gpio_set_level(static_cast<gpio_num_t>(PIN_TOUCH_EN), 0);
    gpio_set_level(static_cast<gpio_num_t>(PIN_BUZZER), 0);
    for (gpio_num_t pin : kHeld) gpio_hold_en(pin);
    gpio_deep_sleep_hold_en();
    s_resume = resume;
    esp_deep_sleep_start();
}

esp_err_t power_off()
{
    const auto hold = static_cast<gpio_num_t>(PIN_POWER_HOLD);
    const auto lock = static_cast<gpio_num_t>(PIN_POWER_LOCK);
    gpio_set_level(static_cast<gpio_num_t>(PIN_BUZZER), 0);
    gpio_hold_dis(hold);
    gpio_hold_dis(lock);
    gpio_set_level(hold, 0);
    gpio_set_level(lock, 0);
    esp_rom_delay_us(10);
    gpio_set_level(lock, 1);
    esp_rom_delay_us(10);
    gpio_set_level(lock, 0);
    vTaskDelay(pdMS_TO_TICKS(2000));
    // Still here: something else powers the board. Hold it again, as board_init() does.
    gpio_set_level(hold, 1);
    gpio_set_level(lock, 1);
    return ESP_ERR_INVALID_STATE;
}

std::optional<uint32_t> deep_sleep_resume()
{
    const esp_sleep_wakeup_cause_t cause = esp_sleep_get_wakeup_cause();
    const uint32_t word = s_resume;
    s_resume = 0;
    if (cause != ESP_SLEEP_WAKEUP_EXT0 && cause != ESP_SLEEP_WAKEUP_EXT1 && cause != ESP_SLEEP_WAKEUP_TIMER)
        return std::nullopt;
    return word;
}

const char *deep_sleep_wake_source()
{
    const esp_sleep_wakeup_cause_t cause = esp_sleep_get_wakeup_cause();
    if (cause == ESP_SLEEP_WAKEUP_EXT0) return "cable";
    if (cause == ESP_SLEEP_WAKEUP_TIMER) return "timer";
    if (cause != ESP_SLEEP_WAKEUP_EXT1) return "none";
    const uint64_t pins = esp_sleep_get_ext1_wakeup_status();
    const char *names[] = {"up", "down", "ok"};
    for (size_t i = 0; i < sizeof kButtons / sizeof kButtons[0]; ++i) {
        if ((pins & (1ULL << kButtons[i])) != 0) return names[i];
    }
    return "button";
}

void deep_sleep_keep(const std::vector<uint8_t> &bytes)
{
    std::memset(s_kept, 0, sizeof s_kept);
    if (bytes.size() <= sizeof s_kept) std::memcpy(s_kept, bytes.data(), bytes.size());
}

const uint8_t *deep_sleep_kept(size_t &size)
{
    const esp_sleep_wakeup_cause_t cause = esp_sleep_get_wakeup_cause();
    size = 0;
    if (cause != ESP_SLEEP_WAKEUP_EXT0 && cause != ESP_SLEEP_WAKEUP_EXT1 && cause != ESP_SLEEP_WAKEUP_TIMER)
        return nullptr;
    size = sizeof s_kept;
    return s_kept;
}

bool deep_sleep_timer_wake() { return esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_TIMER; }

void deep_sleep_wait_released()
{
    if (esp_sleep_get_wakeup_cause() != ESP_SLEEP_WAKEUP_EXT1) return;
    for (gpio_num_t pin : kButtons) {
        gpio_set_direction(pin, GPIO_MODE_INPUT);
        gpio_pullup_en(pin);
    }
    for (int waited = 0; waited < 3000 && any_button_down(); waited += 20) vTaskDelay(pdMS_TO_TICKS(20));
}

}  // namespace app
