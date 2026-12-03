#pragma once

// Wi-Fi provisioning kept in NVS (namespace "ahud"), written only from the USB link, and the
// device's own preferences.

#include "esp_err.h"
#include "message.h"
#include "prefs.h"

namespace app {

esp_err_t settings_init();
// The stored values; false when the device was never provisioned.
bool settings_load(hud::Provision &provision);
esp_err_t settings_save(const hud::Provision &provision);

// The device's preferences (namespace "ahud_prefs", apart from the provisioning, so provisioning
// again keeps them); the defaults when none were stored.
hud::Prefs prefs_load();
esp_err_t prefs_save(const hud::Prefs &prefs);

}  // namespace app
