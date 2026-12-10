#pragma once

// The saved Wi-Fi networks and the HUD token, kept in NVS (namespace "ahud") and written from the
// USB link (HUD-034), and the device's own preferences.

#include <optional>
#include <string>

#include "about.h"
#include "esp_err.h"
#include "message.h"
#include "networks.h"
#include "prefs.h"

namespace app {

// Opens NVS and reads the saved networks; the one network of firmware before HUD-034 becomes the
// first of the list, and its old keys and the Wi-Fi driver's own copy are erased once the list is
// written.
esp_err_t settings_init();

// A copy of the saved networks; safe from any task.
hud::Networks networks_copy();
// The HUD token, empty when none was provisioned.
std::string hud_token();
// Adds the provisioned network with its address, or replaces the one with its SSID, and sets the
// token; written to NVS before it returns.
esp_err_t networks_provision(const hud::Provision &provision);
// Forgets a network; `forgotten` is false when none had that SSID.
esp_err_t networks_forget(const std::string &ssid, bool &forgotten);
// Saves a network joined from the device with the address of the network used last (HUD-035).
esp_err_t networks_save_device(const std::string &ssid, const std::string &psk);
// Marks the network joined as the one used last.
esp_err_t networks_mark_used(const std::string &ssid);

// The device's preferences (namespace "ahud_prefs", apart from the provisioning, so provisioning
// again keeps them); the defaults when none were stored.
hud::Prefs prefs_load();
esp_err_t prefs_save(const hud::Prefs &prefs);

// The host's offset from UTC last received (HUD-013), for the Clock without data.
std::optional<int> utc_offset_load();
esp_err_t utc_offset_save(int minutes);

// The page last shown (HUD-072), by hud::page_code; none when none was kept or its code is unknown.
std::optional<hud::Page> page_load();
esp_err_t page_save(hud::Page page);

// The agents shown (HUD-080); the default when none was kept.
hud::AgentChoice agents_load();
esp_err_t agents_save(const hud::AgentChoice &choice);

// The city chosen for the weather (HUD-014); none when none was chosen or it was cleared.
std::optional<hud::City> city_load();
esp_err_t city_save(const hud::City &city);
esp_err_t city_erase();

// The last run on battery (HUD-043), kept across the restart that opening the USB port causes.
std::optional<hud::BatteryRun> battery_run_load();
esp_err_t battery_run_save(const hud::BatteryRun &run);

}  // namespace app
