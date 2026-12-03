#pragma once

#include "esp_err.h"

namespace app {

// With stored settings: joins the network and polls GET <url>/v1/hud?rev=N with the HUD token,
// every 15 s on external power and every 60 s on battery. Paused while USB data is fresh; stopped
// after a current `401` until the device is provisioned again.
esp_err_t wifi_link_start();

}  // namespace app
