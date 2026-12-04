#include "networks.h"

namespace hud {

void Networks::save(const std::string &, const std::string &, std::optional<std::string>) {}
bool Networks::forget(std::string_view) { return false; }
void Networks::mark_used(std::string_view) {}
const Network *Networks::find(std::string_view) const { return nullptr; }
std::vector<Network> choose(const Networks &, const std::vector<Heard> &) { return {}; }
std::string encode_networks(const Networks &) { return ""; }
std::optional<Networks> decode_networks(std::string_view) { return std::nullopt; }
std::string networks_record(const Networks &) { return ""; }
std::string forgotten_record(bool) { return ""; }

}  // namespace hud
