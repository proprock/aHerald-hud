#pragma once

// The device's own preferences, changed on the Settings page and kept in NVS apart from the Wi-Fi
// provisioning (HUD-006), and what About tells about the links. Pure.

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "about.h"
#include "agents.h"
#include "debug.h"
#include "hud_state.h"
#include "clock.h"
#include "pages.h"
#include "weather.h"

namespace hud {

enum class Transport { None, Usb, WiFi };

// The wait sound: off or the beep's volume (HUD-047); OK on its item steps OFF, LOW, MID, HIGH and
// round again.
enum class Volume { Off, Low, Mid, High };

struct Prefs {
    Volume sound = Volume::High;  // the beep when a new wait starts (HUD-047)
    bool mascots = true;          // draw the harness mascot on Agent
    bool click = false;           // click on each press and gesture (HUD-042)
    bool eco = true;              // charge between 60 and 80 % on the cable (HUD-045)
    bool station = false;         // the weather station mode on battery (HUD-087)
    // The view OK last chose on each page, by stand (landscape, portrait) and Page; 0 is the first
    // (HUD-024).
    std::array<std::array<uint8_t, 9>, 2> views{};

    int view(Page page, Stand stand) const
    {
        return views[static_cast<size_t>(stand)][static_cast<size_t>(page)];
    }
};

// How many views `page` has.
int view_count(Page page);
// `prefs` with `page` switched to its next view in `stand`, wrapping.
Prefs change_view(Prefs prefs, Page page, Stand stand);
// One stand's views as a word for NVS, four bits a page; nothing stored, or a view a page no longer
// has, reads as the first. Without a portrait word (a device from before HUD-024) portrait takes
// the landscape views.
uint32_t encode_views(const Prefs &prefs, Stand stand);
void decode_views(Prefs &prefs, std::optional<uint32_t> landscape, std::optional<uint32_t> portrait);

// Items on Settings, in the owner's order (2026-12-04, HUD-042; AGENTS first, 2026-12-10, HUD-080):
// the agents shown, the mascots, the wait sound with its volume (HUD-047), the click sound, eco
// charge (HUD-045), the weather station (HUD-087), the city, Wi-Fi.
// The items UP and DOWN step through: the rows, then the SLEEP and POWER OFF buttons (HUD-049).
constexpr int kSettingItems = 10;
constexpr int kSettingRows = 8;
constexpr int kSleepItem = 8;     // deep sleep until a button or the cable, on a second press
constexpr int kPowerOffItem = 9;  // the board switches its power off, on a second press
constexpr int kAgentsItem = 0;    // opens the AGENTS screen (HUD-080)
constexpr int kMascotsItem = 1;
constexpr int kSoundItem = 2;  // steps the wait sound OFF, LOW, MID, HIGH (HUD-047)
constexpr int kClickItem = 3;
constexpr int kEcoItem = 4;  // eco charge on or off (HUD-045)
constexpr int kStationItem = 5;  // the weather station mode on or off (HUD-087)
// The Settings item that opens the city picker (HUD-014).
constexpr int kCityItem = 6;
constexpr int kWifiItem = 7;  // opens the Wi-Fi screen (HUD-035)

// The DEBUG screen (HUD-065) is compiled into a debug build (AHUD_DEBUG_LOG=1) and the host tests,
// which do not set it; a release build (AHUD_DEBUG_LOG=0) leaves it out, as it leaves out the debug
// log's events.
#if !defined(AHUD_DEBUG_LOG) || AHUD_DEBUG_LOG
#define AHUD_SWITCHES 1
#else
#define AHUD_SWITCHES 0
#endif

// In a debug build Settings has a third button, DEBUG, the last item (HUD-065).
constexpr int kDebugItem = 10;

// The DEBUG screen's WI-FI SAVE (HUD-065): the radio's power save as HUD-043 sets it, every beacon,
// or none.
enum class WifiSave { Auto, Min, None };

// The DEBUG screen over Settings (HUD-065): switches for measuring what draws current on battery,
// turned off one at a time. Not kept: a start turns them all on.
struct Switches {
    bool polls = true;               // aHerald's polls over Wi-Fi
    bool weather = true;             // Open-Meteo's forecast
    bool wifi = true;                // the radio
    WifiSave save = WifiSave::Auto;  // the radio's power save
    bool imu = true;                 // the accelerometer, and so turns
    bool minute = true;              // the redraw each minute for the status bar's time
};
// Its rows, drawn as Settings' rows (kSwitchBack of them), then BACK as a button below them.
constexpr int kPollsSwitch = 0;
constexpr int kWeatherSwitch = 1;
constexpr int kWifiSwitch = 2;
constexpr int kSaveSwitch = 3;  // steps AUTO, MIN, NONE
constexpr int kImuSwitch = 4;
constexpr int kMinuteSwitch = 5;
constexpr int kSwitchBack = 6;
constexpr int kSwitchEntries = 7;

#if AHUD_SWITCHES
// `switches` with switch `item` changed; any other item leaves them as they are.
Switches change_switch(Switches switches, int item);
// The DEBUG screen's lines as settings_lines() gives them: the switches, the one selected marked
// with '>', then BACK.
std::vector<std::string> switch_lines(const Switches &switches, int selected);
// Each switch's mark in a debug build's status bar (HUD-076), in the DEBUG screen's order: On
// while on, Off while off; WI-FI SAVE On at AUTO, Half at MIN, Off at NONE.
enum class SwitchMark { On, Half, Off };
constexpr int kSwitchMarks = kSwitchBack;
std::array<SwitchMark, kSwitchMarks> switch_marks(const Switches &switches);
#endif

// `prefs` with item `item` switched; any other item leaves them as they are.
Prefs change_setting(Prefs prefs, int item);

// One byte for NVS; nothing stored (a device from before HUD-006) reads as the defaults.
uint8_t encode_prefs(const Prefs &prefs);
Prefs decode_prefs(std::optional<uint8_t> stored);

// What the device knows about itself for Settings. It holds no credentials: the Wi-Fi password and
// the HUD token never reach a page.
struct Device {
    Prefs prefs;
    bool provisioned = false;  // a Wi-Fi network is saved
    std::string wifi_problem;  // why Wi-Fi is off, "<stage>: <error>"; empty when it is not
    bool token_set = false;    // aHerald's HUD token is provisioned (HUD-035); never the token
    std::string wifi_joined;   // the network joined; empty when none (HUD-035)
    Clock clock;                    // the RTC's time as read at boot (HUD-013)
    std::optional<int> utc_offset;  // the last offset the host sent, kept in NVS
    WeatherState weather;           // the city, the forecast and the room (HUD-014)
    FirmwareInfo firmware;          // for the About page (HUD-023)
    DebugInfo debug;                // for the debug pages, read while one shows (HUD-046)
    bool asleep = false;            // the device is falling asleep: the status bar says so (HUD-044)
    bool off = false;               // the device is switching off: the status bar says so (HUD-049)
    bool debug_menu = false;        // a debug build: Settings offers DEBUG (HUD-065)
    bool station = false;           // the weather station mode is active (HUD-087)
    Switches switches;              // the DEBUG screen's switches
    AgentChoice agents;             // the agents shown (HUD-080)
    bool agents_refused = false;    // a third was turned on: the AGENTS screen warns
};

// The lines of Settings below its title and any problem: the items, the one selected marked with
// '>' (the last names the Wi-Fi network joined, HUD-035).
// Then the buttons: "SLEEP" and "POWER OFF"; the one armed by a first press "SLEEP? OK" or
// "OFF? OK"; both "UNPLUG FIRST" on external power (HUD-049). In a debug build "DEBUG" last
// (HUD-065).
std::vector<std::string> settings_lines(const Device &device, int selected, int armed = -1,
                                        bool unplug = false);

// The lines about the links, on the About page since HUD-048: the link and whether aHerald's token
// is set (never the token).
std::vector<std::string> link_lines(const HudState &state, Transport transport, int64_t local_ms,
                                    const Device &device);

}  // namespace hud
