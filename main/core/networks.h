#pragma once

// The Wi-Fi networks the device keeps (HUD-034): those provisioned over USB (and, later, joined
// from the device), each with the address aHerald answers on there. Pure: the app layer stores the
// list in NVS and drives the radio.

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace hud {

constexpr size_t kMaxNetworks = 8;

struct Network {
    std::string ssid;
    std::string psk;  // empty for an open network; never logged, rendered or sent back
    std::string url;  // where aHerald answers on this network; empty until provisioned
    uint32_t used = 0;  // when it was last saved or joined, as a count; 0 never
};

// A network a scan heard.
struct Heard {
    std::string ssid;
    int rssi = -127;
    bool open = false;  // it asks for no password
};

// A network on the device's Wi-Fi screen (HUD-035).
struct Listed {
    std::string ssid;
    int rssi = -127;
    bool open = false;
    bool saved = false;
};
constexpr size_t kMaxListed = 6;

struct Networks {
    std::vector<Network> list;  // in the order they were first saved

    // Adds the network, or replaces the one with the same SSID in place; a full list drops the
    // network used longest ago. Without `url` (saved on the device) it keeps the replaced
    // network's address, or takes the one of the network used last.
    void save(const std::string &ssid, const std::string &psk, std::optional<std::string> url);
    // Removes the network; false when none has that SSID.
    bool forget(std::string_view ssid);
    // Marks it as the one used last.
    void mark_used(std::string_view ssid);
    const Network *find(std::string_view ssid) const;
};

// The saved networks the scan heard, strongest first (an SSID heard from several access points
// counts its strongest); a tie goes to the network used last. Unknown networks are left out.
std::vector<Network> choose(const Networks &networks, const std::vector<Heard> &heard);

// What the Wi-Fi screen lists: the networks heard by name (the strongest access point of each),
// strongest first, at most kMaxListed, those without a name left out; each marked saved or open.
std::vector<Listed> wifi_list(const Networks &networks, const std::vector<Heard> &heard);
// Signal bars, 0 to 4, for a strength in dBm.
int signal_bars(int rssi);

// The NVS blob and back; a blob of another version, short or malformed reads as nothing.
std::string encode_networks(const Networks &networks);
std::optional<Networks> decode_networks(std::string_view blob);

// The answers to the cable-only records (aHerald's AH-356): the list without any password, and
// whether a network was forgotten.
std::string networks_record(const Networks &networks);
std::string forgotten_record(bool forgotten);

}  // namespace hud
