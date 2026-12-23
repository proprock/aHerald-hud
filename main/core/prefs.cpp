#include "prefs.h"

#include "text.h"

namespace hud {

namespace {

// Bits set mean "off" for what is on by default and "on" for what is off by default, so a stored 0
// and nothing stored both read as the defaults.
constexpr uint8_t kEcoOff = 1;  // HUD-045
constexpr uint8_t kMascotsOff = 2;
constexpr uint8_t kClickOn = 4;  // HUD-042
constexpr uint8_t kStationOn = 32;  // HUD-087, above the sound's bits
// The wait sound's steps below HIGH, in bits 3 and 4: 0 HIGH, 1 MID, 2 LOW, 3 OFF (HUD-047).
constexpr int kSoundShift = 3;
constexpr uint8_t kSoundMask = 3;

uint8_t sound_steps(Volume sound)
{
    switch (sound) {
    case Volume::Off: return 3;
    case Volume::Low: return 2;
    case Volume::Mid: return 1;
    case Volume::High: break;
    }
    return 0;
}

Volume sound_of(uint8_t steps)
{
    return steps == 3 ? Volume::Off : steps == 2 ? Volume::Low : steps == 1 ? Volume::Mid : Volume::High;
}

// The next step round the ring, as pocketplay steps its settings: OFF, LOW, MID, HIGH, OFF.
Volume next_sound(Volume sound)
{
    switch (sound) {
    case Volume::Off: return Volume::Low;
    case Volume::Low: return Volume::Mid;
    case Volume::Mid: return Volume::High;
    case Volume::High: break;
    }
    return Volume::Off;
}

const char *sound_name(Volume sound)
{
    switch (sound) {
    case Volume::Off: return "OFF";
    case Volume::Low: return "LOW";
    case Volume::Mid: return "MID";
    case Volume::High: break;
    }
    return "HIGH";
}

const char *on_off(bool on) { return on ? "ON" : "OFF"; }

}  // namespace

int view_count(Page page)
{
    switch (page) {
    case Page::Agent:      // a large or a small mascot
    case Page::Dashboard:  // with or without the session rows
    case Page::Sessions:   // with or without labels
    case Page::Weather:    // now, or the next days
        return 2;
    case Page::Quota:  // bars, bars with the pace, the burn graph, or figures (HUD-054)
        return 4;
    case Page::Clock:  // the time in digits or on a dial (HUD-022)
        return 2;
    default:
        return 1;
    }
}

Prefs change_view(Prefs prefs, Page page, Stand stand)
{
    uint8_t &view = prefs.views[static_cast<size_t>(stand)][static_cast<size_t>(page)];
    view = static_cast<uint8_t>((view + 1) % view_count(page));
    return prefs;
}

// The pages whose view is kept: four bits each fill the word. About, the ninth, has one view.
constexpr size_t kStoredViews = 8;

uint32_t encode_views(const Prefs &prefs, Stand stand)
{
    const auto &views = prefs.views[static_cast<size_t>(stand)];
    uint32_t word = 0;
    for (size_t i = 0; i < kStoredViews; ++i) word |= (views[i] & 0xFu) << (i * 4);
    return word;
}

void decode_views(Prefs &prefs, std::optional<uint32_t> landscape, std::optional<uint32_t> portrait)
{
    const uint32_t words[2] = {landscape.value_or(0), portrait.value_or(landscape.value_or(0))};
    for (size_t stand = 0; stand < 2; ++stand) {
        for (size_t i = 0; i < kStoredViews; ++i) {
            const uint8_t view = static_cast<uint8_t>((words[stand] >> (i * 4)) & 0xFu);
            prefs.views[stand][i] = view < view_count(static_cast<Page>(i)) ? view : 0;
        }
    }
}

Prefs change_setting(Prefs prefs, int item)
{
    if (item == kMascotsItem) prefs.mascots = !prefs.mascots;
    if (item == kSoundItem) prefs.sound = next_sound(prefs.sound);
    if (item == kClickItem) prefs.click = !prefs.click;
    if (item == kEcoItem) prefs.eco = !prefs.eco;
    if (item == kStationItem) prefs.station = !prefs.station;
    return prefs;
}

uint8_t encode_prefs(const Prefs &prefs)
{
    return static_cast<uint8_t>((prefs.eco ? 0 : kEcoOff) | (prefs.mascots ? 0 : kMascotsOff) |
                                (prefs.click ? kClickOn : 0) | (prefs.station ? kStationOn : 0) | (sound_steps(prefs.sound) << kSoundShift));
}

Prefs decode_prefs(std::optional<uint8_t> stored)
{
    const uint8_t bits = stored.value_or(0);
    Prefs prefs;
    prefs.mascots = (bits & kMascotsOff) == 0;
    prefs.click = (bits & kClickOn) != 0;
    prefs.eco = (bits & kEcoOff) == 0;
    prefs.station = (bits & kStationOn) != 0;
    prefs.sound = sound_of((bits >> kSoundShift) & kSoundMask);
    return prefs;
}

std::vector<std::string> settings_lines(const Device &device, int selected, int armed, bool unplug)
{
    std::vector<std::string> lines;
    const std::string items[kSettingRows] = {
        "AGENTS: " + agents_summary(device.agents),
        std::string("MASCOTS: ") + on_off(device.prefs.mascots),
        std::string("WAIT SOUND: ") + sound_name(device.prefs.sound),
        std::string("CLICK SOUND: ") + on_off(device.prefs.click),
        std::string("ECO CHARGE: ") + on_off(device.prefs.eco),
        std::string("WEATHER STATION: ") + on_off(device.prefs.station),
        "CITY: " + (device.weather.city ? device.weather.city->name : std::string("NONE")),
        "WI-FI: " + (!device.wifi_problem.empty() ? "OFF, " + ascii_fold(device.wifi_problem, 60)
                     : !device.wifi_joined.empty() ? ascii_fold(device.wifi_joined, 32)
                     : device.provisioned          ? std::string("NOT JOINED")
                                                   : std::string("NONE SAVED")),
    };
    for (int i = 0; i < kSettingRows; ++i) lines.push_back((i == selected ? "> " : "  ") + items[i]);
    // The buttons (HUD-049): what a first press armed asks for the second; off on the cable.
    for (int item : {kSleepItem, kPowerOffItem}) {
        const bool sleep = item == kSleepItem;
        const std::string label = unplug         ? "UNPLUG FIRST"
                                  : armed == item ? (sleep ? "SLEEP? OK" : "OFF? OK")
                                                  : (sleep ? "SLEEP" : "POWER OFF");
        lines.push_back((item == selected ? "> " : "  ") + label);
    }
#if AHUD_SWITCHES
    if (device.debug_menu) lines.push_back(kDebugItem == selected ? "> DEBUG" : "  DEBUG");  // HUD-065
#endif
    return lines;
}

#if AHUD_SWITCHES
Switches change_switch(Switches switches, int item)
{
    switch (item) {
    case kPollsSwitch: switches.polls = !switches.polls; break;
    case kWeatherSwitch: switches.weather = !switches.weather; break;
    case kWifiSwitch: switches.wifi = !switches.wifi; break;
    case kSaveSwitch:
        switches.save = switches.save == WifiSave::Auto  ? WifiSave::Min
                        : switches.save == WifiSave::Min ? WifiSave::None
                                                         : WifiSave::Auto;
        break;
    case kImuSwitch: switches.imu = !switches.imu; break;
    case kMinuteSwitch: switches.minute = !switches.minute; break;
    default: break;
    }
    return switches;
}

std::array<SwitchMark, kSwitchMarks> switch_marks(const Switches &switches)
{
    const auto mark = [](bool on) { return on ? SwitchMark::On : SwitchMark::Off; };
    std::array<SwitchMark, kSwitchMarks> marks{};
    marks[kPollsSwitch] = mark(switches.polls);
    marks[kWeatherSwitch] = mark(switches.weather);
    marks[kWifiSwitch] = mark(switches.wifi);
    marks[kSaveSwitch] = switches.save == WifiSave::Auto  ? SwitchMark::On
                         : switches.save == WifiSave::Min ? SwitchMark::Half
                                                          : SwitchMark::Off;
    marks[kImuSwitch] = mark(switches.imu);
    marks[kMinuteSwitch] = mark(switches.minute);
    return marks;
}

std::vector<std::string> switch_lines(const Switches &switches, int selected)
{
    const char *save = switches.save == WifiSave::Auto ? "AUTO" : switches.save == WifiSave::Min ? "MIN" : "NONE";
    const std::string items[kSwitchEntries] = {
        std::string("POLLS: ") + on_off(switches.polls),   std::string("WEATHER: ") + on_off(switches.weather),
        std::string("WI-FI: ") + on_off(switches.wifi),    std::string("WI-FI SAVE: ") + save,
        std::string("IMU: ") + on_off(switches.imu),       std::string("MINUTE: ") + on_off(switches.minute),
        "BACK",
    };
    std::vector<std::string> lines;
    for (int i = 0; i < kSwitchEntries; ++i) lines.push_back((i == selected ? "> " : "  ") + items[i]);
    return lines;
}
#endif

std::vector<std::string> link_lines(const HudState &state, Transport transport, int64_t local_ms,
                                    const Device &device)
{
    std::vector<std::string> lines;
    const char *link = transport == Transport::Usb    ? "USB"
                       : transport == Transport::WiFi ? "WI-FI"
                                                      : "NONE";
    // Stale data means no live link; the last one is named (HUD-029).
    const bool stale = state.freshness(local_ms) == Freshness::Stale && transport != Transport::None;
    lines.push_back(stale ? std::string("LINK: NONE, LAST ") + link : std::string("LINK: ") + link);
    // The data's age is the status bar's STALE and, later, the debug page's (HUD-046).
    // Whether it is set, never the token itself.
    lines.push_back(device.token_set ? "TOKEN: SET" : "TOKEN: NOT SET");
    return lines;
}

}  // namespace hud
