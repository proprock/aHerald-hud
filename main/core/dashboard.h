#pragma once

// The Dashboard (HUD-005): sessions and quota on one screen, the session block beside the quota
// block in landscape and above it in portrait. Pure.

#include <string>
#include <vector>

#include "message.h"
#include "render.h"

namespace hud {

struct DashboardLayout {
    Rect sessions;
    Rect quota;
};

// The two blocks in `area` (the whole page, status bar included).
DashboardLayout dashboard_layout(const Rect &area);

// What the Dashboard writes.
struct DashboardText {
    // How many sessions are in each state, "1 WAITS 2 WORKS"; "NO SESSIONS" without any.
    std::string counts;
    // One line per session that has room: harness, state, how long, label; at most `chars` long.
    std::vector<std::string> rows;
    // Sessions received without room on the screen ("+2 MORE"), and sessions the host left out of
    // the snapshot (`more`, "+12 NOT SENT"), whose harness and state are unknown; empty when none.
    std::string not_shown;
    std::string not_sent;
    // Per agent a name line (with its status while the quota is not current), then a line per
    // window ("5H 77% LEFT, RESET IN 2h13m") or its spend line; "NO QUOTA YET" without any.
    std::vector<std::string> quota;
    // Which quota lines name an agent.
    std::vector<bool> quota_heading;
};

// The text for `snapshot` at the host's time `now`, with room for `rows` sessions of `chars`
// characters.
DashboardText dashboard_text(const Snapshot &snapshot, int64_t now, size_t rows, size_t chars);

// Draws the Dashboard below the status bar of `area`; `brief` leaves out the session rows.
void draw_dashboard(Canvas &canvas, const Rect &area, const Snapshot &snapshot, int64_t now,
                    bool brief = false);

// The Quota page's second view: each agent's lines as the Dashboard writes them, larger, in `body`.
void draw_quota_figures(Canvas &canvas, const Rect &body, const Snapshot &snapshot, int64_t now);

}  // namespace hud
