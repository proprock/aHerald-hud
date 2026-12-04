#pragma once

// What the About page tells about the running firmware (HUD-023), read on the device.

#include "about.h"

namespace app {

// The version, the commit's date, the running app partition's size and its image's length, and
// NVS's use; what cannot be read stays empty or 0, which the page writes as unknown.
hud::FirmwareInfo firmware_info();

// Reads NVS's entries in use again (they change as settings are saved); leaves them on failure.
void firmware_nvs(hud::FirmwareInfo &info);

}  // namespace app
