#pragma once

// Blocks the pages and the Dashboard share (HUD-016): each draws into the rectangle it is given, so
// Agent, Sessions, Quota, Clock and Weather use them for the whole page or part of it, and the
// Dashboard lays the same blocks out side by side.

#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "burn.h"
#include "canvas.h"
#include "clock.h"
#include "message.h"
#include "prefs.h"
#include "render.h"

namespace hud {

// The first session of `harness` in the host's order (waiting ones first); nullptr without one.
const Session *first_session(const Snapshot &snapshot, std::string_view harness);

// Agent's second view: the page below the status bar halved, Claude's half (index 0) then Codex's,
// side by side in landscape and stacked in portrait.
Rect agent_half(const Rect &area, int index);
// Where a half draws `harness`'s mascot, as its agent card stands it; empty without one.
Rect half_mascot(const Rect &half, std::string_view harness);

// A session's first line the same way on every page (the owner, 2026-12-04): the agent's name when
// `harness` (no mascot stands for it) and the state at the left, how long at the right.
std::pair<std::string, std::string> session_status(const Session &session, int64_t now, bool harness);
// Two labels sharing a line of `chars` characters, one at each end with a space at least between:
// as they are when they fit; otherwise the right one keeps up to half, the left the rest, each cut
// marked "..".
std::pair<std::string, std::string> fit_pair(const std::string &left, const std::string &right, int chars);
// A session's name and folder in lines of `chars` characters, each line a left and a right part
// (HUD-028): one line, the name at the left and the folder at the right, when they fit; otherwise
// the name wraps onto two lines and the folder shares the second with the name's rest as fit_pair
// shares a line. One label alone wraps onto two lines (at the right for a folder), the rest cut.
std::vector<std::pair<std::string, std::string>> name_and_folder(const std::string &name,
                                                                 const std::string &folder, int chars);

// Where an agent card puts its parts (the owner, 2026-12-04). Standing tall (or without a mascot):
// the mascot at the top centre, the agent's name centred under it, then the words. Standing wide:
// the mascot at the top left with the name centred under it, the words to the right. `mascot` is
// the mascot's size (0 for none), `name_scale` the name's (0 for no name).
struct AgentCard {
    Rect mascot;
    Rect name;
    Rect words;  // the state and how long, the session name and the folder
    bool wide = false;  // the words beside the mascot: centred in their height, roomier (HUD-031)
};
AgentCard agent_card(const Rect &card, int mascot, int name_scale);
// A session in its card: the mascot, the agent's name, then the state at the left and how long at
// the right, the session name and the folder as large as two lines each allow, and how many others
// wait.
// `roomy` (Agent's first view): standing wide, the words centred and larger (HUD-031).
void draw_agent_card(Canvas &canvas, const Rect &card, const Session &session, int64_t now, int mascot,
                     int name_scale, size_t others, bool roomy = false);

// A Sessions row: two lines, the agent (its name, or its mascot on the second view) and the state
// on the first, the session name and folder under them.
constexpr int kSessionRowHeight = 84;
// Where a row of the second view draws `harness`'s mascot; empty without one.
Rect row_mascot(const Rect &row, std::string_view harness);

// One session in `row`: its state's badge and its agent's name, or with `mascot` the agent's
// mascot where it has one, and the state, with how long at the right; the session name at the left
// and the folder at the right under them.
void session_row(Canvas &canvas, const Rect &row, const Session &session, int64_t now, GrayLevel ink,
                 bool mascot);

// Half of Agent's second view: `harness`'s mascot (its name without one), what `session` does and
// for how long beside it, and its name and folder under it; nothing without a session.
void agent_half_card(Canvas &canvas, const Rect &half, std::string_view harness, const Session *session,
                     int64_t now, bool mascots);

// --- quota, on the Quota page and in the Dashboard's agent blocks

// The scale of the Quota page's bar rows and of the Dashboard's.
constexpr int kQuotaScale = 3;
constexpr int kBlockScale = 2;

// The agent's name and, while its quota is not current, its status: "CODEX LOADING".
std::string quota_heading(const Quota &quota);
// A line per window, "5H 23% USED 2h13m" (the reset without "RESET IN"), or the spend line of an
// account billed without windows; none while the quota is not current.
std::vector<std::string> quota_lines(const Quota &quota, bool remaining, int64_t now);

// Agent `index` of `count`'s band on the Quota page's `body`.
Rect quota_band(const Rect &body, size_t index, size_t count);
// Where a band draws `agent`'s mascot: at its left, as tall as fits; empty without one.
Rect quota_mascot(const Rect &band, std::string_view agent);
// Where a band draws its bar rows: right of the mascot, or under the agent's name without one;
// taller for the pace's rows (HUD-054).
Rect quota_bars_area(const Rect &band, std::string_view agent, bool mascots,
                     QuotaStyle style = QuotaStyle::Bars);
// The spend's line for a row `width` wide at `scale`: "enterprise: SPEND 40.00 / 100.00 USD", or
// without the plan when that does not fit, rather than smaller (owner, 2026-12-06, HUD-054).
std::string spend_row_text(const Spend &spend, int scale, int width);
// The bar of row `index` of `area` at `scale`, between the window's name and its figures.
Rect window_bar(const Rect &area, int index, int scale, QuotaStyle style = QuotaStyle::Bars);
// The thin bar under window row `index`'s bar in the pace style: the part of the window gone.
Rect pace_bar(const Rect &area, int index, int scale);
// The rows of `quota` in `area`: "5H [bar] 23% 2h13m" per window, the spend line and its bar, or the
// status while it is not current. The pace style adds a thin bar of the time gone under each bar
// and the pace after it; the marker style marks the time gone on the bar and writes the pace in
// place of the reset once it is known (HUD-054).
void quota_bars(Canvas &canvas, const Rect &area, const Quota &quota, bool remaining, int64_t now,
                int scale, QuotaStyle style = QuotaStyle::Bars);
// One band of the Quota page: the mascot (or the agent's name), what the figures mean or the
// quota's status at the top right, and the bar rows.
void quota_agent(Canvas &canvas, const Rect &band, const Quota &quota, bool remaining, int64_t now,
                 bool mascots, QuotaStyle style = QuotaStyle::Bars);
// One cell of the burn graph (HUD-054): "CLAUDE 5H 23%" and the pace at the top; under it the
// window from its start to its reset across, 0 to 100 % up, an even burn dotted, the samples
// joined, the rest at the average rate dashed and each step marked.
void burn_graph(Canvas &canvas, const Rect &cell, const Quota &quota, int window,
                const std::vector<BurnPoint> &points, int64_t now);

// --- the clock and the weather, on their pages and in the Dashboard

// The time as large as fits `area` in drawn digits (digits.h), hours over minutes where `area` is
// tall enough for that to be larger; the date and the zone under it; all centred.
void clock_face(Canvas &canvas, const Rect &area, const std::vector<std::string> &lines);

// Where an analog face put its dial: the centre and the outer radius.
struct Dial {
    int cx = 0;
    int cy = 0;
    int r = 0;
};
// The analog face (HUD-022): a circle, twelve ticks (those at 12, 3, 6 and 9 longer), the centre,
// and the hour and minute hands at `time` (none without one); `date` under it as clock_face writes it.
Dial analog_face(Canvas &canvas, const Rect &area, const std::optional<CivilTime> &time, const std::string &date);
// The time and date at `time` on the face `view` chose: the dial for kAnalogView, else digits.
void time_face(Canvas &canvas, const Rect &area, const std::optional<WallTime> &time, int view);
// The weather symbol and the temperature side by side, centred in `area` at `y`; returns their
// height.
int weather_now(Canvas &canvas, const Rect &area, int y, int code, const std::string &temperature,
                int scale);
// The width and height weather_now takes at `scale`.
int weather_now_width(const std::string &temperature, int scale);
int weather_now_height(int scale);
// The Dashboard's weather: the symbol and temperature (no city), the word, the day's range, the
// wind and the room; or what to do without a city or forecast.
void weather_face(Canvas &canvas, const Rect &area, const Device &device, int64_t local_ms);

}  // namespace hud
