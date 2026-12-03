#pragma once

// Blocks the pages and the Dashboard share (HUD-016): each draws into the rectangle it is given, so
// Agent, Sessions, Quota, Clock and Weather use them for the whole page or part of it, and the
// Dashboard lays the same blocks out side by side.

#include <cstdint>
#include <string_view>

#include "canvas.h"
#include "message.h"
#include "render.h"

namespace hud {

// The first session of `harness` in the host's order (waiting ones first); nullptr without one.
const Session *first_session(const Snapshot &snapshot, std::string_view harness);

// Agent's second view: the page below the status bar halved, Claude's half (index 0) then Codex's,
// side by side in landscape and stacked in portrait.
Rect agent_half(const Rect &area, int index);
// Where a half draws `harness`'s mascot: a quarter of the page's height at its top left; empty
// without one.
Rect half_mascot(const Rect &half, std::string_view harness);

// A Sessions row: two lines, the agent (its name, or its mascot on the second view) and the state
// on the first, the session name and folder under them.
constexpr int kSessionRowHeight = 84;
// Where a row of the second view draws `harness`'s mascot; empty without one.
Rect row_mascot(const Rect &row, std::string_view harness);

// One session in `row`: its state's badge and its agent's name, or with `mascot` the agent's
// mascot where it has one, and the state and how long on the first line; "name / folder" under
// them.
void session_row(Canvas &canvas, const Rect &row, const Session &session, int64_t now, GrayLevel ink,
                 bool mascot);

// Half of Agent's second view: `harness`'s mascot (its name without one), what `session` does and
// for how long beside it, and its name and folder under it; nothing without a session.
void agent_half_card(Canvas &canvas, const Rect &half, std::string_view harness, const Session *session,
                     int64_t now, bool mascots);

}  // namespace hud
