#include "about.h"

namespace hud {

std::string format_size(uint32_t) { return ""; }
std::string about_hint(const FirmwareInfo &) { return ""; }
std::vector<std::string> about_lines(const FirmwareInfo &) { return {}; }

}  // namespace hud
