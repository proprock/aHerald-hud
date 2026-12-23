#include "render.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <string>
#include <vector>

#include "clock.h"
#include "blocks.h"
#include "dashboard.h"
#include "draw.h"
#include "font.h"
#include "mascot.h"
#include "sleep.h"
#include "station.h"
#include "text.h"
#include "weather.h"

namespace hud {

namespace {

// Room kept under the rows for "+N MORE".
constexpr int kFooter = 60;

// --- status bar: like the stock firmware, white, the link at the left and the battery at the right

constexpr int kIconWidth = 36;
constexpr int kIconHeight = 28;

// Three arcs over a dot, opening upwards, in the 36 x 28 box at (x, y).
void wifi_icon(Canvas &canvas, int x, int y)
{
    const int cx = x + kIconWidth / 2;
    const int cy = y + kIconHeight - 3;
    disc(canvas, cx, cy, 3);
    for (const int radius : {10, 17, 24}) {
        for (int dy = -radius - 2; dy <= 0; ++dy) {
            for (int dx = -radius - 2; dx <= radius + 2; ++dx) {
                const int d2 = dx * dx + dy * dy;
                const bool on_ring = d2 >= (radius - 1) * (radius - 1) && d2 <= (radius + 2) * (radius + 2);
                // Within 45 degrees either side of straight up.
                if (on_ring && -dy >= (dx < 0 ? -dx : dx)) canvas.draw_pixel(cx + dx, cy + dy);
            }
        }
    }
}

// The USB trident lying on its side: a plug end, two branches and an arrow, in the 36 x 28 box.
void usb_icon(Canvas &canvas, int x, int y)
{
    const int cy = y + kIconHeight / 2;
    disc(canvas, x + 4, cy, 4);
    stroke(canvas, x + 4, cy, x + 28, cy);
    for (int i = 0; i <= 6; ++i) canvas.draw_line(x + 28 + i, cy - 6 + i, x + 28 + i, cy + 6 - i);
    stroke(canvas, x + 10, cy, x + 16, cy - 8);
    stroke(canvas, x + 16, cy - 8, x + 22, cy - 8);
    disc(canvas, x + 24, cy - 8, 3);
    stroke(canvas, x + 15, cy, x + 21, cy + 8);
    stroke(canvas, x + 21, cy + 8, x + 25, cy + 8);
    fill(canvas, Rect{x + 24, cy + 5, 7, 7}, GrayLevel::Black);
}

// A lightning bolt in a 12 x 22 box.
void bolt_icon(Canvas &canvas, int x, int y)
{
    stroke(canvas, x + 9, y + 1, x + 3, y + 12);
    stroke(canvas, x + 3, y + 12, x + 9, y + 10);
    stroke(canvas, x + 9, y + 10, x + 3, y + 21);
}

// A plug 12 x 22: two prongs, the body, the cord (HUD-045: on the cable, not charging).
void plug_icon(Canvas &canvas, int x, int y)
{
    fill(canvas, Rect{x + 3, y, 2, 5}, GrayLevel::Black);
    fill(canvas, Rect{x + 7, y, 2, 5}, GrayLevel::Black);
    fill(canvas, Rect{x + 1, y + 5, 10, 8}, GrayLevel::Black);
    fill(canvas, Rect{x + 3, y + 13, 6, 3}, GrayLevel::Black);
    fill(canvas, Rect{x + 5, y + 16, 2, 6}, GrayLevel::Black);
}

// A battery 38 x 20 with a terminal on the right, filled to `percent` (none when unknown).
void battery_icon(Canvas &canvas, int x, int y, int percent)
{
    constexpr int kBody = 34;
    constexpr int kHeight = 20;
    canvas.draw_rect(x, y, kBody, kHeight);
    canvas.draw_rect(x + 1, y + 1, kBody - 2, kHeight - 2);
    fill(canvas, Rect{x + kBody, y + 6, 4, kHeight - 12}, GrayLevel::Black);
    if (percent > 0) {
        const int inner = kBody - 8;
        const int width = std::max(1, inner * std::min(percent, 100) / 100);
        fill(canvas, Rect{x + 4, y + 4, width, kHeight - 8}, GrayLevel::Black);
    }
}

#if AHUD_SWITCHES
// A debug build's switches (HUD-076): a square each, kMarkSize wide on a kMarkPitch, filled while
// on, its left half while half, an empty frame while off.
constexpr int kMarkSize = 12;  // about the time's digits (14 px)
constexpr int kMarkPitch = 16;
constexpr int kMarksWidth = kSwitchMarks * kMarkPitch - (kMarkPitch - kMarkSize);

void switch_marks_row(Canvas &canvas, int x, int middle, const Switches &switches)
{
    const int y = middle - kMarkSize / 2;
    for (const SwitchMark mark : switch_marks(switches)) {
        canvas.draw_rect(x, y, kMarkSize, kMarkSize);
        canvas.draw_rect(x + 1, y + 1, kMarkSize - 2, kMarkSize - 2);
        if (mark == SwitchMark::On) fill(canvas, Rect{x, y, kMarkSize, kMarkSize}, GrayLevel::Black);
        if (mark == SwitchMark::Half) fill(canvas, Rect{x, y, kMarkSize / 2, kMarkSize}, GrayLevel::Black);
        x += kMarkPitch;
    }
}
#endif

void status_bar(Canvas &canvas, const Rect &area, const HudState &state, Transport transport,
                int64_t local_ms, const Power &power, const Device &device)
{
    fill(canvas, Rect{area.x, area.y, area.w, kStatusBarHeight}, GrayLevel::White);
    fill(canvas, Rect{area.x, area.y + kStatusBarHeight - 2, area.w, 2}, GrayLevel::Black);
    constexpr int kScale = 2;
    const int middle = area.y + (kStatusBarHeight - 2) / 2;
    const int text_y = middle - kFontHeight * kScale / 2;

    // Left: the link, or STALE and its age once nothing arrived for stale_after: then no link is
    // live, whichever the data came over (HUD-029).
    int x = area.x + kMargin;
    const int icon_y = middle - kIconHeight / 2;
    const bool stale = state.freshness(local_ms) == Freshness::Stale;
    if (stale) {
        const std::string age = "STALE " + format_duration(state.silent_ms(local_ms) / 1000);
        text(canvas, x, text_y, age, kScale);
        x += text_width(age, kScale) + 12;
    } else if (transport == Transport::WiFi) {
        wifi_icon(canvas, x, icon_y);
        x += kIconWidth + 12;
    } else if (transport == Transport::Usb) {
        usb_icon(canvas, x, icon_y);
        x += kIconWidth + 12;
    } else {
        const std::string none = no_link_label(device.station, device.weather.problem);
        if (!none.empty()) {
            text(canvas, x, text_y, none, kScale);
            x += text_width(none, kScale) + 12;
        }
    }

    // Right: the charge, the battery before it, and on external power a bolt while it may charge,
    // a plug while eco charge holds it off (HUD-045).
    const std::string charge =
        power.percent >= 0 ? std::to_string(std::min(power.percent, 100)) + "%" : "--%";
    int right = area.x + area.w - kMargin - text_width(charge, kScale);
    text(canvas, right, text_y, charge, kScale);
    right -= 8 + 38;
    battery_icon(canvas, right, middle - 10, power.percent);
    if (power.external) {
        right -= 6 + 12;
        if (power.charging) bolt_icon(canvas, right, middle - 11);
        if (!power.charging) plug_icon(canvas, right, middle - 11);
    }

    // A debug build's switches against the battery's side of the room between the ends (HUD-076).
#if AHUD_SWITCHES
    if (device.debug_menu) {
        right -= 12 + kMarksWidth;
        switch_marks_row(canvas, right, middle, device.switches);
    }
#endif

    // Middle: the time, HH:MM, when it is known (HUD-015); falling asleep, SLEEPING SINCE and the
    // time instead (HUD-044), smaller when it does not fit between the ends. Centred on the bar
    // when it fits there, else in the room between them. In the weather station mode the
    // forecast's time instead, so the page needs no redraw each minute (HUD-087).
    const auto time = wall_time(state, device.clock, device.utc_offset, local_ms);
    if (!time && !device.asleep && !device.off && !device.station) return;
    std::optional<WallTime> fetched;
    if (device.station && device.weather.weather) {
        if (const auto utc = device.clock.utc(device.weather.fetched_ms)) fetched = WallTime{*utc, device.utc_offset};
    }
    const std::string label = device.off      ? off_label(time)
                              : device.asleep ? sleeping_label(time)
                              : device.station ? station_label(fetched)
                                              : clock_lines(time).front();
    const int room_left = x;
    const int room_right = right - 12;
    const int scale = fit(label, kScale, room_right - room_left);
    const int width = text_width(label, scale);
    int label_x = area.x + (area.w - width) / 2;
    if (label_x < room_left || label_x + width > room_right) label_x = room_left + (room_right - room_left - width) / 2;
    text(canvas, label_x, middle - kFontHeight * scale / 2, label, scale);
}

void footer_more(Canvas &canvas, const Rect &area, int y, size_t hidden, GrayLevel ink)
{
    if (hidden == 0) return;
    char line[32];
    std::snprintf(line, sizeof line, "+%u MORE", static_cast<unsigned>(hidden));
    text(canvas, area.x + kMargin, y, line, 3, ink);
}

// One row per session that has room (HUD-016: the name and folder on a second line; the second
// view draws mascots instead of the agents' names), then how many more there are.
void sessions(Canvas &canvas, const Rect &body, const Snapshot &snapshot, int64_t now, bool mascots)
{
    if (snapshot.sessions.empty() && snapshot.more == 0) {
        centered(canvas, body, body.y + body.h / 2 - 20, "NO SESSIONS", 5);
        return;
    }
    const size_t rows = static_cast<size_t>(std::max(0, (body.h - kFooter) / kSessionRowHeight));
    const size_t shown = std::min(snapshot.sessions.size(), rows);
    for (size_t i = 0; i < shown; ++i) {
        const Rect row{body.x, body.y + static_cast<int>(i) * kSessionRowHeight, body.w, kSessionRowHeight};
        session_row(canvas, row, snapshot.sessions[i], now, GrayLevel::Black, mascots);
        canvas.draw_line(row.x + kMargin, row.y + row.h - 1, row.x + row.w - kMargin, row.y + row.h - 1);
    }
    footer_more(canvas, body, body.y + static_cast<int>(rows) * kSessionRowHeight + 20,
                snapshot.sessions.size() - shown + snapshot.more, GrayLevel::Black);
}

// Like every other page, black on white. The first waiting session (the agent, unless its mascot
// stands for it, and WAITS at the left, how long at the right; its name; its folder) and how many
// others wait. Standing wide: the title near the top, the words at the middle of the room under it,
// the mascot (with mascots on) beside them. Standing tall: the mascot, the title and the words one
// above the other at the middle of the page.
void needs_you(Canvas &canvas, const Rect &body, const Snapshot &snapshot, int64_t now, bool mascots)
{
    constexpr int kGap = 16;
    constexpr int kTitleScale = 8;
    const Session *first = nullptr;
    size_t waiting = 0;
    for (const Session &session : snapshot.sessions) {
        if (!covers(session)) continue;
        if (first == nullptr) first = &session;
        ++waiting;
    }
    const int title_h = kFontHeight * kTitleScale;
    if (first == nullptr) {
        centered(canvas, body, body.y + 56, "NEEDS YOU", kTitleScale);
        return;
    }
    const bool wide = body.w > body.h;
    const int room_h = body.h - 56 - title_h - 2 * kMargin;
    const Mascot mascot =
        mascots ? mascot_for(first->harness, wide ? std::min(room_h, 200)
                                                    : std::min(body.w - 4 * kMargin, body.h * 2 / 5))
                : Mascot{};
    int x = body.x + 2 * kMargin;
    int width = body.w - 4 * kMargin;
    if (mascot && wide) {
        x += mascot.size + 2 * kMargin;
        width -= mascot.size + 2 * kMargin;
    }
    const auto [status, since] = session_status(*first, now, !mascot);
    const int status_scale = fit(status + "  " + since, 5, width);
    struct Line {
        std::string value;
        int scale;
    };
    std::vector<Line> lines;
    for (const std::string *label : {&first->name, &first->folder}) {
        if (label->empty()) continue;
        const Fitted fitted = fit_lines(ascii_fold(*label, 80), 4, 2, width, 2);
        for (const std::string &line : fitted.lines) lines.push_back({line, fitted.scale});
    }
    if (waiting > 1) lines.push_back({"+" + std::to_string(waiting - 1) + " MORE WAITING", 3});
    int height = kFontHeight * status_scale;
    for (const Line &line : lines) height += kGap + kFontHeight * line.scale;
    int y = 0;
    if (wide) {
        const int title_y = body.y + 56;
        centered(canvas, body, title_y, "NEEDS YOU", kTitleScale);
        const Rect room{body.x, title_y + title_h + kMargin, body.w, body.y + body.h - kMargin - title_y - title_h - kMargin};
        y = room.y + std::max(0, (room.h - height) / 2);
        if (mascot) draw_mascot(canvas, body.x + 2 * kMargin, room.y + std::max(0, (room.h - mascot.size) / 2), mascot);
    } else {
        // The mascot, the title, then the words, the whole at the middle of the page.
        const int above = mascot ? mascot.size + 2 * kGap : 0;
        const int total = above + title_h + 3 * kGap + height;
        int top = body.y + std::max(kMargin, (body.h - total) / 2);
        if (mascot) draw_mascot(canvas, body.x + (body.w - mascot.size) / 2, top, mascot);
        top += above;
        centered(canvas, body, top, "NEEDS YOU", kTitleScale);
        y = top + title_h + 3 * kGap;
    }
    text(canvas, x, y, status, status_scale);
    text(canvas, x + width - text_width(since, status_scale), y, since, status_scale);
    y += kFontHeight * status_scale;
    for (const Line &line : lines) {
        y += kGap;
        text(canvas, x, y, line.value, fit(line.value, line.scale, width));
        y += kFontHeight * line.scale;
    }
}

// A band per agent with its mascot and its bar rows, or (second view) each agent's heading and
// lines written large (HUD-016).
// The burn graph (HUD-054): a cell per agent and window, the agents in rows and their windows side
// by side standing wide, all four in a column standing tall; an agent without windows writes its
// lines across its row.
void burn_graphs(Canvas &canvas, const Rect &body, const Snapshot &snapshot, const BurnLog &burn, int64_t now)
{
    const int agents = static_cast<int>(std::min<size_t>(snapshot.usage.size(), 2));
    const bool wide = body.w >= body.h;
    const int rows = wide ? agents : 2 * agents;
    const int row_h = body.h / std::max(1, rows);
    for (int a = 0; a < agents; ++a) {
        const Quota &q = snapshot.usage[static_cast<size_t>(a)];
        for (int window = 0; window < 2; ++window) {
            const int row = wide ? a : 2 * a + window;
            const int col_w = wide ? body.w / 2 : body.w;
            const Rect cell{body.x + (wide ? window * col_w : 0) + 2 * kMargin, body.y + row * row_h + kMargin,
                            col_w - 4 * kMargin, row_h - 2 * kMargin};
            const bool windows = q.five_hour.present || q.seven_day.present;
            if (!windows) {
                if (window == 1) continue;
                int y = cell.y;
                std::vector<std::string> lines = quota_lines(q, snapshot.show_remaining, now);
                lines.insert(lines.begin(), quota_heading(q));
                for (const std::string &line : lines) {
                    if (y + kFontHeight * 3 > cell.y + cell.h) break;
                    text(canvas, cell.x, y, line, fit(line, 3, body.w - 4 * kMargin));
                    y += kFontHeight * 3 + 12;
                }
                continue;
            }
            burn_graph(canvas, cell, q, window, burn.points(q.agent, window), now);
        }
        if (a + 1 < agents) {
            const int y = body.y + (wide ? a + 1 : 2 * (a + 1)) * row_h;
            canvas.draw_line(body.x + kMargin, y, body.x + body.w - kMargin, y);
        }
    }
}

void quota(Canvas &canvas, const Rect &body, const Snapshot &snapshot, const BurnLog &burn, int64_t now,
           bool mascots, int view)
{
    if (snapshot.usage.empty()) {
        centered(canvas, body, body.y + body.h / 2 - 20, "NO QUOTA YET", 5);
        return;
    }
    const QuotaStyle style = quota_style(view);
    if (style == QuotaStyle::Graph) {
        burn_graphs(canvas, body, snapshot, burn, now);
        return;
    }
    if (style == QuotaStyle::Lines) {
        int y = body.y + 2 * kMargin;
        for (const Quota &q : snapshot.usage) {
            if (y + kFontHeight * 5 > body.y + body.h) break;
            const std::string heading = quota_heading(q);
            text(canvas, body.x + 2 * kMargin, y, heading, fit(heading, 5, body.w - 4 * kMargin));
            y += kFontHeight * 5 + 24;
            for (const std::string &line : quota_lines(q, snapshot.show_remaining, now)) {
                if (y + kFontHeight * 4 > body.y + body.h) break;
                text(canvas, body.x + 2 * kMargin, y, line, fit(line, 4, body.w - 4 * kMargin));
                y += kFontHeight * 4 + 20;
            }
            y += 20;
        }
        return;
    }
    const size_t count = std::min<size_t>(snapshot.usage.size(), 2);
    for (size_t i = 0; i < count; ++i) {
        const Rect band = quota_band(body, i, count);
        quota_agent(canvas, band, snapshot.usage[i], snapshot.show_remaining, now, mascots, style);
        if (i + 1 < count) {
            canvas.draw_line(band.x + kMargin, band.y + band.h - 1, band.x + band.w - kMargin,
                             band.y + band.h - 1);
        }
    }
}

// A title with an explanation under it, a third of the way down `body`.
void notice(Canvas &canvas, const Rect &body, const char *title, int scale,
            const std::vector<std::string> &lines)
{
    int y = body.y + body.h * 3 / 10;
    centered(canvas, body, y, title, scale);
    y += kFontHeight * scale + 40;
    for (const std::string &line : lines) y = paragraph(canvas, body, y, line, 2) + 8;
}

// The first session (waiting ones come first) in its agent card: the mascot and the agent's name,
// the state and how long, its name and folder, and how many others wait; the second view halves the
// page between Claude's and Codex's first sessions, without the agents' names (HUD-016, HUD-030).
void agent(Canvas &canvas, const Rect &area, const Rect &body, const Snapshot &snapshot, int64_t now,
           bool mascots, int view, const std::vector<std::string> &harnesses)
{
    if (snapshot.sessions.empty()) {
        centered(canvas, body, body.y + body.h / 2 - 20, "NO SESSIONS", 5);
        if (snapshot.more > 0) {
            centered(canvas, body, body.y + body.h / 2 + 40,
                     "+" + std::to_string(snapshot.more) + " NOT SENT", 3);
        }
        return;
    }
    if (view == 1) {
        // The chosen harnesses' first sessions in list order, one taking the page (HUD-081).
        if (harnesses.size() < 2) {
            const std::string harness = harnesses.empty() ? std::string() : harnesses.front();
            agent_half_card(canvas, body, harness, first_session(snapshot, harness), now, mascots);
            return;
        }
        const Rect first = agent_half(area, 0);
        const Rect second = agent_half(area, 1);
        agent_half_card(canvas, first, harnesses[0], first_session(snapshot, harnesses[0]), now, mascots);
        agent_half_card(canvas, second, harnesses[1], first_session(snapshot, harnesses[1]), now, mascots);
        if (second.x > first.x) {
            const int x = (first.x + first.w + second.x) / 2;
            canvas.draw_line(x, first.y + kMargin, x, first.y + first.h - kMargin);
        } else {
            const int y = (first.y + first.h + second.y) / 2;
            canvas.draw_line(first.x + kMargin, y, first.x + first.w - kMargin, y);
        }
        return;
    }
    const Session &first = snapshot.sessions.front();
    const Rect spot = mascots ? agent_mascot(area, first.harness, view) : Rect{};
    size_t others = 0;
    for (size_t i = 1; i < snapshot.sessions.size(); ++i) {
        others += snapshot.sessions[i].state == State::NeedsYou;
    }
    draw_agent_card(canvas, body, first, now, spot.w, 6, others, true);
}

// --- Home, the launcher (HUD-012): 48 x 48 icons drawn in `ink` -------------------------------

void icon_agent(Canvas &canvas, int x, int y, GrayLevel ink)
{
    for (int k = 0; k < 3; ++k) canvas.draw_rect(x + 6 + k, y + 14 + k, 36 - 2 * k, 30 - 2 * k, ink);
    disc(canvas, x + 17, y + 27, 4, ink);
    disc(canvas, x + 31, y + 27, 4, ink);
    stroke(canvas, x + 18, y + 37, x + 30, y + 37, ink);
    stroke(canvas, x + 24, y + 4, x + 24, y + 13, ink);
    disc(canvas, x + 24, y + 4, 4, ink);
}

void icon_dashboard(Canvas &canvas, int x, int y, GrayLevel ink)
{
    fill(canvas, Rect{x + 4, y + 4, 18, 18}, ink);
    fill(canvas, Rect{x + 26, y + 4, 18, 18}, ink);
    fill(canvas, Rect{x + 4, y + 26, 18, 18}, ink);
    for (int k = 0; k < 3; ++k) canvas.draw_rect(x + 26 + k, y + 26 + k, 18 - 2 * k, 18 - 2 * k, ink);
}

void icon_sessions(Canvas &canvas, int x, int y, GrayLevel ink)
{
    for (int row = 0; row < 3; ++row) {
        const int top = y + 6 + row * 14;
        fill(canvas, Rect{x + 4, top, 8, 8}, ink);
        fill(canvas, Rect{x + 18, top + 2, 26, 4}, ink);
    }
}

void icon_quota(Canvas &canvas, int x, int y, GrayLevel ink)
{
    fill(canvas, Rect{x + 6, y + 30, 9, 14}, ink);
    fill(canvas, Rect{x + 20, y + 18, 9, 26}, ink);
    fill(canvas, Rect{x + 34, y + 4, 9, 40}, ink);
}

void icon_clock(Canvas &canvas, int x, int y, GrayLevel ink)
{
    ring(canvas, x + 24, y + 24, 21, 17, ink);
    stroke(canvas, x + 24, y + 24, x + 24, y + 11, ink);
    stroke(canvas, x + 24, y + 24, x + 33, y + 29, ink);
}

void icon_weather(Canvas &canvas, int x, int y, GrayLevel ink)
{
    ring(canvas, x + 30, y + 16, 9, 6, ink);
    for (const int k : {0, 1, 2, 3}) {
        const int dx[] = {0, 14, 0, -14};
        const int dy[] = {-14, 0, 14, 0};
        disc(canvas, x + 30 + dx[k], y + 16 + dy[k], 2, ink);
    }
    disc(canvas, x + 14, y + 34, 9, ink);
    disc(canvas, x + 26, y + 30, 11, ink);
    fill(canvas, Rect{x + 6, y + 34, 34, 10}, ink);
}

void icon_about(Canvas &canvas, int x, int y, GrayLevel ink)
{
    ring(canvas, x + 24, y + 24, 21, 17, ink);
    disc(canvas, x + 24, y + 13, 3, ink);
    fill(canvas, Rect{x + 21, y + 20, 6, 17}, ink);
}

void icon_settings(Canvas &canvas, int x, int y, GrayLevel ink)
{
    ring(canvas, x + 24, y + 24, 15, 7, ink);
    const int teeth[][2] = {{0, -19}, {0, 19}, {-19, 0}, {19, 0}, {-13, -13}, {13, -13}, {-13, 13}, {13, 13}};
    for (const auto &tooth : teeth) disc(canvas, x + 24 + tooth[0], y + 24 + tooth[1], 4, ink);
}

const char *tile_name(Page page)
{
    switch (page) {
    case Page::Agent: return "AGENT";
    case Page::Dashboard: return "DASHBOARD";
    case Page::Sessions: return "SESSIONS";
    case Page::Quota: return "USAGE";  // as Claude Code's /usage
    case Page::Clock: return "CLOCK";
    case Page::Weather: return "WEATHER";
    case Page::Settings: return "SETTINGS";
    case Page::About: return "ABOUT";
    case Page::Home: break;
    }
    return "";
}

void tile_icon(Canvas &canvas, Page page, int x, int y, GrayLevel ink)
{
    switch (page) {
    case Page::Agent: icon_agent(canvas, x, y, ink); break;
    case Page::Dashboard: icon_dashboard(canvas, x, y, ink); break;
    case Page::Sessions: icon_sessions(canvas, x, y, ink); break;
    case Page::Quota: icon_quota(canvas, x, y, ink); break;
    case Page::Clock: icon_clock(canvas, x, y, ink); break;
    case Page::Weather: icon_weather(canvas, x, y, ink); break;
    case Page::Settings: icon_settings(canvas, x, y, ink); break;
    case Page::About: icon_about(canvas, x, y, ink); break;
    case Page::Home: break;
    }
}

int across(const Rect &area) { return area.w > area.h ? 4 : 2; }

constexpr int kTileGap = 12;

// What is wrong, in one line for Settings; empty when nothing is.
const char *problem_line(const HudState &state)
{
    switch (state.problem()) {
    case Problem::UpdateFirmware: return "UPDATE FIRMWARE: aHerald speaks a newer protocol";
    case Problem::Reprovision: return "TOKEN REFUSED: run aherald --hud-provision over USB";
    case Problem::None: break;
    }
    return state.snapshot() == nullptr ? "NO DATA YET: waiting for aHerald" : "";
}

// Settings after pocketplay's settings screen (HUD-036), below the status bar and without a title:
// a framed row each, the name at the left and the value at the right, the selected item dark; what
// is wrong below the items. The lines about the links moved to About (HUD-048).
// A framed button with its label centred, dark when `line` is selected ("> ").
void setting_button(Canvas &canvas, const Rect &button, const std::string &line)
{
    const bool selected = line.rfind("> ", 0) == 0;
    const GrayLevel ink = selected ? GrayLevel::White : GrayLevel::Black;
    const std::string label = line.substr(2);
    fill(canvas, button, GrayLevel::Black);
    if (!selected) fill(canvas, Rect{button.x + 2, button.y + 2, button.w - 4, button.h - 4}, GrayLevel::White);
    const int scale = fit(label, 3, button.w - 24);
    text(canvas, button.x + (button.w - text_width(label, scale)) / 2, button.y + (button.h - kFontHeight * scale) / 2,
         label, scale, ink);
}

// A framed row, "NAME: VALUE" as the name at the left and the value at the right, dark when
// selected ("> ").
void setting_row(Canvas &canvas, const Rect &row, const std::string &entry)
{
    const bool selected = entry.rfind("> ", 0) == 0;
    const GrayLevel ink = selected ? GrayLevel::White : GrayLevel::Black;
    const std::string line = entry.substr(2);
    const size_t colon = line.find(": ");
    const std::string name = line.substr(0, colon);
    const std::string value = colon == std::string::npos ? "" : line.substr(colon + 2);
    fill(canvas, row, GrayLevel::Black);
    if (!selected) fill(canvas, Rect{row.x + 2, row.y + 2, row.w - 4, row.h - 4}, GrayLevel::White);
    // The name takes two thirds of the row, or what a short value leaves (HUD-087: WEATHER STATION
    // in a half-width row lying wide).
    const int name_scale = fit(name, 3, std::max(row.w * 2 / 3, row.w - 36 - text_width(value, 3)));
    text(canvas, row.x + 12, row.y + (row.h - kFontHeight * name_scale) / 2, name, name_scale, ink);
    const int room = row.w - 36 - text_width(name, name_scale);
    const int value_scale = std::max(fit(value, 3, room), 2);
    const std::string shown = value.substr(0, static_cast<size_t>(chars_in(room, value_scale)));
    text(canvas, row.x + row.w - 12 - text_width(shown, value_scale), row.y + (row.h - kFontHeight * value_scale) / 2,
         shown, value_scale, ink);
}

void settings_page(Canvas &canvas, const Rect &area, const HudState &state,
                   const std::vector<std::string> &lines, bool problems = true, int rows = kSettingRows)
{
    int bottom = area.y + kStatusBarHeight;
    // SLEEP and POWER OFF, DEBUG in a debug build (HUD-065); BACK alone on the DEBUG screen.
    const int buttons = std::max(1, static_cast<int>(lines.size()) - rows);
    for (size_t i = 0; i < lines.size(); ++i) {
        if (static_cast<int>(i) >= rows) {
            // SLEEP and POWER OFF (HUD-049): a framed button each, the label centred.
            setting_button(canvas, settings_button(area, static_cast<int>(i) - rows, buttons), lines[i]);
            continue;
        }
        const Rect row = settings_row(area, static_cast<int>(i), rows);
        setting_row(canvas, row, lines[i]);
        bottom = std::max(bottom, row.y + row.h);
    }
    const std::string problem = problems ? problem_line(state) : std::string();
    if (!problem.empty()) {
        const int y = bottom + 12;
        const Rect box{area.x + kMargin, y, area.w - 2 * kMargin, 0};
        const int end = paragraph(canvas, Rect{box.x, y + 8, box.w, 0}, y + 8, problem, 2);
        canvas.draw_rect(box.x, y, box.w, end - y + 4);
        canvas.draw_rect(box.x + 1, y + 1, box.w - 2, end - y + 2);
    }
}

// The AGENTS screen (HUD-080): EVENTS over the harnesses' rows and USAGE over the usage agents'
// rows, BACK below; after a refused third, the warning above BACK.
void agents_page(Canvas &canvas, const Rect &area, const std::vector<std::string> &lines, bool refused)
{
    const int harnesses = static_cast<int>(kHarnesses.size());
    const int usage = static_cast<int>(lines.size()) - 1 - harnesses;
    for (const int first : {0, harnesses}) {
        const Rect row = agent_row(area, first, usage);
        text(canvas, row.x + 4, row.y - kFontHeight * 3 - 8, first == 0 ? "EVENTS" : "USAGE", 3);
    }
    for (int i = 0; i + 1 < static_cast<int>(lines.size()); ++i)
        setting_row(canvas, agent_row(area, i, usage), lines[static_cast<size_t>(i)]);
    const Rect back = settings_button(area, 0, 1);
    setting_button(canvas, back, lines.back());
    if (refused) centered(canvas, area, back.y - kFontHeight * 2 - 12, "2 AT MOST: TURN ONE OFF FIRST", 2);
}

}  // namespace

Rect home_tile(const Rect &area, int index)
{
    const int columns = across(area);
    const int rows = (kTileCount + columns - 1) / columns;
    const Rect body{area.x, area.y + kStatusBarHeight, area.w, area.h - kStatusBarHeight};
    const int w = (body.w - (columns + 1) * kTileGap) / columns;
    const int h = (body.h - (rows + 1) * kTileGap) / rows;
    return Rect{body.x + kTileGap + (index % columns) * (w + kTileGap),
                body.y + kTileGap + (index / columns) * (h + kTileGap), w, h};
}

namespace {

constexpr int kKeyGap = 8;
// Above the listed cities: the title.
constexpr int kListTop = 70;

bool contains(const Rect &r, int x, int y) { return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h; }

}  // namespace

Rect city_row(const Rect &area, int i)
{
    const int top = area.y + kStatusBarHeight + kListTop;
    const int height = (area.y + area.h - top - kFontHeight * 2 - 2 * kMargin) / kCitiesListed;
    return Rect{area.x + kMargin, top + i * height, area.w - 2 * kMargin, height - kKeyGap};
}

namespace {

// Rows on the Wi-Fi screen: the networks, a gap, and the row of buttons.
constexpr int kWifiRows = static_cast<int>(kMaxListed) + kListExtra;
// Above the keys: the network, the password typed and the hint.
constexpr int kKeysTop = 150;
// A row of ten letters is twenty half keys wide.
constexpr int kHalfKeys = 20;

// The rows of the result under a join: the last ones of the screen.
Rect result_row(const Rect &area, int i) { return wifi_row(area, kWifiRows - kFailedEntries + i); }

}  // namespace

Rect settings_row(const Rect &area, int i, int rows)
{
    // The items from the top; the lines about the links are on About (HUD-048). Lying wide, the
    // first half of them in the left column and the rest in the right (HUD-086).
    constexpr int kRow = kFontHeight * 3 + 26;
    const int top = area.y + kStatusBarHeight + 12;
    if (area.w > area.h) {
        const int half = (rows + 1) / 2;
        const int w = (area.w - 3 * kMargin) / 2;
        const bool second = i >= half;
        return Rect{area.x + kMargin + (second ? w + kMargin : 0), top + (second ? i - half : i) * kRow, w, kRow - 6};
    }
    return Rect{area.x + kMargin, top + i * kRow, area.w - 2 * kMargin, kRow - 6};
}

Rect settings_button(const Rect &area, int i, int count)
{
    // As tall as a row, side by side at the bottom of the page.
    const int h = settings_row(area, 0).h;
    const int w = (area.w - (count + 1) * kMargin) / count;
    return Rect{area.x + kMargin + i * (w + kMargin), area.y + area.h - kMargin - h, w, h};
}

Rect agent_row(const Rect &area, int entry, int usage)
{
    const int harnesses = static_cast<int>(kHarnesses.size());
    const bool wide = area.w > area.h;
    const int heading = kFontHeight * 3 + 14;
    const int top = area.y + kStatusBarHeight + 12;
    // Above BACK: room for the warning.
    const int limit = settings_button(area, 0, 1).y - kFontHeight * 2 - 20;
    const int rows = wide ? std::max(harnesses, usage) : harnesses + usage;
    const int headings = wide ? 1 : 2;
    const int pitch = std::min(kFontHeight * 3 + 26, (limit - top - headings * heading) / std::max(rows, 1));
    const bool second = entry >= harnesses;
    const int index = second ? entry - harnesses : entry;
    if (wide) {
        const int w = (area.w - 3 * kMargin) / 2;
        return Rect{area.x + kMargin + (second ? w + kMargin : 0), top + heading + index * pitch, w, pitch - 6};
    }
    const int y = top + heading + (second ? harnesses * pitch + heading : 0) + index * pitch;
    return Rect{area.x + kMargin, y, area.w - 2 * kMargin, pitch - 6};
}

Rect wifi_row(const Rect &area, int i)
{
    const int top = area.y + kStatusBarHeight + kListTop;
    const int height = (area.y + area.h - kMargin - top) / kWifiRows;
    return Rect{area.x + kMargin, top + i * height, area.w - 2 * kMargin, height - 6};
}

Rect wifi_button(const Rect &area, int i)
{
    const Rect last = wifi_row(area, kWifiRows - 1);
    const int width = (last.w - kMargin) / 2;
    return Rect{last.x + i * (width + kMargin), last.y, width, last.h};
}

namespace {

// BACK at the left of a keyboard screen's field and CLEAR at its right, each as wide as its word.
constexpr const char *kKeyboardButtons[2] = {"CLEAR", "BACK"};
int keyboard_button_width(int i) { return text_width(kKeyboardButtons[i], 2) + 24; }

// The field of a keyboard screen, between BACK and CLEAR: under the title, above the hint and the
// keys.
Rect keyboard_field(const Rect &area)
{
    const int top = area.y + kStatusBarHeight + 40;
    const int height = kFontHeight * 4 + 16;
    const int left = area.x + kMargin + keyboard_button_width(1) + kKeyGap;
    const int right = area.x + area.w - kMargin - keyboard_button_width(0) - kKeyGap;
    return Rect{left, top, right - left, height};
}

}  // namespace

Rect keyboard_button(const Rect &area, int i)
{
    const Rect field = keyboard_field(area);
    const int width = keyboard_button_width(i);
    const int left = i == 0 ? field.x + field.w + kKeyGap : field.x - kKeyGap - width;
    return Rect{left, field.y, width, field.h};
}

Rect keyboard_key(const Rect &area, const Keyboard &keyboard, int i)
{
    const std::vector<Key> keys = keyboard_keys(keyboard);
    if (i < 0 || i >= static_cast<int>(keys.size())) return Rect{};
    const Key &key = keys[static_cast<size_t>(i)];
    // Where the key starts in its row and how wide the row is, in half keys; a short row is centred.
    int start = 0;
    int row = 0;
    for (int j = 0; j < static_cast<int>(keys.size()); ++j) {
        if (keys[static_cast<size_t>(j)].row != key.row) continue;
        if (j < i) start += keys[static_cast<size_t>(j)].width;
        row += keys[static_cast<size_t>(j)].width;
    }
    const int top = area.y + kStatusBarHeight + kKeysTop;
    const int height = (area.y + area.h - kMargin - top) / 5;
    const int inner = area.w - 2 * kMargin;
    const int left = area.x + kMargin + (kHalfKeys - row) * inner / kHalfKeys / 2;
    return Rect{left + start * inner / kHalfKeys + 3, top + key.row * height + 3,
                key.width * inner / kHalfKeys - 6, height - 6};
}

namespace {

// The key or CLEAR hit on a keyboard screen; -1 for none.
int keyboard_target(const Keyboard &keyboard, const Rect &area, int x, int y)
{
    const int keys = clear_index(keyboard);
    for (int i = 0; i < keys; ++i) {
        if (contains(keyboard_key(area, keyboard, i), x, y)) return i;
    }
    for (int i = 0; i < 2; ++i) {
        if (contains(keyboard_button(area, i), x, y)) return keys + i;
    }
    return -1;
}

}  // namespace

int tap_target(const View &view, const Rect &area, int x, int y)
{
    if (view.page == Page::Home && !view.takeover) return home_tile_at(area, x, y);
    if (view.page == Page::Settings && view.agents && !view.takeover) {
        const int back = view.agent_entries - 1;
        const int usage = back - static_cast<int>(kHarnesses.size());
        for (int i = 0; i < back; ++i) {
            if (contains(agent_row(area, i, usage), x, y)) return i;
        }
        return contains(settings_button(area, 0, 1), x, y) ? back : -1;
    }
    if (view.page == Page::Settings && view.wifi == WifiStep::Off && !view.city && !view.takeover) {
        const int rows = view.debug_screen ? kSwitchBack : kSettingRows;
        for (int i = 0; i < rows; ++i) {
            if (contains(settings_row(area, i, rows), x, y)) return i;
        }
        // A button takes taps within its border (HUD-070). The DEBUG screen has BACK alone; a debug
        // build's Settings DEBUG too (HUD-065).
        const int buttons = view.debug_screen ? 1 : view.debug_menu ? 3 : 2;
        for (int i = 0; i < buttons; ++i) {
            if (contains(settings_button(area, i, buttons), x, y))
                return view.debug_screen ? kSwitchBack : kSleepItem + i;
        }
        return -1;
    }
    if (view.wifi != WifiStep::Off && !view.takeover) {
        if (view.wifi == WifiStep::Keys) {
            return keyboard_target(view.keyboard, area, x, y);
        } else if (view.wifi == WifiStep::List) {
            const int listed = static_cast<int>(view.heard.size());
            for (int i = 0; i < listed; ++i) {
                if (contains(wifi_row(area, i), x, y)) return i;
            }
            for (int i = 0; i < kListExtra; ++i) {
                if (contains(wifi_button(area, i), x, y)) return listed + i;
            }
        } else if (view.wifi == WifiStep::Result) {
            for (int i = 0; i < (view.joined ? 1 : kFailedEntries); ++i) {
                if (contains(result_row(area, i), x, y)) return i;
            }
        }
        return -1;
    }
    if (!view.city || view.takeover) return -1;
    if (!view.listing) return keyboard_target(view.keyboard, area, x, y);
    for (int i = 0; i < kCitiesListed; ++i) {
        if (contains(city_row(area, i), x, y)) return i;
    }
    return -1;
}

int home_tile_at(const Rect &area, int x, int y)
{
    for (int i = 0; i < kTileCount; ++i) {
        const Rect t = home_tile(area, i);
        if (x >= t.x && x < t.x + t.w && y >= t.y && y < t.y + t.h) return i;
    }
    return -1;
}

std::vector<std::string> home_hints(const HudState &state, Transport transport, const Device &device,
                                    int64_t local_ms)
{
    std::vector<std::string> hints(kTileCount);
    // Each hint goes to its page's tile, wherever the order puts it.
    const auto hint = [&](Page page) -> std::string & {
        for (int i = 0; i < kTileCount; ++i) {
            if (kTiles[i] == page) return hints[static_cast<size_t>(i)];
        }
        return hints[0];
    };
    const bool live = state.freshness(local_ms) != Freshness::Stale;  // HUD-029
    const std::string none = no_link_label(device.station, device.weather.problem);
    hint(Page::Settings) = !live                          ? none
                            : transport == Transport::Usb  ? "USB"
                            : transport == Transport::WiFi ? "WI-FI"
                                                           : none;
    hint(Page::About) = about_hint(device.firmware);
    // The time and the weather now, from the device's own clock and forecast (HUD-026); no time in
    // the weather station mode, where only Clock is redrawn each minute (HUD-087).
    if (const auto time = wall_time(state, device.clock, device.utc_offset, local_ms); time && !device.station)
        hint(Page::Clock) = clock_lines(time).front();
    if (device.weather.city && device.weather.weather)
        hint(Page::Weather) = format_temperature(device.weather.weather->temperature) + " " +
                              weather_word(device.weather.weather->code);
    const Snapshot *snapshot = state.snapshot();
    if (snapshot == nullptr) return hints;
    // Agent's and Usage's hints follow the agents chosen; the counts are of every session, as the
    // Sessions page lists them all (the owner, 2026-12-10, HUD-081).
    const Snapshot shown = shown_snapshot(*snapshot, device.agents);
    if (!shown.sessions.empty()) {
        const Session &first = shown.sessions.front();
        hint(Page::Agent) = upper(ascii_fold(first.harness, 8)) + " " + state_word(first.state);
    }
    const size_t total = snapshot->sessions.size() + snapshot->more;
    hint(Page::Dashboard) = std::to_string(total) + (total == 1 ? " SESSION" : " SESSIONS");
    const auto waiting = std::count_if(snapshot->sessions.begin(), snapshot->sessions.end(),
                                       [](const Session &s) { return s.state == State::NeedsYou; });
    hint(Page::Sessions) = std::to_string(waiting) + " WAITS";
    if (!shown.usage.empty()) {
        const Quota &q = shown.usage.front();
        std::string text = upper(ascii_fold(q.agent, 8)) + " ";
        const Window &window = q.five_hour.present ? q.five_hour : q.seven_day;
        if (window.present) {
            const bool left = snapshot->show_remaining;
            text += std::to_string(left ? 100 - window.used : window.used) + (left ? "% LEFT" : "% USED");
        } else if (!q.status.empty()) {
            text += upper(ascii_fold(q.status, 12));
        } else if (q.spend.present && q.spend.has_percent) {
            text += format_percent(q.spend.percent) + "%";
        }
        hint(Page::Quota) = text;
    }
    return hints;
}

Rect agent_mascot(const Rect &area, std::string_view harness, int view)
{
    const int size = view == 1 ? area.h / 4 : area.h / 2;
    const Mascot mascot = mascot_for(harness, size);
    if (!mascot) return {};
    const Rect body{area.x, area.y + kStatusBarHeight, area.w, area.h - kStatusBarHeight};
    return agent_card(body, mascot.size, 6).mascot;
}

namespace {

// The About tile's mark while something is wrong (HUD-023): a black disc with a white '!' at the
// tile's top right; the About page says what.
void problem_mark(Canvas &canvas, const Rect &tile)
{
    const int cx = tile.x + tile.w - 44;
    const int cy = tile.y + 34;
    disc(canvas, cx, cy, 22, GrayLevel::Black);
    fill(canvas, Rect{cx - 3, cy - 14, 6, 18}, GrayLevel::White);
    fill(canvas, Rect{cx - 3, cy + 8, 6, 6}, GrayLevel::White);
}

void home(Canvas &canvas, const Rect &area, const HudState &state, Transport transport, int selected,
          const Device &device, int64_t local_ms)
{
    constexpr int char_width = kFontWidth + kFontSpacing;
    const std::vector<std::string> hints = home_hints(state, transport, device, local_ms);
    const bool problem = !std::string(problem_line(state)).empty();
    for (int i = 0; i < kTileCount; ++i) {
        const Rect t = home_tile(area, i);
        const GrayLevel ink = GrayLevel::Black;
        for (int k = 0; k < 3; ++k) canvas.draw_rect(t.x + k, t.y + k, t.w - 2 * k, t.h - 2 * k);
        // The selected tile: a bar five times the frame's width down its right side (HUD-015).
        if (i == selected) fill(canvas, Rect{t.x + t.w - 15, t.y, 15, t.h}, GrayLevel::Black);
        constexpr int kPad = 10;
        tile_icon(canvas, kTiles[i], t.x + kPad + 4, t.y + kPad + 4, ink);
        if (kTiles[i] == Page::About && problem) problem_mark(canvas, t);
        const int room = t.w - 2 * kPad;
        // The name, then the hint under it on up to two lines (room for two is always kept, so the
        // names line up).
        const std::string &hint = hints[static_cast<size_t>(i)];
        const std::vector<std::string> lines =
            hint.empty() ? std::vector<std::string>{} : lines_of(hint, room / (char_width * 2));
        constexpr int kHintLine = kFontHeight * 2 + 6;
        const std::string name = tile_name(kTiles[i]);
        const int name_scale = fit(name, 3, room);
        int y = t.y + t.h - kPad - 2 * kHintLine - 6 - kFontHeight * name_scale;
        text(canvas, t.x + kPad, y, name, name_scale, ink);
        y += kFontHeight * name_scale + 12;
        for (size_t line = 0; line < lines.size() && line < 2; ++line) {
            text(canvas, t.x + kPad, y, lines[line], 2, ink);
            y += kHintLine;
        }
    }
}

// A debug page (HUD-046): its title at 3 on every screen, then its lines from the left at one size,
// 3 when every line fits the width at it, else 2 with a line that still does not fit wrapped; a
// heading inside the page (HUD-052) as large as the title, with a gap above it.
constexpr int kDebugGap = 10;
constexpr int kDebugTitleScale = 3;

bool is_heading(const std::string &line) { return !line.empty() && line[0] == kDebugHeading; }

// A line's parts as drawn, and the scale they are drawn at.
std::vector<std::string> debug_parts(const std::string &line, int width, int body_scale, int &scale)
{
    if (is_heading(line)) {
        const std::string heading = line.substr(1);
        scale = fit(heading, kDebugTitleScale, width);
        return {heading};
    }
    scale = body_scale;
    return lines_of(line, chars_in(width, scale));
}

// The height a line takes with the gap after it; a heading has another gap above it.
int debug_room(const std::string &line, int width, int body_scale)
{
    int scale = body_scale;
    const int parts = static_cast<int>(debug_parts(line, width, body_scale, scale).size());
    return parts * (kFontHeight * scale + kDebugGap) + (is_heading(line) ? kDebugGap : 0);
}

// The top of a screen's first line under the title.
int debug_lines_top(const Rect &body)
{
    return body.y + kMargin + kFontHeight * kDebugTitleScale + 2 * kDebugGap;
}

// The size of a debug page's lines: 3 when every line fits the width at it and the whole page fits
// one screen, else 2 (HUD-052: the system page stays on one screen standing wide).
int debug_body_scale(const std::vector<std::string> &lines, const Rect &body)
{
    const int width = body.w - 2 * kMargin;
    int y = debug_lines_top(body);
    for (size_t i = 1; i < lines.size(); ++i) {
        if (!is_heading(lines[i]) && fit(lines[i], 3, width) < 3) return 2;
        y += debug_room(lines[i], width, 3) - (i == 1 && is_heading(lines[i]) ? kDebugGap : 0);
    }
    return y - kDebugGap <= body.y + body.h - kMargin ? 3 : 2;
}

// Draws lines[from, to) from (x, y) in `width`; a heading that does not start the run has a gap
// above it.
void debug_run(Canvas &canvas, int x, int y, int width, const std::vector<std::string> &lines, size_t from,
               size_t to, int body_scale)
{
    for (size_t i = from; i < to; ++i) {
        int scale = body_scale;
        const std::vector<std::string> parts = debug_parts(lines[i], width, body_scale, scale);
        if (is_heading(lines[i]) && i != from) y += kDebugGap;
        for (const std::string &part : parts) {
            text(canvas, x, y, part, scale);
            y += kFontHeight * scale + kDebugGap;
        }
    }
}

void debug_page(Canvas &canvas, const Rect &body, const std::vector<std::string> &lines, int screen)
{
    if (lines.empty()) return;
    const size_t split = debug_column_split(lines, body);
    if (split > 0) {
        // Two columns standing wide: the title's part and the parts after it on the left, the last
        // part, the least important, at the right, its heading level with the title (the owner,
        // 2026-12-06).
        const int half = body.w / 2;
        const int width = half - 2 * kMargin;
        text(canvas, body.x + kMargin, body.y + kMargin, lines[0], fit(lines[0], kDebugTitleScale, width));
        debug_run(canvas, body.x + kMargin, debug_lines_top(body), width, lines, 1, split, 2);
        // The last heading level with the title, its lines level with the title's.
        const std::string heading = lines[split].substr(1);
        text(canvas, body.x + half + kMargin, body.y + kMargin, heading, fit(heading, kDebugTitleScale, width));
        debug_run(canvas, body.x + half + kMargin, debug_lines_top(body), width, lines, split + 1, lines.size(), 2);
        return;
    }
    const int width = body.w - 2 * kMargin;
    const std::vector<size_t> starts = debug_screen_starts(lines, body);
    const int count = static_cast<int>(starts.size());
    const int shown = ((screen % count) + count) % count;
    std::string title = lines[0];
    if (count > 1) title += " " + std::to_string(shown + 1) + "/" + std::to_string(count);
    text(canvas, body.x + kMargin, body.y + kMargin, title, fit(title, kDebugTitleScale, width));
    const size_t end = shown + 1 < count ? starts[static_cast<size_t>(shown) + 1] : lines.size();
    debug_run(canvas, body.x + kMargin, debug_lines_top(body), width, lines, starts[static_cast<size_t>(shown)], end,
              debug_body_scale(lines, body));
}

// The About page (HUD-023), in the owner's layout: "aHerald HUD" large in the middle of the top
// third, then the version a little larger than the lines under it, all centred in the room between
// the title and the problem, which is boxed at the bottom when there is one.
void about_page(Canvas &canvas, const Rect &body, const HudState &state, const std::vector<std::string> &lines)
{
    const int width = body.w - 2 * kMargin;
    const std::string title = "aHerald HUD";
    const int title_scale = fit(title, 10, width);
    const int third = body.h / 3;
    const int title_top = body.y + (third - kFontHeight * title_scale) / 2;
    text(canvas, body.x + (body.w - text_width(title, title_scale)) / 2, title_top, title, title_scale);

    const std::string problem = problem_line(state);
    constexpr int kLine = (kFontHeight + 4) * 2;
    const int problem_lines =
        problem.empty() ? 0 : static_cast<int>(lines_of(problem, chars_in(width - 24, 2)).size());
    const int problem_top = body.y + body.h - kMargin - problem_lines * kLine - 24;
    const int bottom = problem.empty() ? body.y + body.h - kMargin : problem_top - kMargin;

    const int small = std::max(2, std::min(3, body.h / 140));
    const int large = small + 1;
    constexpr int kGap = 14;
    int block = 0;
    for (size_t i = 0; i < lines.size(); ++i) block += kFontHeight * (i == 0 ? large : small) + kGap;
    // The hint at what OK steps to, small under the lines (HUD-046).
    const std::string dot = std::string(" ") + kBullet + " ";
    const std::string hint = "OK: SYSTEM" + dot + "LOG";
    const int hint_scale = fit(hint, 2, width);
    block += kGap + kFontHeight * hint_scale;
    // Centred in the room under the title; in portrait, where that leaves a tall gap, half as far
    // from the title (the owner, 2026-12-04).
    int y = body.y + third + (bottom - body.y - third - block) / 2;
    if (body.h > body.w) {
        const int under_title = title_top + kFontHeight * title_scale;
        y = under_title + (y - under_title) / 2;
    }
    // Clear of the room a problem's box takes at the bottom, moving up into the gap under the title
    // when six lines would reach it in landscape (the battery's current, HUD-043).
    constexpr int kProblemRoom = 56;
    y = std::min(y, body.y + body.h - kProblemRoom - block);
    for (size_t i = 0; i < lines.size(); ++i) {
        const int scale = fit(lines[i], i == 0 ? large : small, width);
        centered(canvas, body, y, lines[i], scale);
        y += kFontHeight * (i == 0 ? large : small) + kGap;
    }
    centered(canvas, body, y + kGap, hint, hint_scale);

    if (problem.empty()) return;
    const Rect box{body.x + kMargin, problem_top, width, 0};
    const int end = paragraph(canvas, Rect{box.x, problem_top + 12, box.w, 0}, problem_top + 12, problem, 2);
    canvas.draw_rect(box.x, problem_top, box.w, end - problem_top + 4);
    canvas.draw_rect(box.x + 1, problem_top + 1, box.w - 2, end - problem_top + 2);
}

}  // namespace

// The time large in digits or on a dial with the date under it (HUD-022).
void clock_page(Canvas &canvas, const Rect &body, const HudState &state, int64_t local_ms,
                const Device &device)
{
    const int view = device.prefs.view(Page::Clock, stand_of(body));
    time_face(canvas, body, wall_time(state, device.clock, device.utc_offset, local_ms), view);
}

// The Weather page: in the now view (HUD-077) the city with the word and today's precipitation, the
// symbol and the temperature large, then the range and wind, the pressure, visibility and UV index,
// the sun's times and the room, the age when old; in the forecast view the city, the days and the
// room. A line too wide breaks between its parts. The source at the bottom.
// The largest scale of the Weather page's temperature (its symbol is 8/5 as tall).
constexpr int kWeatherNowScale = 20;

void weather_page(Canvas &canvas, const Rect &body, const Device &device, int64_t local_ms)
{
    const WeatherState &state = device.weather;
    const int view = device.prefs.view(Page::Weather, stand_of(body));
    const std::vector<std::string> lines = weather_lines(state, device.provisioned, local_ms, view);
    if (lines.empty()) return;
    const bool now = device.provisioned && state.city && state.weather && view == 0;
    const int width = body.w - 2 * kMargin;
    const int bottom = body.y + body.h - kFontHeight * 2 - kMargin;
    int y = body.y + 2 * kMargin;
    const bool source = lines.back() == "OPEN-METEO.COM";
    const size_t end = lines.size() - (source ? 1 : 0);
    const auto is_room = [](const std::string &line) {
        return !line.empty() && (line[0] == kHouse || line[0] == kLeaf);
    };
    if (now) {
        for (const std::string &row : break_line(lines[0], kTitleGap, static_cast<size_t>(chars_in(width, 4)))) {
            centered(canvas, body, y, row, 4);
            y += kFontHeight * 4 + 16;
        }
        std::vector<std::string> rows;
        for (size_t i = 2; i < end; ++i)
            for (const std::string &row : break_line(lines[i], kPartGap, static_cast<size_t>(chars_in(width, 3))))
                rows.push_back(row);
        const int rest = static_cast<int>(rows.size()) * (kFontHeight * 3 + 16);
        // The symbol and the temperature as large as the free width and height allow, the lines under
        // them, all in the middle of the free height (HUD-017).
        const int free = bottom - kMargin - y;
        int scale = kWeatherNowScale;
        while (scale > 4 && (weather_now_width(lines[1], scale) > width ||
                             weather_now_height(scale) + 16 + rest > free))
            --scale;
        y += std::max(0, (free - weather_now_height(scale) - 16 - rest) / 2);
        y += weather_now(canvas, body, y, state.weather->code, lines[1], scale) + 16;
        for (const std::string &row : rows) {
            if (y + kFontHeight * 3 > bottom) break;
            centered(canvas, body, y, row, 3);
            y += kFontHeight * 3 + 16;
        }
    } else {
        size_t first = 0;
        if (device.provisioned && state.city) {
            centered(canvas, body, y, lines[0], 4);
            y += kFontHeight * 4 + 16;
            first = 1;
        }
        // The days as a table in one size (HUD-017, HUD-078), centred, its rows spread over the
        // height the lines under it leave.
        const size_t days = state.weather && device.provisioned && state.city ? state.weather->days.size() : 0;
        if (days > 0) {
            const std::vector<ForecastRow> rows = forecast_rows(*state.weather);
            const ForecastFit fit = forecast_fit(rows, width);
            const int cell = (kFontWidth + kFontSpacing) * fit.scale;
            const int text_h = kFontHeight * fit.scale;
            size_t day = 0, word = 0, range = 0, rain = 0;
            for (const ForecastRow &row : rows) {
                day = std::max(day, row.day.size());
                word = std::max(word, row.word.size());
                range = std::max(range, row.range.size());
                rain = std::max(rain, row.rain.size());
            }
            if (!fit.words) word = 0;
            int below = 0;
            for (size_t i = first + days; i < end; ++i) below += kFontHeight * 3 * 3 / 2 + 16;
            const int symbol = kForecastSymbolChars * cell - fit.scale;
            const int room = bottom - kMargin - below - y;
            const int pitch = std::clamp(room / static_cast<int>(rows.size()), text_h + 4, symbol + 16);
            const int row_h = std::max(text_h, std::min(symbol, pitch - 6));
            int total = static_cast<int>(day) + kForecastSymbolChars + static_cast<int>(range);
            int columns = 3;
            for (const size_t column : {word, rain})
                if (column > 0) {
                    total += static_cast<int>(column);
                    ++columns;
                }
            total += columns - 1;
            const int left = body.x + std::max(kMargin, (body.w - total * cell) / 2);
            for (const ForecastRow &row : rows) {
                if (y + row_h > bottom - below) break;
                const int ty = y + (row_h - text_h) / 2;
                int x = left;
                text(canvas, x, ty, row.day, fit.scale);
                x += static_cast<int>(day + 1) * cell;
                weather_icon(canvas, x + (symbol - row_h) / 2, y, row_h, row.code);
                x += (kForecastSymbolChars + 1) * cell;
                if (word > 0) {
                    text(canvas, x, ty, row.word, fit.scale);
                    x += static_cast<int>(word + 1) * cell;
                }
                // The high and low right-aligned in their column, so the slashes line up roughly.
                text(canvas, x + static_cast<int>(range - row.range.size()) * cell, ty, row.range, fit.scale);
                x += static_cast<int>(range + 1) * cell;
                if (rain > 0) text(canvas, x, ty, row.rain, fit.scale);
                y += pitch;
            }
            y += 16 - (pitch - row_h);
        }
        for (size_t i = first + days; i < end; ++i) {
            // The room half a line apart from the weather above it (HUD-017).
            if (i > first && is_room(lines[i])) y += kFontHeight * 3 / 2;
            if (y + kFontHeight * 3 > bottom) break;
            centered(canvas, body, y, lines[i], 3);
            y += kFontHeight * 3 + 16;
        }
    }
    if (source) centered(canvas, body, bottom, "WEATHER: OPEN-METEO.COM", 2);
}

// The city picker (HUD-014): what was typed and how the search goes above the keys, or the
// cities found to pick from. The selected key or city is dark.
// SHIFT's icon: an arrow up, outlined, filled while the next letter is a capital.
void shift_icon(Canvas &canvas, const Rect &key, GrayLevel ink, bool on)
{
    const int size = std::min(key.w, key.h) * 3 / 5;
    const int cx = key.x + key.w / 2;
    const int top = key.y + (key.h - size) / 2;
    const int head = size / 2;  // the triangle's height
    const int wing = size / 2;  // half the triangle's base
    const int stem = size / 5;  // half the stem's width
    const int bottom = top + size;
    if (on) {
        for (int y = 0; y <= head; ++y) {
            const int half = wing * y / head;
            canvas.draw_line(cx - half, top + y, cx + half, top + y, ink);
        }
        fill(canvas, Rect{cx - stem, top + head, 2 * stem + 1, size - head + 1}, ink);
        return;
    }
    for (int t = 0; t < 2; ++t) {
        canvas.draw_line(cx, top + t, cx - wing + t, top + head, ink);
        canvas.draw_line(cx, top + t, cx + wing - t, top + head, ink);
        canvas.draw_line(cx - wing, top + head - t, cx - stem, top + head - t, ink);
        canvas.draw_line(cx + stem, top + head - t, cx + wing, top + head - t, ink);
        canvas.draw_line(cx - stem + t, top + head, cx - stem + t, bottom, ink);
        canvas.draw_line(cx + stem - t, top + head, cx + stem - t, bottom, ink);
        canvas.draw_line(cx - stem, bottom - t, cx + stem, bottom - t, ink);
    }
}

// Backspace's icon: a tag pointing left with a cross in it.
void backspace_icon(Canvas &canvas, const Rect &key, GrayLevel ink)
{
    const int h = std::min(key.h * 2 / 5, key.w / 3);
    const int w = h * 3 / 2;
    const int x = key.x + (key.w - w) / 2;
    const int y = key.y + (key.h - h) / 2;
    const int tip = h / 2;
    for (int t = 0; t < 2; ++t) {
        canvas.draw_line(x + t, y + h / 2, x + tip + t, y, ink);
        canvas.draw_line(x + t, y + h / 2, x + tip + t, y + h, ink);
        canvas.draw_line(x + tip, y + t, x + w, y + t, ink);
        canvas.draw_line(x + tip, y + h - t, x + w, y + h - t, ink);
        canvas.draw_line(x + w - t, y, x + w - t, y + h, ink);
    }
    const int cx = x + tip + (w - tip) / 2;
    const int r = h / 4;
    for (int t = 0; t < 2; ++t) {
        canvas.draw_line(cx - r + t, y + h / 2 - r, cx + r + t, y + h / 2 + r, ink);
        canvas.draw_line(cx - r + t, y + h / 2 + r, cx + r + t, y + h / 2 - r, ink);
    }
}

// A keyboard screen (HUD-035, HUD-037): the title, the field with what was typed and CLEAR and
// BACK at its right, the hint, and the keys, the selected one dark.
void keyboard_screen(Canvas &canvas, const Rect &area, const std::string &title, const std::string &shown,
                     const std::string &hint, const Keyboard &keyboard)
{
    const Rect body{area.x, area.y + kStatusBarHeight, area.w, area.h - kStatusBarHeight};
    centered(canvas, body, body.y + 8, title, 3);
    const Rect field = keyboard_field(area);
    fill(canvas, field, GrayLevel::Black);
    fill(canvas, Rect{field.x + 3, field.y + 3, field.w - 6, field.h - 6}, GrayLevel::White);
    text(canvas, field.x + 12, field.y + 8, shown, fit(shown, 4, field.w - 24));
    centered(canvas, body, field.y + field.h + 12, hint, 2);
    const std::vector<Key> keys = keyboard_keys(keyboard);
    const int count = clear_index(keyboard);
    for (int i = 0; i <= count + 1; ++i) {
        const bool button = i >= count;
        const Rect key = button ? keyboard_button(area, i - count) : keyboard_key(area, keyboard, i);
        const bool selected = i == keyboard.key;
        const GrayLevel ink = selected ? GrayLevel::White : GrayLevel::Black;
        fill(canvas, key, GrayLevel::Black);
        if (!selected) fill(canvas, Rect{key.x + 2, key.y + 2, key.w - 4, key.h - 4}, GrayLevel::White);
        const KeyKind kind = button ? KeyKind::Char : keys[static_cast<size_t>(i)].kind;
        if (kind == KeyKind::Shift) {
            shift_icon(canvas, key, ink, keyboard.shift);
            continue;
        }
        if (kind == KeyKind::Delete) {
            backspace_icon(canvas, key, ink);
            continue;
        }
        const std::string label =
            button ? kKeyboardButtons[i - count] : key_label(keys[static_cast<size_t>(i)], keyboard);
        const int scale = fit(label, label.size() == 1 ? 3 : 2, key.w - 8);
        text(canvas, key.x + (key.w - text_width(label, scale)) / 2, key.y + (key.h - kFontHeight * scale) / 2,
             label, scale, ink);
    }
}

void city_picker(Canvas &canvas, const Rect &area, const View &view, const Device &device)
{
    const Rect body{area.x, area.y + kStatusBarHeight, area.w, area.h - kStatusBarHeight};
    const WeatherState &weather = device.weather;
    if (view.listing) {
        centered(canvas, body, body.y + kMargin, "CHOOSE A CITY", 3);
        for (int i = 0; i < static_cast<int>(weather.found.size()) && i < kCitiesListed; ++i) {
            const Rect row = city_row(area, i);
            const City &city = weather.found[static_cast<size_t>(i)];
            const bool selected = i == view.choice;
            const GrayLevel ink = selected ? GrayLevel::White : GrayLevel::Black;
            if (selected) fill(canvas, row, GrayLevel::Black);
            const int name_scale = fit(city.name, 3, row.w - 2 * kMargin);
            text(canvas, row.x + kMargin, row.y + 6, city.name, name_scale, ink);
            std::string where = city.region;
            if (!city.country.empty()) where += (where.empty() ? "" : ", ") + city.country;
            if (row.h > kFontHeight * (name_scale + 2) + 16) {
                text(canvas, row.x + kMargin, row.y + 12 + kFontHeight * name_scale, where,
                     fit(where, 2, row.w - 2 * kMargin), ink);
            }
        }
        centered(canvas, body, body.y + body.h - kFontHeight * 2 - kMargin, "PLACES: GEONAMES.ORG", 2);
        return;
    }
    std::string status;
    if (!device.provisioned) {
        status = "NEEDS WI-FI";
    } else if (weather.search == SearchStatus::Searching) {
        status = "SEARCHING...";
    } else if (weather.search == SearchStatus::Failed) {
        status = "SEARCH FAILED: " + weather.search_problem;
    } else if (weather.search == SearchStatus::Found && weather.found.empty()) {
        status = "NOTHING FOUND";
    } else {
        status = view.typed.size() < kMinCity ? "TYPE 2 LETTERS OR MORE" : "THEN PRESS SEARCH";
    }
    keyboard_screen(canvas, area, "CITY FOR THE WEATHER", view.keyboard.typed + "_", status, view.keyboard);
}

// A row of the Wi-Fi screen: dark when selected, with a name at the left and, for a network, its
// mark and signal bars at the right.
void wifi_entry(Canvas &canvas, const Rect &row, bool selected, const std::string &name, const Listed *network)
{
    const GrayLevel ink = selected ? GrayLevel::White : GrayLevel::Black;
    fill(canvas, row, GrayLevel::Black);
    if (!selected) fill(canvas, Rect{row.x + 2, row.y + 2, row.w - 4, row.h - 4}, GrayLevel::White);
    int right = row.x + row.w - kMargin;
    if (network != nullptr) {
        // Four bars, rising, filled up to the signal.
        constexpr int kBar = 6;
        const int bars = signal_bars(network->rssi);
        const int base = row.y + row.h - 8;
        const int tall = row.h - 16;
        right -= 4 * (kBar + 3);
        for (int b = 0; b < 4; ++b) {
            const int h = tall * (b + 1) / 4;
            const Rect bar{right + b * (kBar + 3), base - h, kBar, h};
            if (b < bars) {
                fill(canvas, bar, ink);
            } else {
                canvas.draw_rect(bar.x, bar.y, bar.w, bar.h, ink);
            }
        }
        const char *mark = network->saved ? "SAVED" : network->open ? "OPEN" : "";
        right -= 12 + text_width(mark, 2);
        text(canvas, right, row.y + (row.h - kFontHeight * 2) / 2, mark, 2, ink);
    }
    const int width = right - row.x - kMargin - 12;
    const int scale = fit(name, 3, width);
    text(canvas, row.x + kMargin, row.y + (row.h - kFontHeight * scale) / 2, ascii_fold(name, chars_in(width, scale)), scale,
         ink);
}

// The Wi-Fi screen (HUD-035): the networks a scan heard, the keyboard for a password, the join under
// way, and how it went. The password shows as stars but for its last character.
void wifi_screen(Canvas &canvas, const Rect &area, const View &view, const Device &device)
{
    const Rect body{area.x, area.y + kStatusBarHeight, area.w, area.h - kStatusBarHeight};
    const std::string ssid = ascii_fold(view.wifi_ssid, 32);
    switch (view.wifi) {
    case WifiStep::List: {
        const int listed = static_cast<int>(view.heard.size());
        centered(canvas, body, body.y + kMargin,
                 view.scanning ? "LOOKING FOR NETWORKS..." : listed == 0 ? "NO NETWORK HEARD" : "CHOOSE A NETWORK", 3);
        for (int i = 0; i < listed; ++i) {
            const Listed &network = view.heard[static_cast<size_t>(i)];
            wifi_entry(canvas, wifi_row(area, i), i == view.entry, network.ssid, &network);
        }
        // After the networks a gap; the buttons in one row at the bottom.
        const char *const buttons[kListExtra] = {"BACK", "SCAN AGAIN"};
        for (int i = 0; i < kListExtra; ++i) {
            const Rect b = wifi_button(area, i);
            const bool selected = view.entry == listed + i;
            fill(canvas, b, GrayLevel::Black);
            if (!selected) fill(canvas, Rect{b.x + 2, b.y + 2, b.w - 4, b.h - 4}, GrayLevel::White);
            const int scale = fit(buttons[i], 3, b.w - 16);
            text(canvas, b.x + (b.w - text_width(buttons[i], scale)) / 2, b.y + (b.h - kFontHeight * scale) / 2,
                 buttons[i], scale, selected ? GrayLevel::White : GrayLevel::Black);
        }
        break;
    }
    case WifiStep::Keys: {
        const size_t typed = view.keyboard.typed.size();
        keyboard_screen(canvas, area, "PASSWORD FOR " + ssid, masked(view.keyboard) + "_",
                        typed < kMinPassword ? "8 TO 63 CHARACTERS" : std::to_string(typed) + " CHARACTERS, JOIN WHEN DONE",
                        view.keyboard);
        break;
    }
    case WifiStep::Joining:
        centered(canvas, body, body.y + body.h / 3, "JOINING", 5);
        centered(canvas, body, body.y + body.h / 3 + kFontHeight * 5 + 24, ssid, 3);
        break;
    case WifiStep::Result: {
        int y = body.y + body.h / 6;
        centered(canvas, body, y, view.joined ? "JOINED" : "COULD NOT JOIN", 5);
        y += kFontHeight * 5 + 24;
        centered(canvas, body, y, ssid, 3);
        y += kFontHeight * 3 + 20;
        if (view.joined && !device.token_set) {
            paragraph(canvas, Rect{body.x + kMargin, y, body.w - 2 * kMargin, 0}, y,
                      "For aHerald's data, connect the cable once and run aherald --hud-provision", 2);
        } else if (!view.joined) {
            centered(canvas, body, y, "CHECK THE PASSWORD OR MOVE CLOSER", 2);
        }
        if (view.joined) {
            wifi_entry(canvas, result_row(area, 0), true, "DONE", nullptr);
        } else {
            const char *const entries[kFailedEntries] = {"TRY AGAIN", "PASSWORD", "BACK"};
            for (int i = 0; i < kFailedEntries; ++i) wifi_entry(canvas, result_row(area, i), i == view.entry, entries[i], nullptr);
        }
        break;
    }
    case WifiStep::Off: break;
    }
}

Screen screen_for(const HudState &state, const View &view)
{
    const Problem problem = state.problem();
    if (view.takeover && problem == Problem::None && state.any_needs_you()) return Screen::NeedsYou;
    if (view.page == Page::Settings) {
        if (view.city) return Screen::City;
        if (view.debug_screen) return Screen::Switches;
        if (view.agents) return Screen::Agents;
        return view.wifi != WifiStep::Off ? Screen::Wifi : Screen::Settings;
    }
    // About says what is wrong, so it shows over every problem too (HUD-023).
    if (view.page == Page::About) return view.debug >= 0 ? Screen::Debug : Screen::About;
    if (view.page == Page::Home) return Screen::Home;
    // The clock runs on the board's RTC without data and over a problem (HUD-013).
    if (view.page == Page::Clock) return Screen::Clock;
    // Weather comes over Wi-Fi from Open-Meteo, not from aHerald (HUD-014).
    if (view.page == Page::Weather) return Screen::Weather;
    if (problem == Problem::UpdateFirmware) return Screen::UpdateFirmware;
    if (problem == Problem::Reprovision) return Screen::Reprovision;
    if (state.snapshot() == nullptr) return Screen::Waiting;
    switch (view.page) {
    case Page::Agent: return Screen::Agent;
    case Page::Dashboard: return Screen::Dashboard;
    case Page::Quota: return Screen::Quota;
    case Page::Clock: return Screen::Clock;
    case Page::Weather: return Screen::Weather;
    default: return Screen::Sessions;
    }
}

void render(Canvas &canvas, Rect area, const HudState &state, const View &view, Transport transport,
            int64_t local_ms, const Power &power, const Device &device)
{
    fill(canvas, area, GrayLevel::White);
    status_bar(canvas, area, state, transport, local_ms, power, device);
    const Rect body{area.x, area.y + kStatusBarHeight, area.w, area.h - kStatusBarHeight};
    const int64_t now = state.host_now(local_ms);
    switch (screen_for(state, view)) {
    case Screen::UpdateFirmware:
        notice(canvas, body, "UPDATE FIRMWARE", 5, {"aHerald speaks a newer HUD protocol"});
        break;
    case Screen::Reprovision:
        notice(canvas, body, "TOKEN REFUSED", 5,
               {"Connect the cable and run aherald --hud-provision"});
        break;
    case Screen::Waiting:
        notice(canvas, body, "WAITING FOR AHERALD", 4, waiting_lines(device.station));
        break;
    case Screen::Home:
        home(canvas, area, state, transport, view.tile, device, local_ms);
        break;
    case Screen::Clock:
        clock_page(canvas, body, state, local_ms, device);
        break;
    case Screen::Weather:
        weather_page(canvas, body, device, local_ms);
        break;
    case Screen::City:
        city_picker(canvas, area, view, device);
        break;
    case Screen::Wifi:
        wifi_screen(canvas, area, view, device);
        break;
    case Screen::NeedsYou:
        needs_you(canvas, body, *state.snapshot(), now, device.prefs.mascots);
        break;
    case Screen::Agents:
        agents_page(canvas, area, agent_lines(device.agents, view.agent_item), device.agents_refused);
        break;
    case Screen::Switches:
#if AHUD_SWITCHES
        settings_page(canvas, area, state, switch_lines(device.switches, view.switch_item), false, kSwitchBack);
#endif
        break;
    case Screen::Settings:
        settings_page(canvas, area, state, settings_lines(device, view.setting, view.armed, view.unplug));
        break;
    case Screen::Agent:
        agent(canvas, area, body, shown_snapshot(*state.snapshot(), device.agents), now, device.prefs.mascots,
              device.prefs.view(Page::Agent, stand_of(area)), chosen_events(device.agents));
        break;
    case Screen::Dashboard:
        draw_dashboard(canvas, area, state, device, local_ms);
        break;
    case Screen::Sessions:
        sessions(canvas, body, *state.snapshot(), now,
                 device.prefs.mascots && device.prefs.view(Page::Sessions, stand_of(area)) == 1);
        break;
    case Screen::Quota:
        quota(canvas, body, shown_snapshot(*state.snapshot(), device.agents), state.burn(), now, device.prefs.mascots,
              device.prefs.view(Page::Quota, stand_of(area)));
        break;
    case Screen::Debug: {
        const std::vector<std::string> links = link_lines(state, transport, local_ms, device);
        const std::optional<int64_t> age =
            state.snapshot() ? std::optional<int64_t>(state.silent_ms(local_ms)) : std::nullopt;
        debug_page(canvas, body, debug_lines(device.debug, view.debug, links, age, local_ms), view.log);
        break;
    }
    case Screen::About:
        about_page(canvas, body, state, about_lines(device.firmware));
        break;
    }
}

void render(Canvas &canvas, const HudState &state, const View &view, Transport transport,
            int64_t local_ms, const Power &power, const Device &device)
{
    render(canvas, Rect{0, 0, canvas.width(), canvas.height()}, state, view, transport,
           local_ms, power, device);
}

namespace {

std::vector<size_t> single_column_starts(const std::vector<std::string> &lines, const Rect &body)
{
    std::vector<size_t> starts{1};
    const int width = body.w - 2 * kMargin;
    const int body_scale = debug_body_scale(lines, body);
    const int top = debug_lines_top(body);
    const int bottom = body.y + body.h - kMargin;
    int y = top;
    for (size_t i = 1; i < lines.size(); ++i) {
        // A heading starting a screen takes no gap above it.
        const int room = debug_room(lines[i], width, body_scale) - (is_heading(lines[i]) && y == top ? kDebugGap : 0);
        if (y + room - kDebugGap > bottom && i != starts.back()) {
            starts.push_back(i);
            y = top;
            y += debug_room(lines[i], width, body_scale) - (is_heading(lines[i]) ? kDebugGap : 0);
            continue;
        }
        y += room;
    }
    return starts;
}

}  // namespace

size_t debug_column_split(const std::vector<std::string> &lines, const Rect &body)
{
    if (body.w <= body.h) return 0;
    for (size_t i = lines.size(); i-- > 2;) {
        if (is_heading(lines[i])) return single_column_starts(lines, body).size() > 1 ? i : 0;
    }
    return 0;
}

std::vector<size_t> debug_screen_starts(const std::vector<std::string> &lines, const Rect &body)
{
    if (debug_column_split(lines, body) > 0) return {1};
    return single_column_starts(lines, body);
}

}  // namespace hud
