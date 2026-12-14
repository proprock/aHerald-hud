#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "esp_err.h"
#include "networks.h"
#include "prefs.h"

namespace app {

// With a network saved (HUD-034): scans, joins the strongest saved network heard (the next one when
// it fails, then again after a growing pause), and polls GET <url>/v1/hud?rev=N with the HUD token,
// every 15 s on external power and every 60 s on battery. Paused while USB data is fresh; stopped
// after a current `401` until the device is provisioned again.
// A failure releases what was created and leaves the device on USB; wifi_link_problem() then names
// the stage and the error.
esp_err_t wifi_link_start();
// Why Wi-Fi is off, as "<stage>: <error>"; empty when it started or was never provisioned.
const char *wifi_link_problem();
// A network was forgotten over USB: leaves it when it is the one joined.
void wifi_link_forgotten(const std::string &ssid);
// The Wi-Fi screen's requests (HUD-035), served by the Wi-Fi task, which starts first when it is
// off; false when it could not start. The answer comes as AppEvent::WifiReady.
// A scan of the networks around.
bool wifi_link_scan();
// Joins `ssid` with the password typed, or without `psk` with the saved one or none. A network
// joined with a password typed, or an open one not saved, is saved once it joins.
bool wifi_link_join(const std::string &ssid, std::optional<std::string> psk);
struct WifiReply {
    bool scan = false;              // a scan's answer, or else a join's
    std::vector<hud::Heard> heard;  // what the scan heard
    bool joined = false;            // whether the join took
};
// A swipe down (HUD-056): joins or polls now, and polls as if none had failed; nothing while the
// radio is off.
void wifi_link_refresh();
#if AHUD_SWITCHES
// The DEBUG screen's switches (HUD-065): whether to poll aHerald, whether the radio runs (stopped
// and started again by the task), and its power save. All on at a start; debug builds only.
void wifi_link_switches(bool polls, bool radio, hud::WifiSave save);
#endif
// The weather station mode (HUD-087): while `station`, aHerald is not polled and the radio runs
// only while `radio` (a forecast due, or the Wi-Fi screen open). May be called before the start.
void wifi_link_station(bool station, bool radio);
// The latest answer, once; false when none waits.
bool wifi_link_take(WifiReply &reply);
// The network joined; empty when none.
std::string wifi_link_joined();
// Whether the device has joined the network and holds an address.
bool wifi_link_connected();
// Whether no saved network is in reach: not joined, and the rounds of joining failed past the
// longest wait (hud::out_of_reach, HUD-044); false while Wi-Fi is off.
bool wifi_link_out_of_reach();
// The signal of the network joined, dBm; none while not joined (HUD-046).
std::optional<int> wifi_link_rssi();
// The local time of the last poll aHerald answered; none before one (HUD-046).
std::optional<int64_t> wifi_link_last_poll_ms();

}  // namespace app
