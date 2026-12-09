#include "cable.h"

#include "app_event.h"
#include "driver/gpio.h"
#include "esp_attr.h"
#include "esp_sleep.h"
#include "pin_config.h"

namespace app {

namespace {

constexpr gpio_num_t kPin = static_cast<gpio_num_t>(PIN_EXTERNAL_POWER);
bool s_started = false;

void IRAM_ATTR on_cable(void *)
{
    BaseType_t woken = pdFALSE;
    gpio_intr_disable(kPin);
    app_event_post_from_isr(AppEvent::Cable, &woken);
    portYIELD_FROM_ISR(woken);
}

}  // namespace

void gpio_interrupts_off()
{
    for (int pin = 0; pin < GPIO_NUM_MAX; ++pin) {
        const auto gpio = static_cast<gpio_num_t>(pin);
        if (!GPIO_IS_VALID_GPIO(gpio)) continue;
        gpio_intr_disable(gpio);
        gpio_wakeup_disable(gpio);
    }
}

esp_err_t cable_watch_start()
{
    esp_err_t result = gpio_install_isr_service(ESP_INTR_FLAG_IRAM);
    if (result == ESP_ERR_INVALID_STATE) result = ESP_OK;  // installed by the buttons
    if (result == ESP_OK) result = gpio_intr_disable(kPin);
    if (result == ESP_OK) result = gpio_isr_handler_add(kPin, on_cable, nullptr);
    if (result == ESP_OK) result = esp_sleep_enable_gpio_wakeup();
    s_started = result == ESP_OK;
    return result;
}

void cable_watch_arm(bool external)
{
    if (!s_started) return;
    if (external) {
        gpio_intr_disable(kPin);
        gpio_wakeup_disable(kPin);
    } else {
        gpio_wakeup_enable(kPin, GPIO_INTR_HIGH_LEVEL);
        gpio_intr_enable(kPin);
    }
}

}  // namespace app
