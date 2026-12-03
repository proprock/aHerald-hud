#pragma once

// The Dashboard (HUD-005): sessions and quota on one screen, the session block beside the quota
// block in landscape and above it in portrait. Pure.

#include <string>
#include <string_view>
#include <vector>

#include "message.h"
#include "render.h"

namespace hud {

struct DashboardLayout {
    Rect claude;
    Rect codex;
    Rect clock;
    Rect weather;
};

// The four blocks in `area` (the whole page, status bar included).
DashboardLayout dashboard_layout(const Rect &area);

// Where an agent's block draws its mascot (top right) and its quota bars (at the bottom).
Rect block_mascot(const Rect &block, std::string_view harness);
Rect block_bars(const Rect &block);

// The text the first Dashboard wrote (HUD-005); goes with the redesign (HUD-016).
struct DashboardText {
    std::string counts;
    std::vector<std::string> rows;
    std::string not_shown;
    std::string not_sent;
    std::vector<std::string> quota;
    std::vector<bool> quota_heading;
};
DashboardText dashboard_text(const Snapshot &snapshot, int64_t now, size_t rows, size_t chars);

// Draws the Dashboard below the status bar of `area`; `brief` leaves out the session rows.
void draw_dashboard(Canvas &canvas, const Rect &area, const Snapshot &snapshot, int64_t now,
                    bool brief = false);

// The Quota page's second view: each agent's lines as the Dashboard writes them, larger, in `body`.
void draw_quota_figures(Canvas &canvas, const Rect &body, const Snapshot &snapshot, int64_t now);

}  // namespace hud
