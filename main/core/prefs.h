#pragma once

// The device's own preferences, changed on the Settings page and kept in NVS apart from the Wi-Fi
// provisioning (HUD-006), and what Settings tells about the links. Pure.

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "hud_state.h"

namespace hud {

enum class Transport { None, Usb, WiFi };

struct Prefs {
    bool sound = true;    // beep when a new wait starts
    bool mascots = true;  // draw the harness mascot on Agent
};

// Items on Settings, in order: the wait sound, the mascots.
constexpr int kSettingItems = 2;

// `prefs` with item `item` switched; any other item leaves them as they are.
Prefs change_setting(Prefs prefs, int item);

// One byte for NVS; nothing stored (a device from before HUD-006) reads as the defaults.
uint8_t encode_prefs(const Prefs &prefs);
Prefs decode_prefs(std::optional<uint8_t> stored);

// What the device knows about itself for Settings. It holds no credentials: the Wi-Fi password and
// the HUD token never reach a page.
struct Device {
    Prefs prefs;
    bool provisioned = false;
    std::string wifi_problem;  // why Wi-Fi is off, "<stage>: <error>"; empty when it is not
};

// The lines of Settings below its title and any problem: the items, the one selected marked with
// '>', then the link, the age of the data and the Wi-Fi provisioning.
std::vector<std::string> settings_lines(const HudState &state, Transport transport,
                                        int64_t local_ms, const Device &device, int selected);

}  // namespace hud
