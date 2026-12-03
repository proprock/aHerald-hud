#pragma once

#include "esp_err.h"

namespace app {

// With stored settings: joins the network and polls GET <url>/v1/hud?rev=N with the HUD token,
// every 15 s on external power and every 60 s on battery. Paused while USB data is fresh; stopped
// after a current `401` until the device is provisioned again.
// A failure releases what was created and leaves the device on USB; wifi_link_problem() then names
// the stage and the error.
esp_err_t wifi_link_start();
// Why Wi-Fi is off, as "<stage>: <error>"; empty when it started or was never provisioned.
const char *wifi_link_problem();
// Whether the device has joined the network and holds an address.
bool wifi_link_connected();

}  // namespace app
