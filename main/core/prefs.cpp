#include "prefs.h"

#include "text.h"

namespace hud {

namespace {

// Bits set mean "off", so a stored 0 and nothing stored both read as the defaults.
constexpr uint8_t kSoundOff = 1;
constexpr uint8_t kMascotsOff = 2;

const char *on_off(bool on) { return on ? "ON" : "OFF"; }

}  // namespace

int view_count(Page) { return 1; }

Prefs change_view(Prefs prefs, Page) { return prefs; }

uint32_t encode_views(const Prefs &) { return 0; }

void decode_views(Prefs &, std::optional<uint32_t>) {}

Prefs change_setting(Prefs prefs, int item)
{
    if (item == 0) prefs.sound = !prefs.sound;
    if (item == 1) prefs.mascots = !prefs.mascots;
    return prefs;
}

uint8_t encode_prefs(const Prefs &prefs)
{
    return static_cast<uint8_t>((prefs.sound ? 0 : kSoundOff) | (prefs.mascots ? 0 : kMascotsOff));
}

Prefs decode_prefs(std::optional<uint8_t> stored)
{
    const uint8_t bits = stored.value_or(0);
    return Prefs{(bits & kSoundOff) == 0, (bits & kMascotsOff) == 0};
}

std::vector<std::string> settings_lines(const HudState &state, Transport transport,
                                        int64_t local_ms, const Device &device, int selected)
{
    std::vector<std::string> lines;
    const std::string items[kSettingItems] = {
        std::string("WAIT SOUND: ") + on_off(device.prefs.sound),
        std::string("MASCOTS: ") + on_off(device.prefs.mascots),
    };
    for (int i = 0; i < kSettingItems; ++i) lines.push_back((i == selected ? "> " : "  ") + items[i]);

    const char *link = transport == Transport::Usb    ? "USB"
                       : transport == Transport::WiFi ? "WI-FI"
                                                      : "NONE";
    lines.push_back(std::string("LINK: ") + link);

    const std::string age = format_duration(state.silent_ms(local_ms) / 1000);
    switch (state.freshness(local_ms)) {
    case Freshness::None: lines.push_back("DATA: NONE YET"); break;
    case Freshness::Fresh: lines.push_back("DATA: " + age + " AGO"); break;
    case Freshness::Stale: lines.push_back("DATA: STALE, " + age + " AGO"); break;
    }

    if (!device.wifi_problem.empty()) {
        lines.push_back("WI-FI: OFF, " + ascii_fold(device.wifi_problem, 60));
    } else {
        lines.push_back(device.provisioned ? "WI-FI: PROVISIONED" : "WI-FI: NOT PROVISIONED");
    }
    return lines;
}

}  // namespace hud
