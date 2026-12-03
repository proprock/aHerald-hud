#include "screen.h"

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

namespace app {

namespace {

SemaphoreHandle_t s_lock = nullptr;
const uint8_t *s_frame = nullptr;
size_t s_size = 0;
int s_width = 0;
int s_height = 0;

}  // namespace

esp_err_t screen_init(const uint8_t *frame, size_t size)
{
    if (s_lock == nullptr) s_lock = xSemaphoreCreateMutex();
    if (s_lock == nullptr) return ESP_ERR_NO_MEM;
    s_frame = frame;
    s_size = size;
    return ESP_OK;
}

void screen_update(int width, int height, const std::function<void()> &update)
{
    if (s_lock == nullptr) {
        update();
        return;
    }
    xSemaphoreTake(s_lock, portMAX_DELAY);
    update();
    const size_t needed = static_cast<size_t>((width + 3) / 4) * static_cast<size_t>(height);
    const bool fits = width > 0 && height > 0 && needed <= s_size;
    s_width = fits ? width : 0;
    s_height = fits ? height : 0;
    xSemaphoreGive(s_lock);
}

bool screen_read(const std::function<void(const uint8_t *data, int width, int height)> &read)
{
    if (s_lock == nullptr || s_frame == nullptr) return false;
    xSemaphoreTake(s_lock, portMAX_DELAY);
    const bool shown = s_width > 0;
    if (shown) read(s_frame, s_width, s_height);
    xSemaphoreGive(s_lock);
    return shown;
}

}  // namespace app
