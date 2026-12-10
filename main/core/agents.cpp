#include "agents.h"

#include <algorithm>
#include <cstdlib>

#include "text.h"

namespace hud {

namespace {

constexpr int kHarnessCount = static_cast<int>(kHarnesses.size());
// A learnt agent's name is kept to this many characters.
constexpr size_t kAgentNameChars = 16;

int bits(uint8_t mask)
{
    int count = 0;
    for (; mask != 0; mask &= static_cast<uint8_t>(mask - 1)) ++count;
    return count;
}

std::vector<std::string> picked(uint8_t mask, const std::vector<std::string> &names)
{
    std::vector<std::string> out;
    for (size_t i = 0; i < names.size(); ++i)
        if ((mask >> i) & 1U) out.push_back(names[i]);
    return out;
}

std::vector<std::string> harness_names()
{
    return std::vector<std::string>(kHarnesses.begin(), kHarnesses.end());
}

// A mask read from NVS: digits only, within `count` entries and at most kMaxChosen on.
std::optional<uint8_t> parse_mask(std::string_view text, size_t count)
{
    if (text.empty() || text.size() > 3) return std::nullopt;
    int value = 0;
    for (const char c : text) {
        if (c < '0' || c > '9') return std::nullopt;
        value = value * 10 + (c - '0');
    }
    if (value >= (1 << count) || bits(static_cast<uint8_t>(value)) > kMaxChosen) return std::nullopt;
    return static_cast<uint8_t>(value);
}

}  // namespace

std::vector<std::string> usage_agents(const AgentChoice &choice)
{
    std::vector<std::string> names(kFixedUsage.begin(), kFixedUsage.end());
    names.insert(names.end(), choice.learnt.begin(), choice.learnt.end());
    if (names.size() > kUsageAgents) names.resize(kUsageAgents);
    return names;
}

std::vector<std::string> chosen_events(const AgentChoice &choice) { return picked(choice.events, harness_names()); }

std::vector<std::string> chosen_usage(const AgentChoice &choice) { return picked(choice.usage, usage_agents(choice)); }

int agent_entries(const AgentChoice &choice) { return agents_back(choice) + 1; }

int agents_back(const AgentChoice &choice) { return kHarnessCount + static_cast<int>(usage_agents(choice).size()); }

Toggle toggle_agent(AgentChoice &choice, int entry)
{
    if (entry < 0 || entry >= agents_back(choice)) return Toggle::None;
    const bool events = entry < kHarnessCount;
    uint8_t &mask = events ? choice.events : choice.usage;
    const uint8_t bit = static_cast<uint8_t>(1U << (events ? entry : entry - kHarnessCount));
    if ((mask & bit) == 0 && bits(mask) >= kMaxChosen) return Toggle::TooMany;
    mask ^= bit;
    return Toggle::Changed;
}

bool learn_usage(AgentChoice &choice, const Snapshot &snapshot)
{
    bool learnt = false;
    for (const Quota &quota : snapshot.usage) {
        const std::string name = ascii_fold(quota.agent, kAgentNameChars);
        if (name.empty() || name.find_first_of("|,") != std::string::npos) continue;
        const std::vector<std::string> listed = usage_agents(choice);
        if (std::find(listed.begin(), listed.end(), name) != listed.end()) continue;
        if (listed.size() >= kUsageAgents) break;
        choice.learnt.push_back(name);
        learnt = true;
    }
    return learnt;
}

std::vector<std::string> agent_lines(const AgentChoice &choice, int selected)
{
    std::vector<std::string> lines;
    const auto add = [&](const std::string &name, bool on) {
        const int i = static_cast<int>(lines.size());
        lines.push_back((i == selected ? "> " : "  ") + upper(name) + (on ? ": ON" : ": OFF"));
    };
    for (int i = 0; i < kHarnessCount; ++i) add(kHarnesses[static_cast<size_t>(i)], (choice.events >> i) & 1U);
    const std::vector<std::string> usage = usage_agents(choice);
    for (size_t i = 0; i < usage.size(); ++i) add(usage[i], (choice.usage >> i) & 1U);
    lines.push_back(static_cast<int>(lines.size()) == selected ? "> BACK" : "  BACK");
    return lines;
}

std::string agents_summary(const AgentChoice &choice)
{
    std::string summary;
    for (const std::string &name : chosen_events(choice)) summary += (summary.empty() ? "" : "+") + upper(name);
    return summary.empty() ? "NONE" : summary;
}

std::string encode_agents(const AgentChoice &choice)
{
    std::string text = std::to_string(choice.events) + "|" + std::to_string(choice.usage) + "|";
    for (size_t i = 0; i < choice.learnt.size(); ++i) text += (i == 0 ? "" : ",") + choice.learnt[i];
    return text;
}

AgentChoice decode_agents(std::optional<std::string_view> stored)
{
    if (!stored) return {};
    const std::string_view text = *stored;
    const size_t first = text.find('|');
    const size_t second = first == std::string_view::npos ? first : text.find('|', first + 1);
    if (second == std::string_view::npos) return {};
    AgentChoice choice;
    const std::string_view learnt = text.substr(second + 1);
    size_t start = 0;
    while (start < learnt.size()) {
        const size_t comma = std::min(learnt.find(',', start), learnt.size());
        const std::string name = ascii_fold(learnt.substr(start, comma - start), kAgentNameChars);
        if (!name.empty() && kFixedUsage.size() + choice.learnt.size() < kUsageAgents) choice.learnt.push_back(name);
        start = comma + 1;
    }
    const auto events = parse_mask(text.substr(0, first), kHarnesses.size());
    const auto usage = parse_mask(text.substr(first + 1, second - first - 1), usage_agents(choice).size());
    if (!events || !usage) return {};
    choice.events = *events;
    choice.usage = *usage;
    return choice;
}

std::vector<AgentSlot> agent_slots(const AgentChoice &choice)
{
    const std::vector<std::string> events = chosen_events(choice);
    const std::vector<std::string> usage = chosen_usage(choice);
    const size_t count = std::max<size_t>({events.size(), usage.size(), 1});
    std::vector<AgentSlot> slots(count);
    for (size_t i = 0; i < count; ++i) {
        if (i < events.size()) slots[i].harness = events[i];
        if (i < usage.size()) slots[i].usage = usage[i];
    }
    return slots;
}

bool shows_harness(const AgentChoice &choice, std::string_view harness)
{
    int index = kHarnessCount - 1;  // "other"
    for (int i = 0; i < kHarnessCount; ++i)
        if (harness == kHarnesses[static_cast<size_t>(i)]) index = i;
    return ((choice.events >> index) & 1U) != 0;
}

Snapshot shown_snapshot(const Snapshot &snapshot, const AgentChoice &choice)
{
    Snapshot shown = snapshot;
    shown.sessions.clear();
    for (const Session &session : snapshot.sessions)
        if (shows_harness(choice, session.harness)) shown.sessions.push_back(session);
    shown.usage.clear();
    for (const std::string &agent : chosen_usage(choice)) {
        for (const Quota &quota : snapshot.usage) {
            if (quota.agent == agent) {
                shown.usage.push_back(quota);
                break;
            }
        }
    }
    return shown;
}

}  // namespace hud
