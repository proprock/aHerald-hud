#include "dashboard.h"

#include <algorithm>

#include "font.h"
#include "text.h"

namespace hud {

namespace {

constexpr int kInset = 16;
constexpr int kGap = 16;          // between the blocks, with the divider in its middle
constexpr int kRowScale = 2;
constexpr int kLineHeight = 28;    // a row of writing at kRowScale
constexpr int kHeadingScale = 3;
constexpr int kHeadingHeight = 34;

int char_width(int scale) { return (kFontWidth + kFontSpacing) * scale; }

size_t chars_in(int width, int scale)
{
    return static_cast<size_t>(std::max(1, (width - 2 * kInset) / char_width(scale)));
}

void write(Canvas &canvas, const Rect &block, int y, const std::string &line, int scale)
{
    while (scale > 1 && static_cast<int>(line.size()) * char_width(scale) > block.w - 2 * kInset) {
        --scale;
    }
    const std::string cut = line.substr(0, chars_in(block.w, scale));
    canvas.draw_text(block.x + kInset, y, cut.c_str(), static_cast<uint8_t>(scale));
}

std::string window_line(const char *name, const Window &window, bool remaining, int64_t now)
{
    std::string line = name;
    line += " " + std::to_string(remaining ? 100 - window.used : window.used) +
            (remaining ? "% LEFT" : "% USED");
    if (window.has_resets) line += ", RESET IN " + format_duration(window.resets - now);
    return line;
}

// Rows of sessions the block has room for, under the counts and over the two footer lines.
size_t rows_in(const Rect &block)
{
    return static_cast<size_t>(std::max(0, (block.h - kHeadingHeight - 2 * kLineHeight) / kLineHeight));
}

}  // namespace

DashboardLayout dashboard_layout(const Rect &area)
{
    const Rect body{area.x, area.y + kStatusBarHeight, area.w, area.h - kStatusBarHeight};
    if (body.w >= body.h) {
        const int half = (body.w - kGap) / 2;
        return {Rect{body.x, body.y, half, body.h},
                Rect{body.x + half + kGap, body.y, body.w - half - kGap, body.h}, {}, {}};
    }
    const int half = (body.h - kGap) / 2;
    return {Rect{body.x, body.y, body.w, half},
            Rect{body.x, body.y + half + kGap, body.w, body.h - half - kGap}, {}, {}};
}

Rect block_mascot(const Rect &, std::string_view) { return {}; }
Rect block_bars(const Rect &) { return {}; }

DashboardText dashboard_text(const Snapshot &snapshot, int64_t now, size_t rows, size_t chars)
{
    DashboardText text;
    for (State state : {State::NeedsYou, State::Working, State::Done, State::Idle}) {
        const auto count = std::count_if(snapshot.sessions.begin(), snapshot.sessions.end(),
                                         [&](const Session &s) { return s.state == state; });
        if (count == 0) continue;
        if (!text.counts.empty()) text.counts += " ";
        text.counts += std::to_string(count) + " " + state_word(state);
    }
    if (snapshot.sessions.empty() && snapshot.more == 0) text.counts = "NO SESSIONS";

    const size_t shown = std::min(rows, snapshot.sessions.size());
    for (size_t i = 0; i < shown; ++i) {
        const Session &session = snapshot.sessions[i];
        std::string row = upper(ascii_fold(session.harness, 8)) + " " + state_word(session.state) +
                          " " + format_duration(now - session.since);
        if (!session_label(session).empty()) row += " " + ascii_fold(session_label(session), chars);
        if (row.size() > chars) row.resize(chars);
        text.rows.push_back(row);
    }
    if (snapshot.sessions.size() > shown) {
        text.not_shown = "+" + std::to_string(snapshot.sessions.size() - shown) + " MORE";
    }
    if (snapshot.more > 0) text.not_sent = "+" + std::to_string(snapshot.more) + " NOT SENT";

    auto add = [&](std::string line, bool heading) {
        text.quota.push_back(std::move(line));
        text.quota_heading.push_back(heading);
    };
    for (const Quota &q : snapshot.usage) {
        std::string heading = upper(ascii_fold(q.agent, 12));
        if (!q.status.empty()) heading += " " + upper(ascii_fold(q.status, 12));
        add(heading, true);
        const bool windows = q.five_hour.present || q.seven_day.present;
        if (q.spend.present && !windows) {
            const Spend &spend = q.spend;
            std::string line = upper(spend.kind) + " " + spend.used + " / " + spend.limit;
            if (!spend.currency.empty()) line += " " + spend.currency;
            if (spend.has_percent) line += ", " + format_percent(spend.percent) + "%";
            add(ascii_fold(line, 60), false);
            continue;
        }
        if (q.five_hour.present) add(window_line("5H", q.five_hour, snapshot.show_remaining, now), false);
        if (q.seven_day.present) add(window_line("7D", q.seven_day, snapshot.show_remaining, now), false);
    }
    if (text.quota.empty()) add("NO QUOTA YET", false);
    return text;
}

void draw_quota_figures(Canvas &canvas, const Rect &body, const Snapshot &snapshot, int64_t now)
{
    const DashboardText text = dashboard_text(snapshot, now, 0, 1);
    int y = body.y + kInset;
    for (size_t i = 0; i < text.quota.size(); ++i) {
        const bool heading = text.quota_heading[i];
        const int scale = heading ? 5 : 3;
        const int height = kFontHeight * scale + (heading ? 18 : 14);
        if (y + height > body.y + body.h) break;
        if (heading && i > 0) y += 14;
        write(canvas, body, y, text.quota[i], scale);
        y += height;
    }
}

void draw_dashboard(Canvas &canvas, const Rect &area, const Snapshot &snapshot, int64_t now,
                    bool brief)
{
    const DashboardLayout layout = dashboard_layout(area);
    const Rect &s = layout.claude;
    const Rect &q = layout.codex;
    DashboardText text =
        dashboard_text(snapshot, now, brief ? 0 : rows_in(s), chars_in(s.w, kRowScale));
    if (brief) text.not_shown.clear();

    // The divider between the blocks.
    if (q.x > s.x) {
        const int x = s.x + s.w + kGap / 2;
        canvas.draw_line(x, s.y + kInset, x, s.y + s.h - kInset);
    } else {
        const int y = s.y + s.h + kGap / 2;
        canvas.draw_line(s.x + kInset, y, s.x + s.w - kInset, y);
    }

    int y = s.y + kInset;
    write(canvas, s, y, text.counts, kHeadingScale);
    y = s.y + kHeadingHeight + kInset;
    for (const std::string &row : text.rows) {
        write(canvas, s, y, row, kRowScale);
        y += kLineHeight;
    }
    for (const std::string *line : {&text.not_shown, &text.not_sent}) {
        if (line->empty()) continue;
        write(canvas, s, y, *line, kRowScale);
        y += kLineHeight;
    }

    y = q.y + kInset;
    for (size_t i = 0; i < text.quota.size(); ++i) {
        const bool heading = text.quota_heading[i];
        const int height = heading ? kHeadingHeight : kLineHeight;
        if (y + height > q.y + q.h) break;
        if (heading && i > 0) y += kLineHeight / 2;
        write(canvas, q, y, text.quota[i], heading ? kHeadingScale : kRowScale);
        y += height;
    }
}

}  // namespace hud
