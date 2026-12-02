#pragma once

// Wi-Fi provisioning kept in NVS (namespace "ahud"). Written only from the USB link.

#include "esp_err.h"
#include "message.h"

namespace app {

esp_err_t settings_init();
// The stored values; false when the device was never provisioned.
bool settings_load(hud::Provision &provision);
esp_err_t settings_save(const hud::Provision &provision);

}  // namespace app
