#pragma once

// The records of the aHerald HUD protocol v1, parsed from JSON.

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "pages.h"

namespace hud {

constexpr uint32_t kProtocolVersion = 1;
constexpr size_t kMaxSnapshotBytes = 2048;

enum class State { Working, NeedsYou, Done, Idle };

struct Session {
    std::string id;
    std::string harness;
    std::string name;    // the session name (AH-345); empty when absent
    std::string folder;  // the folder name (AH-345); empty when absent
    State state = State::Idle;
    int64_t since = 0;
    bool dismissed = false;  // a wait whose card was closed in aHerald (AH-355, HUD-033)
};

// The session name and the folder as one line, "Fix the build / aHerald"; either alone, or empty.
std::string session_label(const Session &session);

struct Window {
    bool present = false;
    int used = 0;  // Whole percent, 0-100.
    bool has_resets = false;
    int64_t resets = 0;
};

// An account billed without windows, as the tray's spend line (aHerald 0.21 and later).
struct Spend {
    bool present = false;
    std::string kind;  // "spend", or "extra" for extra usage.
    std::string plan;
    std::string used;
    std::string limit;
    std::string currency;  // Empty when absent.
    bool has_percent = false;
    double percent = 0;
};

struct Quota {
    std::string agent;
    Window five_hour;
    Window seven_day;
    // "loading", "unavailable" or "disabled" while the quota is not current; empty when it is.
    std::string status;
    Spend spend;
};

struct Snapshot {
    uint64_t rev = 0;
    int64_t now = 0;
    uint32_t stale_after = 60;
    std::vector<Session> sessions;
    uint32_t more = 0;
    std::vector<Quota> usage;
    // `usage_display` is "remain": quota is shown as the part left, not the part used.
    bool show_remaining = false;
    // The host's offset from UTC in minutes (aHerald's AH-344); absent from older aHerald.
    std::optional<int> utc_offset;
};

struct Provision {
    std::string ssid;
    std::string psk;
    std::string url;
    std::string token;
};

// How a request to show a page lays it out (HUD-019): held one way, or turned by the accelerometer.
enum class Layout { Auto, Landscape, Portrait };

// `{"show":{"id","page","view","orientation"}}` (HUD-019); a field left out or unknown is absent.
struct ShowRequest {
    uint32_t id = 0;
    std::optional<Page> page;
    std::optional<int> view;
    std::optional<Layout> layout;
};

// Shot: the host asks for a screenshot over USB (HUD-018); Show: to show a page (HUD-019);
// Networks and Forget: for the saved Wi-Fi networks or to forget one (HUD-034).
// Diag and Log: for the diagnostics and a page of the debug log over USB (HUD-059).
enum class Kind { Invalid, UnknownVersion, Snapshot, Heartbeat, Provision, Shot, Show, Networks, Forget, Diag, Log };

struct Message {
    Kind kind = Kind::Invalid;
    Snapshot snapshot;
    int64_t heartbeat_now = 0;
    Provision provision;
    uint32_t shot_id = 0;  // 1 to 4294967295
    uint32_t diag_id = 0;  // 1 to 4294967295, for Diag and Log
    uint64_t log_from = 0;  // the first event number a Log asks for
    ShowRequest show;
    std::string forget_ssid;
};

// Parses one record. A snapshot over kMaxSnapshotBytes, a wrong type or a missing field is Invalid;
// a snapshot of another `v` is UnknownVersion. A session with an unknown state is left out.
Message parse_message(std::string_view json);

// Checks provisioning values the way aHerald does; returns an empty string when they are usable,
// otherwise the reason (never a value).
std::string check_provision(const Provision &provision);

}  // namespace hud
