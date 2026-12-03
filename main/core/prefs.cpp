#include "prefs.h"

namespace hud {

Prefs change_setting(Prefs prefs, int) { return prefs; }

uint8_t encode_prefs(const Prefs &) { return 0; }

Prefs decode_prefs(std::optional<uint8_t>) { return {}; }

std::vector<std::string> settings_lines(const HudState &, Transport, int64_t, const Device &, int)
{
    return {};
}

}  // namespace hud
