#pragma once

// The Dashboard (HUD-005, redesigned in HUD-016): four blocks, Claude and Codex over Clock and
// Weather in landscape, a row per agent over Clock beside Weather in portrait. The blocks are those
// of the single pages (blocks.h), laid out smaller.

#include <cstdint>
#include <string_view>

#include "hud_state.h"
#include "prefs.h"
#include "render.h"

namespace hud {

// The agent blocks are the chosen agents' (agents.h, HUD-081), in order; `second` is empty when
// there is one block, which then takes both blocks' room.
struct DashboardLayout {
    Rect first;
    Rect second;
    Rect clock;
    Rect weather;
};

// The blocks in `area` (the whole page, status bar included) for `agents` agent blocks (1 or 2).
DashboardLayout dashboard_layout(const Rect &area, int agents = 2);

// Where an agent's block draws its mascot (top right) and its quota bars (at the bottom).
Rect block_mascot(const Rect &block, std::string_view harness);
Rect block_bars(const Rect &block);

// Draws the Dashboard below the status bar of `area`. The first view draws an agent as its mascot,
// the session name and state, the folder and the quota bars; the second writes it as lines.
void draw_dashboard(Canvas &canvas, const Rect &area, const HudState &state, const Device &device,
                    int64_t local_ms);

}  // namespace hud
