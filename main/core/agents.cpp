#include "agents.h"

namespace hud {

std::vector<std::string> usage_agents(const AgentChoice &) { return {}; }
std::vector<std::string> chosen_events(const AgentChoice &) { return {}; }
std::vector<std::string> chosen_usage(const AgentChoice &) { return {}; }
int agent_entries(const AgentChoice &) { return 0; }
int agents_back(const AgentChoice &) { return 0; }
Toggle toggle_agent(AgentChoice &, int) { return Toggle::None; }
bool learn_usage(AgentChoice &, const Snapshot &) { return false; }
std::vector<std::string> agent_lines(const AgentChoice &, int) { return {}; }
std::string agents_summary(const AgentChoice &) { return {}; }
std::string encode_agents(const AgentChoice &) { return {}; }
AgentChoice decode_agents(std::optional<std::string_view>) { return {}; }
std::vector<AgentSlot> agent_slots(const AgentChoice &) { return {}; }
bool shows_harness(const AgentChoice &, std::string_view) { return true; }

}  // namespace hud
