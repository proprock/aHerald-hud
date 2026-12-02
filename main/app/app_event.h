#pragma once

// The app's event queue. The enumerators the Seeed button code posts keep their names.

#include "esp_err.h"
#include "freertos/FreeRTOS.h"

enum class AppEvent {
    PreviousPage,
    NextPage,
    RefreshPage,
    EnterDeepSleep,
    DataChanged,
    // Posted by Seeed's accelerometer driver when the device stands a new way.
    OrientationChanged,
};

esp_err_t app_event_init();
bool app_event_post(AppEvent event);
bool app_event_wait(AppEvent &event, TickType_t timeout);
