#include "app_event.h"

#include "esp_attr.h"
#include "freertos/queue.h"

namespace {

QueueHandle_t s_queue = nullptr;

}  // namespace

esp_err_t app_event_init()
{
    if (s_queue == nullptr) s_queue = xQueueCreate(16, sizeof(AppEvent));
    return s_queue != nullptr ? ESP_OK : ESP_ERR_NO_MEM;
}

bool app_event_post(AppEvent event)
{
    return s_queue != nullptr && xQueueSend(s_queue, &event, 0) == pdTRUE;
}

bool IRAM_ATTR app_event_post_from_isr(AppEvent event, BaseType_t *woken)
{
    return s_queue != nullptr && xQueueSendFromISR(s_queue, &event, woken) == pdTRUE;
}

bool app_event_wait(AppEvent &event, TickType_t timeout)
{
    return s_queue != nullptr && xQueueReceive(s_queue, &event, timeout) == pdTRUE;
}

void app_event_drop_data_changes()
{
    AppEvent next;
    while (s_queue != nullptr && xQueuePeek(s_queue, &next, 0) == pdTRUE &&
           next == AppEvent::DataChanged) {
        xQueueReceive(s_queue, &next, 0);
    }
}
