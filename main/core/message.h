#pragma once

// The records of the aHerald HUD protocol v1, parsed from JSON.

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace hud {

constexpr uint32_t kProtocolVersion = 1;
constexpr size_t kMaxSnapshotBytes = 2048;

enum class State { Working, NeedsYou, Done, Idle };

struct Session {
    std::string id;
    std::string harness;
    std::string label;  // Empty when absent.
    State state = State::Idle;
    int64_t since = 0;
};

struct Window {
    bool present = false;
    int used = 0;  // Whole percent, 0-100.
    bool has_resets = false;
    int64_t resets = 0;
};

struct Quota {
    std::string agent;
    Window five_hour;
    Window seven_day;
};

struct Snapshot {
    uint64_t rev = 0;
    int64_t now = 0;
    uint32_t stale_after = 60;
    std::vector<Session> sessions;
    uint32_t more = 0;
    std::vector<Quota> usage;
};

struct Provision {
    std::string ssid;
    std::string psk;
    std::string url;
    std::string token;
};

enum class Kind { Invalid, UnknownVersion, Snapshot, Heartbeat, Provision };

struct Message {
    Kind kind = Kind::Invalid;
    Snapshot snapshot;
    int64_t heartbeat_now = 0;
    Provision provision;
};

// Parses one record. A snapshot over kMaxSnapshotBytes, a wrong type or a missing field is Invalid;
// a snapshot of another `v` is UnknownVersion. A session with an unknown state is left out.
Message parse_message(std::string_view json);

// Checks provisioning values the way aHerald does; returns an empty string when they are usable,
// otherwise the reason (never a value).
std::string check_provision(const Provision &provision);

}  // namespace hud
