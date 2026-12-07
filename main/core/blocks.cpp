#include "blocks.h"

#include <algorithm>
#include <cmath>
#include <string>

#include "digits.h"
#include "draw.h"
#include "font.h"
#include "mascot.h"
#include "text.h"
#include "weather.h"

namespace hud {

namespace {

constexpr int kStatusBar = kStatusBarHeight;

// A session's state as a sign in a thin ring (HUD-040): IDLE a pause sign, DONE a stop square,
// WORKS a play triangle, WAITS a question mark; the signs about the same size.
constexpr int kBadgeSize = 44;

void badge(Canvas &canvas, int x, int y, State state, GrayLevel ink)
{
    constexpr float kRadius = kBadgeSize / 2.0f;
    constexpr float kRing = 2.5f;
    if (state == State::NeedsYou) {
        // Drawn twice a pixel apart, so its strokes are about as heavy as the filled signs.
        constexpr int kScale = 3;
        const int qx = x + (kBadgeSize - kFontWidth * kScale - 1) / 2;
        const int qy = y + (kBadgeSize - kFontHeight * kScale) / 2;
        text(canvas, qx, qy, "?", kScale, ink);
        text(canvas, qx + 1, qy, "?", kScale, ink);
    }
    for (int py = 0; py < kBadgeSize; ++py) {
        for (int px = 0; px < kBadgeSize; ++px) {
            const float u = static_cast<float>(px) + 0.5f - kRadius;
            const float v = static_cast<float>(py) + 0.5f - kRadius;
            const float d = std::sqrt(u * u + v * v);
            bool on = d <= kRadius && d >= kRadius - kRing;
            switch (state) {
            case State::Idle: on = on || (std::abs(u) >= 3 && std::abs(u) <= 8 && std::abs(v) <= 9); break;
            case State::Done: on = on || (std::abs(u) <= 8 && std::abs(v) <= 8); break;
            case State::Working: on = on || (u >= -7 && std::abs(v) <= (11 - u) * 10 / 18); break;
            case State::NeedsYou: break;
            }
            if (on) canvas.draw_pixel(x + px, y + py, ink);
        }
    }
}

}  // namespace

const Session *first_session(const Snapshot &snapshot, std::string_view harness)
{
    for (const Session &session : snapshot.sessions) {
        if (session.harness == harness) return &session;
    }
    return nullptr;
}

std::pair<std::string, std::string> session_status(const Session &session, int64_t now, bool harness)
{
    std::string left = state_word(session.state);
    if (harness) left = upper(ascii_fold(session.harness, 8)) + " " + left;
    return {left, format_duration(now - session.since)};
}

namespace {

// `value` in at most `n` characters, ".." marking a cut.
std::string cut(const std::string &value, size_t n)
{
    if (value.size() <= n) return value;
    if (n <= 2) return value.substr(0, n);
    return value.substr(0, n - 2) + "..";
}

}  // namespace

std::pair<std::string, std::string> fit_pair(const std::string &left, const std::string &right, int chars)
{
    const size_t room = static_cast<size_t>(std::max(chars, 0));
    if (right.empty()) return {cut(left, room), ""};
    if (left.empty()) return {"", cut(right, room)};
    if (left.size() + 1 + right.size() <= room) return {left, right};
    const size_t beside_left = room > left.size() + 1 ? room - left.size() - 1 : 0;
    const size_t right_keep = std::min(right.size(), std::max(beside_left, room / 2));
    const size_t left_keep = room > right_keep + 1 ? room - right_keep - 1 : 0;
    return {cut(left, left_keep), cut(right, right_keep)};
}

namespace {

// `value` in at most two lines of `chars`, the end of what does not fit cut and marked "..".
std::vector<std::string> two_lines(const std::string &value, size_t chars)
{
    std::vector<std::string> lines = wrap(value, chars, 3);
    if (lines.size() < 3) return lines;
    lines.pop_back();
    std::string &last = lines.back();
    last = last.size() + 2 <= chars ? last + ".." : cut(last + "..", chars);
    return lines;
}

}  // namespace

std::vector<std::pair<std::string, std::string>> name_and_folder(const std::string &name,
                                                                 const std::string &folder, int chars)
{
    const size_t room = static_cast<size_t>(std::max(chars, 0));
    std::vector<std::pair<std::string, std::string>> lines;
    if (name.empty() && folder.empty()) return lines;
    if (name.empty() || folder.empty()) {
        for (std::string &line : two_lines(name.empty() ? folder : name, room)) {
            lines.push_back(name.empty() ? std::pair{std::string{}, line} : std::pair{line, std::string{}});
        }
        return lines;
    }
    if (name.size() + 1 + folder.size() <= room) return {{name, folder}};
    // The name's first line, then its rest and the folder sharing the second.
    const std::vector<std::string> first = wrap(name, room, 2);
    std::string rest;
    if (first.size() > 1) {
        size_t start = first[0].size();
        while (start < name.size() && name[start] == ' ') ++start;
        rest = name.substr(start);
    }
    lines.push_back({first[0], ""});
    lines.push_back(fit_pair(rest, folder, chars));
    return lines;
}

AgentCard agent_card(const Rect &card, int mascot, int name_scale)
{
    constexpr int kBeforeWords = 24;
    const int name_h = name_scale > 0 ? kFontHeight * name_scale : 0;
    AgentCard c;
    if (mascot > 0 && card.w > card.h) {
        // Standing wide: a column of the mascot and the name under it, the words to its right.
        const int column = mascot + 2 * kMargin;
        c.mascot = Rect{card.x + kMargin, card.y + kMargin, mascot, mascot};
        c.name = Rect{card.x, c.mascot.y + mascot + (name_h > 0 ? kMargin : 0), column, name_h};
        const int x = card.x + column + kMargin;
        c.words = Rect{x, card.y + kMargin, card.x + card.w - kMargin - x, card.h - 2 * kMargin};
        c.wide = true;
        return c;
    }
    // Standing tall, or without a mascot: one above the other, centred.
    c.mascot = Rect{card.x + (card.w - mascot) / 2, card.y + kMargin, mascot, mascot};
    int y = c.mascot.y + mascot + (mascot > 0 && name_h > 0 ? kMargin : 0);
    c.name = Rect{card.x, y, card.w, name_h};
    y += name_h;
    if (mascot > 0 || name_h > 0) y += kBeforeWords;
    c.words = Rect{card.x + 2 * kMargin, y, card.w - 4 * kMargin, card.y + card.h - kMargin - y};
    return c;
}

// The words of an agent card. Beside the mascot (`roomy`) they sit at the middle of their height,
// with a blank line after the state and the labels up to scale 4 (HUD-031); otherwise from the top.
void session_words(Canvas &canvas, const Rect &words, const Session &session, int64_t now, size_t others,
                   bool roomy)
{
    const auto [word, since] = session_status(session, now, false);
    const int scale = fit(word + "  " + since, 4, words.w);
    // The labels' lines and the "+N" line, laid out first so the block can be centred.
    struct Line {
        std::string value;
        int scale;
        int gap;  // below it
    };
    std::vector<Line> lines;
    for (const std::string *label : {&session.name, &session.folder}) {
        if (label->empty()) continue;
        const Fitted fitted = fit_lines(ascii_fold(*label, 80), roomy ? 4 : 3, 2, words.w, 2);
        for (const std::string &line : fitted.lines) lines.push_back({line, fitted.scale, 12});
    }
    if (others > 0) {
        const std::string more = "+" + std::to_string(others) + " MORE WAITING";
        if (!lines.empty()) lines.back().gap += 8;
        lines.push_back({more, fit(more, 3, words.w), 12});
    }
    const int after_status = 20 + (roomy && !lines.empty() ? kFontHeight * scale + 20 : 0);
    int height = kFontHeight * scale + after_status;
    for (const Line &line : lines) height += kFontHeight * line.scale + line.gap;
    if (!lines.empty()) height -= lines.back().gap;
    const int bottom = words.y + words.h;
    int y = roomy ? words.y + std::max(0, (words.h - height) / 2) : words.y;
    text(canvas, words.x, y, word, scale);
    text(canvas, words.x + words.w - text_width(since, scale), y, since, scale);
    y += kFontHeight * scale + after_status;
    for (const Line &line : lines) {
        if (y + kFontHeight * line.scale > bottom) return;
        text(canvas, words.x, y, line.value, line.scale);
        y += kFontHeight * line.scale + line.gap;
    }
}

void draw_agent_card(Canvas &canvas, const Rect &card, const Session &session, int64_t now, int mascot,
                     int name_scale, size_t others, bool roomy)
{
    const AgentCard c = agent_card(card, mascot, name_scale);
    if (mascot > 0) draw_mascot(canvas, c.mascot.x, c.mascot.y, mascot_for(session.harness, mascot));
    if (name_scale > 0) {
        const std::string name = upper(ascii_fold(session.harness, 12));
        const int scale = fit(name, name_scale, c.name.w - 2 * kMargin);
        text(canvas, c.name.x + (c.name.w - text_width(name, scale)) / 2,
             c.name.y + (c.name.h - kFontHeight * scale) / 2, name, scale);
    }
    session_words(canvas, c.words, session, now, others, roomy && c.wide);
}

Rect agent_half(const Rect &area, int index)
{
    constexpr int kGap = 16;
    const Rect body{area.x, area.y + kStatusBar, area.w, area.h - kStatusBar};
    if (body.w >= body.h) {
        const int half = (body.w - kGap) / 2;
        return index == 0 ? Rect{body.x, body.y, half, body.h}
                          : Rect{body.x + half + kGap, body.y, body.w - half - kGap, body.h};
    }
    const int half = (body.h - kGap) / 2;
    return index == 0 ? Rect{body.x, body.y, body.w, half}
                      : Rect{body.x, body.y + half + kGap, body.w, body.h - half - kGap};
}

Rect half_mascot(const Rect &half, std::string_view harness)
{
    const Mascot mascot = mascot_for(harness, std::min(half.w, half.h) / 3);
    if (!mascot) return {};
    return agent_card(half, mascot.size, 0).mascot;
}

Rect row_mascot(const Rect &row, std::string_view harness)
{
    const Mascot mascot = mascot_for(harness, kSessionRowHeight - 20);
    if (!mascot) return {};
    return Rect{row.x + kMargin, row.y + (row.h - mascot.size) / 2, mascot.size, mascot.size};
}

void session_row(Canvas &canvas, const Rect &row, const Session &session, int64_t now, GrayLevel ink,
                 bool mascot)
{
    constexpr int kTop = 10;
    const Rect spot = mascot ? row_mascot(row, session.harness) : Rect{};
    int x = row.x + kMargin + kBadgeSize + kMargin;
    if (spot.w > 0) {
        draw_mascot(canvas, spot.x, spot.y, mascot_for(session.harness, spot.w));
        x = spot.x + spot.w + kMargin;
    } else {
        badge(canvas, row.x + kMargin, row.y + (row.h - kBadgeSize) / 2, session.state, ink);
    }
    // The agent (unless its mascot stands for it) and the state, how long at the right; the session
    // name and the folder at either end under them (the owner, 2026-12-04).
    const int right = row.x + row.w - kMargin;
    const auto [status, since] = session_status(session, now, spot.w == 0);
    const int since_x = right - text_width(since, 3);
    text(canvas, since_x, row.y + kTop + 2, since, 3, ink);
    text(canvas, x, row.y + kTop + 2, status.substr(0, static_cast<size_t>(chars_in(since_x - 18 - x, 3))), 3, ink);
    // One line where both fit; two, a little higher, where they do not (HUD-028).
    const auto lines = name_and_folder(ascii_fold(session.name, 80), ascii_fold(session.folder, 80),
                                       chars_in(right - x, 2));
    int y = row.y + kTop + (lines.size() > 1 ? 34 : 40);
    for (const auto &[left, right_part] : lines) {
        if (!left.empty()) text(canvas, x, y, left, 2, ink);
        if (!right_part.empty()) text(canvas, right - text_width(right_part, 2), y, right_part, 2, ink);
        y += (kFontHeight + 2) * 2;
    }
}

void agent_half_card(Canvas &canvas, const Rect &half, std::string_view harness, const Session *session,
                     int64_t now, bool mascots)
{
    if (session == nullptr) return;
    // As on the first view without the agent's name, which only stands in for a missing mascot.
    const Rect spot = mascots ? half_mascot(half, harness) : Rect{};
    draw_agent_card(canvas, half, *session, now, spot.w, spot.w > 0 ? 0 : 4, 0);
}

namespace {

int char_width(int scale) { return (kFontWidth + kFontSpacing) * scale; }

// From the top of one bar row to the next.
int row_pitch(int scale) { return (kFontHeight + 5) * scale; }

// What the pace style adds under a row: the thin bar, with the pace beside it.
int pace_pitch(int scale) { return (kFontHeight + 1) * scale; }

// The top of the pace's line under a row's `bar`.
int pace_line_y(const Rect &bar, int scale) { return bar.y + bar.h + 2 * scale; }

int quota_pitch(int scale, QuotaStyle style)
{
    return row_pitch(scale) + (style == QuotaStyle::Pace ? pace_pitch(scale) : 0);
}

// The left side of a bar row: its name ("5H") and room for a space.
constexpr int kNameChars = 3;
// The right side: " 100% 23h59m".
constexpr int kFigureChars = 11;

std::string percent_of(int used, bool remaining)
{
    return std::to_string(remaining ? 100 - used : used) + "%";
}

std::string spend_line(const Spend &spend)
{
    std::string line = upper(spend.kind) + " " + spend.used + " / " + spend.limit;
    if (!spend.currency.empty()) line += " " + spend.currency;
    return line;
}

bool has_windows(const Quota &q) { return q.five_hour.present || q.seven_day.present; }

// A row: its name, the bar filled to `percent`, the figures after it.
void bar_row(Canvas &canvas, const Rect &area, int index, int scale, const std::string &name,
             double percent, const std::string &figures, QuotaStyle style = QuotaStyle::Bars)
{
    const Rect bar = window_bar(area, index, scale, style);
    text(canvas, area.x, bar.y + 2, name, scale);
    canvas.draw_rect(bar.x, bar.y, bar.w, bar.h);
    const double clamped = std::min(100.0, std::max(0.0, percent));
    fill(canvas, Rect{bar.x + 2, bar.y + 2, static_cast<int>((bar.w - 4) * clamped / 100), bar.h - 4},
         GrayLevel::Black);
    text(canvas, bar.x + bar.w + char_width(scale), bar.y + 2, figures, scale);
}

// The time gone as a fill of `bar`'s inside: the time left when the quota shows what is left.
int time_fill(const Rect &bar, const BurnPace &pace, bool remaining)
{
    const double share = remaining ? 1.0 - pace.time_share : pace.time_share;
    return static_cast<int>((bar.w - 4) * std::clamp(share, 0.0, 1.0));
}

// The marker style's mark (HUD-054): ticks above and below the bar at the time gone, and a line
// through the bar in the colour that shows against its fill.
void time_mark(Canvas &canvas, const Rect &bar, const BurnPace &pace, bool remaining, int filled)
{
    const int x = bar.x + 2 + time_fill(bar, pace, remaining);
    for (int dx = -1; dx <= 0; ++dx) {
        canvas.draw_line(x + dx, bar.y - 3, x + dx, bar.y - 1);
        canvas.draw_line(x + dx, bar.y + bar.h, x + dx, bar.y + bar.h + 2);
        const GrayLevel ink = x + dx < bar.x + 2 + filled ? GrayLevel::White : GrayLevel::Black;
        canvas.draw_line(x + dx, bar.y + 2, x + dx, bar.y + bar.h - 3, ink);
    }
}

void window_row(Canvas &canvas, const Rect &area, int index, int scale, const char *name,
                const Window &window, bool remaining, int64_t now, QuotaStyle style)
{
    const Rect bar = window_bar(area, index, scale, style);
    if (!window.present) {
        text(canvas, area.x, bar.y + 2, name, scale);
        text(canvas, bar.x + bar.w + char_width(scale), bar.y + 2, "-", scale);
        return;
    }
    const BurnPace pace = pace_of(window, window_seconds(index), now);
    std::string figures = percent_of(window.used, remaining);
    if (style == QuotaStyle::Marker && pace.known) figures += " " + pace_text(pace, remaining);
    else if (window.has_resets) figures += " " + format_duration(window.resets - now);
    const int percent = remaining ? 100 - window.used : window.used;
    bar_row(canvas, area, index, scale, name, percent, figures, style);
    const int filled = static_cast<int>((bar.w - 4) * std::clamp(percent, 0, 100) / 100);
    if (style == QuotaStyle::Marker && pace.timed) time_mark(canvas, bar, pace, remaining, filled);
    if (style != QuotaStyle::Pace || !pace.timed) return;
    const Rect thin = pace_bar(area, index, scale);
    canvas.draw_rect(thin.x, thin.y, thin.w, thin.h);
    fill(canvas, Rect{thin.x + 2, thin.y + 2, time_fill(thin, pace, remaining), thin.h - 4}, GrayLevel::Black);
    text(canvas, bar.x + bar.w + char_width(scale), pace_line_y(bar, scale), pace_text(pace, remaining), scale);
}

}  // namespace

std::string spend_row_text(const Spend &spend, int scale, int width)
{
    const std::string line = ascii_fold(spend_line(spend), 80);
    if (spend.plan.empty()) return line;
    const std::string planned = ascii_fold(spend.plan + ": " + spend_line(spend), 80);
    return text_width(planned, scale) <= width ? planned : line;
}

std::string quota_heading(const Quota &quota)
{
    std::string heading = upper(ascii_fold(quota.agent, 12));
    if (!quota.status.empty()) heading += " " + upper(ascii_fold(quota.status, 12));
    return heading;
}

std::vector<std::string> quota_lines(const Quota &quota, bool remaining, int64_t now)
{
    std::vector<std::string> lines;
    if (quota.spend.present && !has_windows(quota)) {
        std::string line = spend_line(quota.spend);
        if (quota.spend.has_percent) line += ", " + format_percent(quota.spend.percent) + "%";
        lines.push_back(ascii_fold(line, 60));
        return lines;
    }
    for (const auto &[name, window] : {std::pair<const char *, const Window *>{"5H", &quota.five_hour},
                                       std::pair<const char *, const Window *>{"7D", &quota.seven_day}}) {
        if (!window->present) continue;
        std::string line = std::string(name) + " " + percent_of(window->used, remaining) +
                           (remaining ? " LEFT" : " USED");
        if (window->has_resets) line += " " + format_duration(window->resets - now);
        lines.push_back(line);
    }
    return lines;
}

Rect quota_band(const Rect &body, size_t index, size_t count)
{
    const int n = static_cast<int>(std::max<size_t>(count, 1));
    const int h = body.h / n;
    return Rect{body.x, body.y + static_cast<int>(index) * h, body.w, h};
}

Rect quota_mascot(const Rect &band, std::string_view agent)
{
    const bool wide = band.w >= 600;
    const int room = wide ? std::min(band.h - 2 * kMargin, band.w / 4)
                          : std::min(band.h / 2 - kMargin, band.w / 3);
    const Mascot mascot = mascot_for(agent, room);
    if (!mascot) return {};
    const int y = wide ? band.y + (band.h - mascot.size) / 2 : band.y + kMargin;
    return Rect{band.x + kMargin, y, mascot.size, mascot.size};
}

Rect quota_bars_area(const Rect &band, std::string_view agent, bool mascots, QuotaStyle style)
{
    const int rows = 2 * quota_pitch(kQuotaScale, style);
    const Rect spot = mascots ? quota_mascot(band, agent) : Rect{};
    if (spot.w > 0 && band.w >= 600) {
        const int x = spot.x + spot.w + 2 * kMargin;
        return Rect{x, band.y + (band.h - rows) / 2, band.x + band.w - kMargin - x, rows};
    }
    // Under the mascot, or under the agent's name written at scale 4.
    const int top = spot.w > 0 ? spot.y + spot.h + kMargin : band.y + kMargin + kFontHeight * 4 + kMargin;
    return Rect{band.x + kMargin, top, band.w - 2 * kMargin, rows};
}

Rect window_bar(const Rect &area, int index, int scale, QuotaStyle style)
{
    const int x = area.x + kNameChars * char_width(scale);
    const int w = std::max(0, area.x + area.w - kFigureChars * char_width(scale) - x);
    return Rect{x, area.y + index * quota_pitch(scale, style), w, kFontHeight * scale + 4};
}

Rect pace_bar(const Rect &area, int index, int scale)
{
    const Rect bar = window_bar(area, index, scale, QuotaStyle::Pace);
    // Level with the pace written beside it, a line under the bar's figures.
    const int h = std::max(8, bar.h * 2 / 5);
    return Rect{bar.x, pace_line_y(bar, scale) + (kFontHeight * scale - h) / 2, bar.w, h};
}

void quota_bars(Canvas &canvas, const Rect &area, const Quota &quota, bool remaining, int64_t now,
                int scale, QuotaStyle style)
{
    if (quota.spend.present && !has_windows(quota)) {
        const Spend &spend = quota.spend;
        const std::string line = spend_row_text(spend, scale, area.w);
        const int fitted = fit(line, scale, area.w);
        text(canvas, area.x, area.y + 2, line.substr(0, static_cast<size_t>(chars_in(area.w, fitted))), fitted);
        if (spend.has_percent) {
            bar_row(canvas, area, 1, scale, "%", spend.percent, format_percent(spend.percent) + "%");
        }
        return;
    }
    if (!quota.status.empty() && !has_windows(quota)) {
        const std::string status = upper(ascii_fold(quota.status, 20));
        text(canvas, area.x, area.y + 2, status, fit(status, scale, area.w));
        return;
    }
    window_row(canvas, area, 0, scale, "5H", quota.five_hour, remaining, now, style);
    window_row(canvas, area, 1, scale, "7D", quota.seven_day, remaining, now, style);
}

void quota_agent(Canvas &canvas, const Rect &band, const Quota &quota, bool remaining, int64_t now,
                 bool mascots, QuotaStyle style)
{
    const Rect spot = mascots ? quota_mascot(band, quota.agent) : Rect{};
    if (spot.w > 0) {
        draw_mascot(canvas, spot.x, spot.y, mascot_for(quota.agent, spot.w));
    } else {
        text(canvas, band.x + kMargin, band.y + kMargin, upper(ascii_fold(quota.agent, 12)), 4);
    }
    // What the figures mean, or why the quota is not current, at the top right.
    std::string right;
    if (!quota.status.empty()) right = upper(ascii_fold(quota.status, 12));
    else if (has_windows(quota)) right = remaining ? "% LEFT" : "% USED";
    if (!right.empty() && has_windows(quota)) {
        text(canvas, band.x + band.w - kMargin - text_width(right, 2), band.y + kMargin, right, 2);
    }
    quota_bars(canvas, quota_bars_area(band, quota.agent, mascots, style), quota, remaining, now, kQuotaScale,
               style);
}

namespace {

// A line of dashes `on` long with `off` between, two pixels thick.
void dashed(Canvas &canvas, int x0, int y0, int x1, int y1, int on, int off)
{
    const double length = std::hypot(x1 - x0, y1 - y0);
    if (length < 1) return;
    for (double d = 0; d < length; d += on + off) {
        const double e = std::min(length, d + on);
        const int ax = x0 + static_cast<int>((x1 - x0) * d / length);
        const int ay = y0 + static_cast<int>((y1 - y0) * d / length);
        const int bx = x0 + static_cast<int>((x1 - x0) * e / length);
        const int by = y0 + static_cast<int>((y1 - y0) * e / length);
        canvas.draw_line(ax, ay, bx, by);
        canvas.draw_line(ax, ay - 1, bx, by - 1);
    }
}

}  // namespace

void burn_graph(Canvas &canvas, const Rect &cell, const Quota &quota, int window,
                const std::vector<BurnPoint> &points, int64_t now)
{
    const Window &w = window == 0 ? quota.five_hour : quota.seven_day;
    const int scale = 2;
    std::string head = upper(ascii_fold(quota.agent, 12)) + (window == 0 ? " 5H" : " 7D");
    if (w.present) head += " " + std::to_string(w.used) + "% USED";
    text(canvas, cell.x, cell.y, head, fit(head, scale, cell.w));
    if (!w.present || !w.has_resets) {
        text(canvas, cell.x, cell.y + kFontHeight * scale + 12, "-", scale);
        return;
    }
    const int64_t length = window_seconds(window);
    const BurnPace pace = pace_of(w, length, now);
    const std::string right = pace_text(pace);
    if (!right.empty()) text(canvas, cell.x + cell.w - text_width(right, scale), cell.y, right, scale);
    const Rect plot{cell.x, cell.y + kFontHeight * scale + 8, cell.w, cell.h - kFontHeight * scale - 8};
    if (plot.w < 40 || plot.h < 30) return;
    canvas.draw_rect(plot.x, plot.y, plot.w, plot.h);
    const int64_t start = w.resets - length;
    const int left = plot.x + 1;
    const int right_x = plot.x + plot.w - 2;
    const int bottom = plot.y + plot.h - 2;
    const int top = plot.y + 1;
    const auto x_of = [&](int64_t t) {
        const int64_t clamped = std::clamp<int64_t>(t, start, w.resets);
        return left + static_cast<int>((right_x - left) * (clamped - start) / length);
    };
    const auto y_of = [&](double used) {
        return bottom - static_cast<int>((bottom - top) * std::clamp(used, 0.0, 100.0) / 100.0);
    };
    // An even burn: dots from the start at 0 to the reset at 100 %.
    for (int k = 0; k <= 40; ++k) {
        const int x = left + (right_x - left) * k / 40;
        const int y = bottom - (bottom - top) * k / 40;
        canvas.fill_rect(std::min(x, right_x - 1), std::max(y - 1, top), 2, 2, GrayLevel::Black);
    }
    // The samples joined in each run, empty across a break in the data, then flat to now.
    int last_x = -1;
    int last_y = 0;
    for (const auto &[first, end] : burn_segments(points)) {
        last_x = -1;
        for (size_t i = first; i < end && points[i].t <= now; ++i) {
            const int x = x_of(points[i].t);
            const int y = y_of(points[i].used);
            if (last_x >= 0) {
                canvas.draw_line(last_x, last_y, x, y);
                canvas.draw_line(last_x, last_y - 1, x, y - 1);
            }
            last_x = x;
            last_y = y;
        }
    }
    const int now_x = x_of(now);
    const int now_y = y_of(w.used);
    if (last_x >= 0) {
        canvas.draw_line(last_x, last_y, now_x, last_y);
        canvas.draw_line(last_x, last_y - 1, now_x, last_y - 1);
        canvas.draw_line(now_x, last_y, now_x, now_y);
    }
    // At the average rate to the reset, or to 100 % with a mark where it runs out.
    if (pace.known && w.used > 0) {
        const int64_t elapsed = now - start;
        const double at_reset = static_cast<double>(w.used) * static_cast<double>(length) / static_cast<double>(elapsed);
        if (at_reset <= 100.0) {
            dashed(canvas, now_x, now_y, right_x, y_of(at_reset), 6, 4);
        } else {
            const int out_x = x_of(start + elapsed * 100 / w.used);
            dashed(canvas, now_x, now_y, out_x, top, 6, 4);
            canvas.fill_rect(std::max(left, out_x - 1), top, 3, std::min(12, bottom - top), GrayLevel::Black);
        }
    }
    // Each step: a triangle pointing down at the sample.
    for (size_t i : burn_steps(points, start, length)) {
        const int x = std::clamp(x_of(points[i].t), left + 5, right_x - 5);
        const int y = std::max(top + 9, y_of(points[i].used) - 4);
        for (int r = 0; r < 6; ++r) canvas.draw_line(x - 5 + r, y - 6 + r, x + 5 - r, y - 6 + r);
    }
}

// The tallest the Clock's time is drawn, in pixels.
constexpr int kClockHeight = 140;

// The tallest the time is drawn on two lines, hours over minutes, in a tall area.
constexpr int kStackedClockHeight = 300;

// The largest the date under the time is drawn, and the share of the area's height that sets it.
constexpr int kDateScale = 7;
constexpr int kDateShare = 60;

// The date as large as the area allows (HUD-021): on one line while that keeps it at least 3x, else
// on two.
Fitted date_fit(const std::string &date, const Rect &area)
{
    const int width = area.w - 2 * kMargin;
    const int scale = std::clamp(area.h / kDateShare, 2, kDateScale);
    const int one = fit(date, scale, width);
    if (one >= std::min(scale, 3)) return Fitted{one, {date}};
    return fit_lines(date, std::min(scale, 3), 2, width, 2);
}

void clock_face(Canvas &canvas, const Rect &area, const std::vector<std::string> &lines)
{
    if (lines.empty()) return;
    const int gap = std::min(30, area.h / 14);
    const int line_gap = 8;
    const Fitted date = lines.size() > 1 ? date_fit(lines[1], area) : Fitted{};
    const int date_lines = static_cast<int>(date.lines.size());
    const int under = date_lines * kFontHeight * date.scale + std::max(0, date_lines - 1) * line_gap;
    const int width = area.w - 2 * kMargin;
    const int height = area.h - kMargin - gap - under;
    // The time in drawn digits (HUD-017), as tall as fits: on one line up to kClockHeight, or, where
    // that makes it at least a quarter taller, hours over minutes.
    const std::string &time = lines[0];
    int big = kClockHeight;
    while (big > kFontHeight && (clock_digits_width(time, big) > width || big > height)) --big;
    const size_t colon = time.find(':');
    std::vector<std::string> rows{time};
    if (colon != std::string::npos) {
        const std::string hours = time.substr(0, colon);
        const std::string minutes = time.substr(colon + 1);
        int stacked = kStackedClockHeight;
        const auto fits = [&](int h) {
            return std::max(clock_digits_width(hours, h), clock_digits_width(minutes, h)) <= width &&
                   2 * h + h / 8 <= height - 2 * kMargin;  // more room above and below
        };
        while (stacked > kFontHeight && !fits(stacked)) --stacked;
        if (stacked * 4 >= big * 5) {
            big = stacked;
            rows = {hours, minutes};
        }
    }
    const int row_gap = big / 8;
    const int block = static_cast<int>(rows.size()) * big + (static_cast<int>(rows.size()) - 1) * row_gap;
    int y = area.y + (area.h - block - gap - under) / 2;
    for (const std::string &row : rows) {
        clock_digits(canvas, area.x + (area.w - clock_digits_width(row, big)) / 2, y, row, big);
        y += big + row_gap;
    }
    y += gap - row_gap;
    for (const std::string &line : date.lines) {
        centered(canvas, area, y, line, date.scale);
        y += kFontHeight * date.scale + line_gap;
    }
}

namespace {

// A ring of thickness `t` inside radius `r` around (cx, cy), filled row by row.
void ring(Canvas &canvas, float cx, float cy, float r, float t)
{
    const float inner = r - t;
    const auto span = [&](int y, float from, float to) {
        const int first = static_cast<int>(std::ceil(from - 0.5f));
        const int last = static_cast<int>(std::floor(to - 0.5f));
        if (first <= last) fill(canvas, Rect{first, y, last - first + 1, 1}, GrayLevel::Black);
    };
    for (int y = static_cast<int>(std::floor(cy - r)); y <= static_cast<int>(std::ceil(cy + r)); ++y) {
        const float v = static_cast<float>(y) + 0.5f - cy;
        if (v * v > r * r) continue;
        const float outer = std::sqrt(r * r - v * v);
        if (v * v >= inner * inner) {
            span(y, cx - outer, cx + outer);
            continue;
        }
        const float hole = std::sqrt(inner * inner - v * v);
        span(y, cx - outer, cx - hole);
        span(y, cx + hole, cx + outer);
    }
}

// A stroke from `from` to `to` times `r` out from the centre, `degrees` clockwise from 12.
void ray(Canvas &canvas, const Dial &dial, float degrees, float from, float to, float radius)
{
    constexpr float kPi = 3.14159265f;
    const float s = std::sin(degrees * kPi / 180);
    const float c = std::cos(degrees * kPi / 180);
    const float r = static_cast<float>(dial.r);
    stroke(canvas, dial.cx + from * r * s, dial.cy - from * r * c, dial.cx + to * r * s, dial.cy - to * r * c,
           radius);
}

}  // namespace

Dial analog_face(Canvas &canvas, const Rect &area, const std::optional<CivilTime> &time, const std::string &date)
{
    const int gap = std::min(30, area.h / 14);
    constexpr int line_gap = 8;
    const Fitted fitted = date_fit(date, area);
    const int lines = static_cast<int>(fitted.lines.size());
    const int under = lines * kFontHeight * fitted.scale + std::max(0, lines - 1) * line_gap;
    const int size = std::min(area.w - 2 * kMargin, area.h - 2 * kMargin - gap - under);
    if (size < 8) return {};
    Dial dial;
    dial.r = size / 2;
    dial.cx = area.x + area.w / 2;
    dial.cy = area.y + (area.h - (2 * dial.r + gap + under)) / 2 + dial.r;
    const float r = static_cast<float>(dial.r);
    // The circle, then the ticks a ring's width inside it: 8 % of the radius, 16 % at 12, 3, 6, 9.
    const float t = std::max(3.0f, r / 25);
    ring(canvas, static_cast<float>(dial.cx), static_cast<float>(dial.cy), r, t);
    const float tip = 1 - 2 * t / r;
    for (int i = 0; i < 12; ++i) {
        const bool quarter = i % 3 == 0;
        ray(canvas, dial, static_cast<float>(i * 30), tip - (quarter ? 0.16f : 0.08f), tip,
            quarter ? t * 0.7f : t / 2);
    }
    if (time) {
        const float minutes = static_cast<float>(time->minute);
        const float hours = static_cast<float>(time->hour % 12) + minutes / 60;
        ray(canvas, dial, hours * 30, 0, 0.5f, std::max(2.0f, r / 22));
        ray(canvas, dial, minutes * 6, 0, 0.66f, std::max(1.5f, r / 34));
    }
    // The centre the hands turn on.
    stroke(canvas, static_cast<float>(dial.cx), static_cast<float>(dial.cy), static_cast<float>(dial.cx),
           static_cast<float>(dial.cy), std::max(3.0f, r / 14));
    int y = dial.cy + dial.r + gap;
    for (const std::string &line : fitted.lines) {
        centered(canvas, area, y, line, fitted.scale);
        y += kFontHeight * fitted.scale + line_gap;
    }
    return dial;
}

void time_face(Canvas &canvas, const Rect &area, const std::optional<WallTime> &time, int view)
{
    const std::vector<std::string> lines = clock_lines(time);
    if (view == kAnalogView) analog_face(canvas, area, local_time(time), lines[1]);
    else clock_face(canvas, area, lines);
}

int weather_now_width(const std::string &temperature, int scale)
{
    return kFontHeight * scale * 8 / 5 + kMargin + big_temperature_width(temperature, scale);
}

int weather_now_height(int scale) { return kFontHeight * scale * 8 / 5; }

int weather_now(Canvas &canvas, const Rect &area, int y, int code, const std::string &temperature, int scale)
{
    const int icon = weather_now_height(scale);
    const int width = weather_now_width(temperature, scale);
    const int x = area.x + (area.w - width) / 2;
    weather_icon(canvas, x, y, icon, code);
    big_temperature(canvas, x + icon + kMargin, y + (icon - kFontHeight * scale) / 2, temperature, scale);
    return icon;
}

void weather_face(Canvas &canvas, const Rect &area, const Device &device, int64_t local_ms)
{
    const WeatherState &state = device.weather;
    const std::vector<std::string> lines = weather_lines(state, device.provisioned, local_ms, 0);
    int y = area.y + kMargin;
    const int width = area.w - 2 * kMargin;
    if (device.provisioned && state.city && state.weather && lines.size() > 2) {
        // Under the symbol and temperature: the word, the range, the wind, the room half a line apart,
        // the age when old, small; a range too wide for one line goes on two (HUD-017).
        std::vector<std::string> rest;
        for (size_t i = 2; i < lines.size(); ++i) {
            if (lines[i] == "OPEN-METEO.COM") continue;
            const size_t bullet = lines[i].find(kBullet);
            if (bullet != std::string::npos && text_width(lines[i], 2) > width + kFontSpacing * 2) {
                rest.push_back(lines[i].substr(0, bullet - 1));
                rest.push_back(lines[i].substr(bullet + 2));
            } else if (lines[i].rfind("WIND ", 0) == 0 && !rest.empty() &&
                       rest.back().find(kBullet) != std::string::npos &&
                       text_width(rest.back() + "  " + lines[i], 2) <= width + kFontSpacing * 2) {
                // The wind after the range when both fit on one line, so the symbol and
                // temperature get its height (the owner, 2026-12-07, HUD-057).
                rest.back() += "  " + lines[i];
            } else {
                rest.push_back(lines[i]);
            }
        }
        // The age is a note: the smallest text on a short line, so the symbol and temperature keep the
        // height (the owner, 2026-12-07, HUD-057).
        const auto small = [](const std::string &line) { return line.rfind("UPDATED ", 0) == 0; };
        const auto line_height = [&](const std::string &line) { return kFontHeight * (small(line) ? 1 : 2) + 6; };
        const auto height_of = [&](const std::vector<std::string> &all) {
            int total = 0;
            for (const std::string &line : all) total += line_height(line);
            return total;
        };
        // No city: the Weather page has it, and the block needs the height (the owner, 2026-12-04).
        const int apart = kFontHeight * 2 / 2;  // half the text height before the room
        const int free = area.y + area.h - kMargin - y - apart;
        // Drop lines from the end before the symbol and temperature get smaller than scale 3.
        while (rest.size() > 1 && weather_now_height(3) + kMargin + height_of(rest) > free) rest.pop_back();
        const int below = height_of(rest);
        int scale = 8;
        while (scale > 2 && (weather_now_width(lines[1], scale) > width ||
                             weather_now_height(scale) + kMargin + below > free))
            --scale;
        y += std::max(0, (free - weather_now_height(scale) - kMargin - below) / 2);
        y += weather_now(canvas, area, y, state.weather->code, lines[1], scale) + kMargin;
        for (const std::string &line : rest) {
            if (line.rfind("ROOM ", 0) == 0) y += apart;
            centered(canvas, area, y, line, small(line) ? 1 : 2);
            y += line_height(line);
        }
        return;
    }
    // What to do: the lines wrapped small, without the source.
    for (const std::string &line : lines) {
        if (line == "OPEN-METEO.COM") continue;
        if (y + kFontHeight * 2 > area.y + area.h) break;
        y = paragraph(canvas, area, y, line, 2) + 8;
    }
}

}  // namespace hud
