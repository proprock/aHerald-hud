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
    // A touch stroke finished; app::touch_take() has it.
    Touched,
    // A weather request finished; app::weather_link_take() has it (HUD-014).
    WeatherReady,
    // aHerald asked over USB to show a page; app::usb_link_take_show() has it (HUD-019).
    Show,
    // The Wi-Fi screen's scan or join finished; app::wifi_link_take() has it (HUD-035).
    WifiReady,
    // The cable was plugged in while on battery (HUD-043).
    Cable,
    // aHerald asked over USB for the diagnostics; app::usb_link_take_diag() has it (HUD-059).
    Diag,
};

esp_err_t app_event_init();
bool app_event_post(AppEvent event);
// From an interrupt handler; sets `woken` when a task of a higher priority was woken.
bool app_event_post_from_isr(AppEvent event, BaseType_t *woken);
bool app_event_wait(AppEvent &event, TickType_t timeout);
// Drops the DataChanged events at the head of the queue, up to the first other one: the draw that
// follows reads the newest data anyway. Button presses keep their order.
void app_event_drop_data_changes();
