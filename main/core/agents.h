#pragma once

// Which agents the pages show (HUD-080, HUD-081): the harnesses whose sessions they list and the
// agents whose usage they draw, chosen on the AGENTS screen over Settings and kept in NVS. Pure.
// Only what is shown is chosen: a wait beeps and takes the screen over whatever its harness.

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "message.h"

namespace hud {

// The harnesses the protocol names, in the screen's order; a session of any other reads as "other".
constexpr std::array<const char *, 7> kHarnesses{"claude", "codex", "opencode", "pi", "goose", "crush", "other"};
// The usage agents always listed; the agents a snapshot's usage brings besides follow them, kept, up
// to kUsageAgents in all.
constexpr std::array<const char *, 2> kFixedUsage{"claude", "codex"};
constexpr size_t kUsageAgents = 6;
// At most this many on in each group (the owner, 2026-12-10).
constexpr int kMaxChosen = 2;

struct AgentChoice {
    uint8_t events = 0b11;  // bit i: kHarnesses[i] chosen; Claude and Codex by default
    uint8_t usage = 0b11;   // bit i: usage_agents()[i] chosen
    std::vector<std::string> learnt;  // usage agents beyond kFixedUsage, in the order first seen
};

// The usage agents listed: kFixedUsage, then the learnt ones.
std::vector<std::string> usage_agents(const AgentChoice &choice);
// The chosen harnesses and usage agents, in the screen's order.
std::vector<std::string> chosen_events(const AgentChoice &choice);
std::vector<std::string> chosen_usage(const AgentChoice &choice);

// The AGENTS screen's entries: the harnesses, the usage agents, then BACK.
int agent_entries(const AgentChoice &choice);
int agents_back(const AgentChoice &choice);
// Entry `entry` switched: Changed, TooMany when it would be a third on in its group (nothing
// changes), None for BACK or an entry out of range.
enum class Toggle { Changed, TooMany, None };
Toggle toggle_agent(AgentChoice &choice, int entry);
// The usage agents `snapshot` brings that the list lacks, added while there is room; whether any was.
bool learn_usage(AgentChoice &choice, const Snapshot &snapshot);

// The screen's lines as settings_lines() gives them: "CLAUDE: ON" per entry, the one selected marked
// with '>', then BACK.
std::vector<std::string> agent_lines(const AgentChoice &choice, int selected);
// Settings' AGENTS row value: the chosen harnesses, "CLAUDE+CODEX", or "NONE".
std::string agents_summary(const AgentChoice &choice);

// For NVS: "<events>|<usage>|<learnt>,<learnt>"; a stored text that is not one reads as the default.
std::string encode_agents(const AgentChoice &choice);
AgentChoice decode_agents(std::optional<std::string_view> stored);

// The Dashboard's and the Agent page's blocks (HUD-081): block N the N-th chosen harness and the
// N-th chosen usage agent, either empty where its group has fewer; as many blocks as the larger
// group, at least one.
struct AgentSlot {
    std::string harness;
    std::string usage;
};
std::vector<AgentSlot> agent_slots(const AgentChoice &choice);
// Whether a session of `harness` is listed.
bool shows_harness(const AgentChoice &choice, std::string_view harness);
// What Agent, the Dashboard, Usage and their hints on Home show of `snapshot`: the chosen harnesses'
// sessions in its order, and the chosen usage agents' quotas in the choice's order (those it lacks
// left out). The Sessions page and a wait's takeover read the whole snapshot (the owner,
// 2026-12-10).
Snapshot shown_snapshot(const Snapshot &snapshot, const AgentChoice &choice);

}  // namespace hud
