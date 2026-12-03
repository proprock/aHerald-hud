#pragma once

// Wi-Fi provisioning kept in NVS (namespace "ahud"), written only from the USB link, and the
// device's own preferences.

#include <optional>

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

// The host's offset from UTC last received (HUD-013), for the Clock without data.
std::optional<int> utc_offset_load();
esp_err_t utc_offset_save(int minutes);

// The city chosen for the weather (HUD-014); none when none was chosen or it was cleared.
std::optional<hud::City> city_load();
esp_err_t city_save(const hud::City &city);
esp_err_t city_erase();

}  // namespace app
