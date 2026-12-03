#include "render.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <string>
#include <vector>

#include "clock.h"
#include "dashboard.h"
#include "font.h"
#include "mascot.h"
#include "text.h"
#include "weather.h"

namespace hud {

namespace {

constexpr int kMargin = 16;
// Below this width a page is laid out for portrait.
constexpr int kNarrowBelow = 600;
// Room kept under the rows for "+N MORE".
constexpr int kFooter = 60;

int text_width(const std::string &text, int scale)
{
    return static_cast<int>(text.size()) * (kFontWidth + kFontSpacing) * scale;
}

// The largest scale up to `scale` at which `text` fits `width`, at least 1.
int fit(const std::string &text, int scale, int width)
{
    while (scale > 1 && text_width(text, scale) > width) --scale;
    return scale;
}

void text(Canvas &canvas, int x, int y, const std::string &value, int scale,
          GrayLevel color = GrayLevel::Black)
{
    canvas.draw_text(x, y, value.c_str(), static_cast<uint8_t>(scale), color);
}

// One line centred in `area` at `y`, made smaller if it would not fit.
void centered(Canvas &canvas, const Rect &area, int y, const std::string &value, int scale,
              GrayLevel color = GrayLevel::Black)
{
    scale = fit(value, scale, area.w - 2 * kMargin);
    text(canvas, area.x + (area.w - text_width(value, scale)) / 2, y, value, scale, color);
}

// `value` broken into lines of at most `per_line` characters, at spaces where it can.
std::vector<std::string> lines_of(const std::string &value, int per_line)
{
    std::vector<std::string> lines;
    std::string line;
    size_t start = 0;
    while (start <= value.size()) {
        size_t end = value.find(' ', start);
        if (end == std::string::npos) end = value.size();
        std::string word = value.substr(start, end - start);
        if (word.size() > static_cast<size_t>(per_line)) word.resize(static_cast<size_t>(per_line));
        if (!line.empty() && static_cast<int>(line.size() + 1 + word.size()) > per_line) {
            lines.push_back(line);
            line.clear();
        }
        line += (line.empty() ? "" : " ") + word;
        start = end + 1;
    }
    if (!line.empty()) lines.push_back(line);
    return lines;
}

int chars_in(int width, int scale)
{
    return std::max(1, width / ((kFontWidth + kFontSpacing) * scale));
}

// Words wrapped to `area`'s width, each line centred; returns the y below the last line.
int paragraph(Canvas &canvas, const Rect &area, int y, const std::string &value, int scale)
{
    for (const std::string &line : lines_of(value, chars_in(area.w - 2 * kMargin, scale))) {
        centered(canvas, area, y, line, scale);
        y += (kFontHeight + 4) * scale;
    }
    return y;
}

// fill_rect, but whole bytes (four pixels) at a time: Seeed's fill_rect sets pixel by pixel, which
// on the device made a page take a third of a second.
void fill(Canvas &canvas, const Rect &rect, GrayLevel color)
{
    const int x0 = std::max(0, rect.x);
    const int y0 = std::max(0, rect.y);
    const int x1 = std::min<int>(canvas.width(), rect.x + rect.w);
    const int y1 = std::min<int>(canvas.height(), rect.y + rect.h);
    if (x0 >= x1 || y0 >= y1 || canvas.data() == nullptr) return;
    const int first = (x0 + 3) / 4;  // First whole byte.
    const int last = x1 / 4;         // One past the last whole byte.
    const uint8_t packed = static_cast<uint8_t>((static_cast<uint8_t>(color) & 3) * 0x55);
    for (int y = y0; y < y1; ++y) {
        const size_t row = static_cast<size_t>(y) * canvas.stride();
        // A row the buffer does not hold in full goes pixel by pixel, which stops at its end.
        if (first >= last || row + static_cast<size_t>(last) > canvas.capacity()) {
            for (int x = x0; x < x1; ++x) canvas.draw_pixel(x, y, color);
            continue;
        }
        for (int x = x0; x < first * 4; ++x) canvas.draw_pixel(x, y, color);
        std::memset(canvas.data() + row + first, packed,
                    static_cast<size_t>(last - first));
        for (int x = last * 4; x < x1; ++x) canvas.draw_pixel(x, y, color);
    }
}

// --- status bar: like the stock firmware, white, the link at the left and the battery at the right

constexpr int kIconWidth = 36;
constexpr int kIconHeight = 28;

void disc(Canvas &canvas, int cx, int cy, int r, GrayLevel ink = GrayLevel::Black)
{
    for (int y = -r; y <= r; ++y)
        for (int x = -r; x <= r; ++x)
            if (x * x + y * y <= r * r) canvas.draw_pixel(cx + x, cy + y, ink);
}

// A line three pixels wide.
void stroke(Canvas &canvas, int x0, int y0, int x1, int y1, GrayLevel ink = GrayLevel::Black)
{
    for (int d = -1; d <= 1; ++d) {
        canvas.draw_line(x0 + d, y0, x1 + d, y1, ink);
        canvas.draw_line(x0, y0 + d, x1, y1 + d, ink);
    }
}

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

void status_bar(Canvas &canvas, const Rect &area, const HudState &state, Transport transport,
                int64_t local_ms, const Power &power, const Device &device)
{
    fill(canvas, Rect{area.x, area.y, area.w, kStatusBarHeight}, GrayLevel::White);
    fill(canvas, Rect{area.x, area.y + kStatusBarHeight - 2, area.w, 2}, GrayLevel::Black);
    constexpr int kScale = 2;
    const int middle = area.y + (kStatusBarHeight - 2) / 2;
    const int text_y = middle - kFontHeight * kScale / 2;

    // Left: the link, then STALE when nothing arrived for stale_after.
    int x = area.x + kMargin;
    const int icon_y = middle - kIconHeight / 2;
    if (transport == Transport::WiFi) {
        wifi_icon(canvas, x, icon_y);
        x += kIconWidth + 12;
    } else if (transport == Transport::Usb) {
        usb_icon(canvas, x, icon_y);
        x += kIconWidth + 12;
    } else {
        const std::string none = "NO LINK";
        text(canvas, x, text_y, none, kScale);
        x += text_width(none, kScale) + 12;
    }
    if (state.freshness(local_ms) == Freshness::Stale) {
        text(canvas, x, text_y, "STALE " + format_duration(state.silent_ms(local_ms) / 1000), kScale);
    }

    // Middle: the time, HH:MM, when it is known (HUD-015).
    if (const auto time = wall_time(state, device.clock, device.utc_offset, local_ms)) {
        const std::string hhmm = clock_lines(time).front();
        text(canvas, area.x + (area.w - text_width(hhmm, kScale)) / 2, text_y, hhmm, kScale);
    }

    // Right: the charge, the battery before it, and a bolt on external power.
    const std::string charge =
        power.percent >= 0 ? std::to_string(std::min(power.percent, 100)) + "%" : "--%";
    int right = area.x + area.w - kMargin - text_width(charge, kScale);
    text(canvas, right, text_y, charge, kScale);
    right -= 8 + 38;
    battery_icon(canvas, right, middle - 10, power.percent);
    if (power.external) bolt_icon(canvas, right - 6 - 12, middle - 11);
}

void badge(Canvas &canvas, int x, int y, State state, GrayLevel ink)
{
    constexpr int kSize = 32;
    switch (state) {
    case State::NeedsYou:
        canvas.fill_rect(x, y, kSize, kSize, ink);
        break;
    case State::Working:
        canvas.draw_rect(x, y, kSize, kSize, ink);
        canvas.fill_rect(x + 8, y + 8, kSize - 16, kSize - 16, ink);
        break;
    case State::Done:
        canvas.draw_rect(x, y, kSize, kSize, ink);
        canvas.draw_rect(x + 1, y + 1, kSize - 2, kSize - 2, ink);
        break;
    case State::Idle:
        canvas.draw_rect(x, y, kSize, kSize, ink);
        break;
    }
}

bool narrow(const Rect &area)
{
    return area.w < kNarrowBelow;
}

int row_height(const Rect &area)
{
    return narrow(area) ? kNarrowRowHeight : kRowHeight;
}

// One session in `row`: badge, agent and state on the first line; the label beside them when
// there is room, else on a second line.
void session_row(Canvas &canvas, const Rect &row, const Session &session, int64_t now,
                 GrayLevel ink, bool labels = true)
{
    constexpr int kChar = (kFontWidth + kFontSpacing) * 3;
    badge(canvas, row.x + kMargin, row.y + 14, session.state, ink);
    const std::string agent = upper(ascii_fold(session.harness, 8));
    text(canvas, row.x + 64, row.y + 20, agent, 3, ink);
    const std::string right =
        std::string(state_word(session.state)) + " " + format_duration(now - session.since);
    const int right_x = row.x + row.w - kMargin - text_width(right, 3);
    text(canvas, right_x, row.y + 20, right, 3, ink);
    if (session_label(session).empty() || !labels) return;
    if (narrow(row)) {
        const int chars = (row.w - 64 - kMargin) / kChar;
        text(canvas, row.x + 64, row.y + 56, ascii_fold(session_label(session), chars), 3, ink);
    } else {
        const int label_x = row.x + 230;
        const int chars = std::min(20, (right_x - kMargin - label_x) / kChar);
        if (chars > 0) text(canvas, label_x, row.y + 20, ascii_fold(session_label(session), chars), 3, ink);
    }
}

void footer_more(Canvas &canvas, const Rect &area, int y, size_t hidden, GrayLevel ink)
{
    if (hidden == 0) return;
    char line[32];
    std::snprintf(line, sizeof line, "+%u MORE", static_cast<unsigned>(hidden));
    text(canvas, area.x + kMargin, y, line, 3, ink);
}

void sessions(Canvas &canvas, const Rect &body, const Snapshot &snapshot, int64_t now, bool labels)
{
    if (snapshot.sessions.empty() && snapshot.more == 0) {
        centered(canvas, body, body.y + body.h / 2 - 20, "NO SESSIONS", 5);
        return;
    }
    const int height = row_height(body);
    const size_t rows = static_cast<size_t>(std::max(0, (body.h - kFooter) / height));
    const size_t shown = std::min(snapshot.sessions.size(), rows);
    for (size_t i = 0; i < shown; ++i) {
        const Rect row{body.x, body.y + static_cast<int>(i) * height, body.w, height};
        session_row(canvas, row, snapshot.sessions[i], now, GrayLevel::Black, labels);
        canvas.draw_line(row.x + kMargin, row.y + height - 1, row.x + row.w - kMargin,
                         row.y + height - 1);
    }
    footer_more(canvas, body, body.y + static_cast<int>(rows) * height + 20,
                snapshot.sessions.size() - shown + snapshot.more, GrayLevel::Black);
}

void needs_you(Canvas &canvas, const Rect &body, const Snapshot &snapshot, int64_t now)
{
    fill(canvas, body, GrayLevel::Black);
    centered(canvas, body, body.y + 24, "NEEDS YOU", 8, GrayLevel::White);
    const int height = row_height(body);
    const int top = body.y + 110;
    const int rows = std::max(0, (body.y + body.h - kFooter - top) / height);
    int row = 0;
    size_t waiting = 0;
    for (const Session &session : snapshot.sessions) {
        if (session.state != State::NeedsYou) continue;
        ++waiting;
        if (row >= rows) continue;
        session_row(canvas, Rect{body.x, top + row * height, body.w, height}, session, now,
                    GrayLevel::White);
        ++row;
    }
    footer_more(canvas, body, top + rows * height + 20, waiting - static_cast<size_t>(row),
                GrayLevel::White);
}

// One row of the quota block: a name, a bar filled to `percent` and the figure after it.
void quota_row(Canvas &canvas, const Rect &area, int y, const char *name, double percent,
               const std::string &figure)
{
    const int bar_x = area.x + kQuotaBarX;
    const int bar_w = std::min(kQuotaBarWidth, area.w - kQuotaBarX - 104);
    text(canvas, area.x + kMargin + 24, y + 8, name, 3);
    canvas.draw_rect(bar_x, y, bar_w, 36);
    const double clamped = std::min(100.0, std::max(0.0, percent));
    fill(canvas, Rect{bar_x + 2, y + 2, static_cast<int>((bar_w - 4) * clamped / 100), 32},
         GrayLevel::Black);
    const int scale = fit(figure, 3, area.x + area.w - kMargin - (bar_x + bar_w + 16));
    text(canvas, bar_x + bar_w + 16, y + 8, figure, scale);
}

void quota_bar(Canvas &canvas, const Rect &area, int y, const char *name, const Window &window,
               bool remaining, int64_t now)
{
    if (!window.present) {
        text(canvas, area.x + kMargin + 24, y + 8, name, 3);
        text(canvas, area.x + kQuotaBarX, y + 8, "-", 3);
        return;
    }
    const int shown = remaining ? 100 - window.used : window.used;
    char percent[8];
    std::snprintf(percent, sizeof percent, "%d%%", shown);
    quota_row(canvas, area, y, name, shown, percent);
    if (window.has_resets) {
        text(canvas, area.x + kQuotaBarX, y + 44,
             "resets in " + format_duration(window.resets - now), 2);
    }
}

// The tray's spend line, `ENTERPRISE: spend 0.74 / 100.00 USD`, wrapped to two lines, and its
// percentage as a bar.
void spend_lines(Canvas &canvas, const Rect &area, int y, const Spend &spend)
{
    std::string line = spend.plan + ": " + spend.kind + " " + spend.used + " / " + spend.limit;
    if (!spend.currency.empty()) line += " " + spend.currency;
    const int x = area.x + kMargin + 24;
    const auto lines = lines_of(ascii_fold(line, 120), chars_in(area.x + area.w - kMargin - x, 3));
    for (size_t i = 0; i < lines.size() && i < 2; ++i) {
        text(canvas, x, y + static_cast<int>(i) * 30, lines[i], 3);
    }
    if (spend.has_percent) {
        quota_row(canvas, area, y + 68, "%", spend.percent, format_percent(spend.percent) + "%");
    }
}

// One agent: its name, its status or what the figures mean on the right, then its windows or its
// spend line.
void quota_block(Canvas &canvas, const Rect &body, int y, const Quota &q, bool remaining,
                 int64_t now)
{
    text(canvas, body.x + kMargin, y, upper(ascii_fold(q.agent, 12)), 4);
    const bool windows = q.five_hour.present || q.seven_day.present;
    std::string right;
    if (!q.status.empty()) right = upper(ascii_fold(q.status, 12));
    else if (!q.spend.present) right = remaining ? "% LEFT" : "% USED";
    if (!right.empty()) {
        const int room = body.w / 2 - kMargin;
        const int scale = fit(right, 3, room);
        text(canvas, body.x + body.w - kMargin - text_width(right, scale), y + 4, right, scale);
    }
    if (q.spend.present && !windows) {
        spend_lines(canvas, body, y + 44, q.spend);
    } else if (windows || q.status.empty()) {
        quota_bar(canvas, body, y + 44, "5H", q.five_hour, remaining, now);
        quota_bar(canvas, body, y + 112, "7D", q.seven_day, remaining, now);
    }
}

void quota(Canvas &canvas, const Rect &body, const Snapshot &snapshot, int64_t now)
{
    if (snapshot.usage.empty()) {
        centered(canvas, body, body.y + body.h / 2 - 20, "NO QUOTA YET", 5);
        return;
    }
    int y = body.y + 16;
    for (size_t i = 0; i < snapshot.usage.size() && i < 2; ++i) {
        quota_block(canvas, body, y, snapshot.usage[i], snapshot.show_remaining, now);
        y += 200;
    }
}

// A title with an explanation under it, a third of the way down `body`.
void notice(Canvas &canvas, const Rect &body, const char *title, int scale,
            std::initializer_list<const char *> lines)
{
    int y = body.y + body.h * 3 / 10;
    centered(canvas, body, y, title, scale);
    y += kFontHeight * scale + 40;
    for (const char *line : lines) y = paragraph(canvas, body, y, line, 2) + 8;
}

// The first session (waiting ones come first) with its mascot, what it does and for how long, and
// how many others wait.
void agent(Canvas &canvas, const Rect &area, const Rect &body, const Snapshot &snapshot, int64_t now,
           bool mascots, int view)
{
    if (snapshot.sessions.empty()) {
        centered(canvas, body, body.y + body.h / 2 - 20, "NO SESSIONS", 5);
        if (snapshot.more > 0) {
            centered(canvas, body, body.y + body.h / 2 + 40,
                     "+" + std::to_string(snapshot.more) + " NOT SENT", 3);
        }
        return;
    }
    const Session &first = snapshot.sessions.front();
    const Rect spot = mascots ? agent_mascot(area, first.harness, view) : Rect{};
    if (spot.w > 0) draw_mascot(canvas, spot.x, spot.y, mascot_for(first.harness, spot.w));
    Rect words = body;
    if (spot.w > 0 && narrow(area)) {
        words.y = spot.y + spot.h;
        words.h = body.y + body.h - words.y;
    } else if (spot.w > 0) {
        words.x = spot.x + spot.w;
        words.w = body.x + body.w - words.x;
    }
    size_t others = 0;
    for (size_t i = 1; i < snapshot.sessions.size(); ++i) {
        others += snapshot.sessions[i].state == State::NeedsYou;
    }
    std::vector<std::pair<std::string, int>> lines = {
        {upper(ascii_fold(first.harness, 12)), 6},
        {std::string(state_word(first.state)) + " " + format_duration(now - first.since), 4},
    };
    if (!session_label(first).empty()) lines.emplace_back(ascii_fold(session_label(first), 24), 3);
    if (others > 0) lines.emplace_back("+" + std::to_string(others) + " MORE WAITING", 3);
    int height = 0;
    for (const auto &[line, scale] : lines) height += kFontHeight * scale + 20;
    int y = words.y + std::max(kMargin, (words.h - height) / 2);
    const int x = words.x + 2 * kMargin;
    for (const auto &[line, scale] : lines) {
        const int fitted = fit(line, scale, words.x + words.w - kMargin - x);
        text(canvas, x, y, line, fitted);
        y += kFontHeight * scale + 20;
    }
}

// --- Home, the launcher (HUD-012): 48 x 48 icons drawn in `ink` -------------------------------

constexpr int kIcon = 48;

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

void ring(Canvas &canvas, int cx, int cy, int outer, int inner, GrayLevel ink)
{
    for (int dy = -outer; dy <= outer; ++dy)
        for (int dx = -outer; dx <= outer; ++dx) {
            const int d2 = dx * dx + dy * dy;
            if (d2 <= outer * outer && d2 >= inner * inner) canvas.draw_pixel(cx + dx, cy + dy, ink);
        }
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
    case Page::Quota: return "QUOTA";
    case Page::Clock: return "CLOCK";
    case Page::Weather: return "WEATHER";
    case Page::Settings: return "SETTINGS";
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

void settings_page(Canvas &canvas, const Rect &body, const HudState &state,
                   const std::vector<std::string> &lines)
{
    int y = body.y + 16;
    text(canvas, body.x + kMargin, y, "SETTINGS", 4);
    y += kFontHeight * 4 + 24;
    const std::string problem = problem_line(state);
    if (!problem.empty()) {
        const Rect box{body.x + kMargin, y, body.w - 2 * kMargin, 0};
        const int bottom = paragraph(canvas, Rect{box.x, y + 12, box.w, 0}, y + 12, problem, 2);
        canvas.draw_rect(box.x, y, box.w, bottom - y + 4);
        canvas.draw_rect(box.x + 1, y + 1, box.w - 2, bottom - y + 2);
        y = bottom + 24;
    }
    // The items first, then a gap, then what Settings tells about the links.
    for (size_t i = 0; i < lines.size(); ++i) {
        if (i == static_cast<size_t>(kSettingItems)) y += 16;
        const int scale = fit(lines[i], 3, body.w - 2 * kMargin);
        text(canvas, body.x + kMargin, y, lines[i], scale);
        y += kFontHeight * 3 + 16;
    }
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
// Above the keys: the typed name and the search's state.
constexpr int kCityTop = 110;
// Above the listed cities: the title.
constexpr int kListTop = 70;

bool contains(const Rect &r, int x, int y) { return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h; }

}  // namespace

Rect city_key(const Rect &area, int i)
{
    // The letters and SPACE in a grid (9 across in landscape, 6 in portrait), then DEL, SEARCH,
    // CLEAR and BACK in a row of their own.
    const int columns = area.w >= area.h ? 9 : 6;
    const int grid_rows = (kSpaceKey + 1 + columns - 1) / columns;
    const int top = area.y + kStatusBarHeight + kCityTop;
    const int height = (area.y + area.h - kMargin - top - grid_rows * kKeyGap) / (grid_rows + 1);
    const int inner = area.w - 2 * kMargin;
    if (i <= kSpaceKey) {
        const int width = (inner - (columns - 1) * kKeyGap) / columns;
        return Rect{area.x + kMargin + (i % columns) * (width + kKeyGap), top + (i / columns) * (height + kKeyGap),
                    width, height};
    }
    const int width = (inner - 3 * kKeyGap) / 4;
    return Rect{area.x + kMargin + (i - kDeleteKey) * (width + kKeyGap), top + grid_rows * (height + kKeyGap), width,
                height};
}

Rect city_row(const Rect &area, int i)
{
    const int top = area.y + kStatusBarHeight + kListTop;
    const int height = (area.y + area.h - top - kFontHeight * 2 - 2 * kMargin) / kCitiesListed;
    return Rect{area.x + kMargin, top + i * height, area.w - 2 * kMargin, height - kKeyGap};
}

int tap_target(const View &view, const Rect &area, int x, int y)
{
    if (view.page == Page::Home && !view.takeover) return home_tile_at(area, x, y);
    if (!view.city || view.takeover) return -1;
    const int count = view.listing ? kCitiesListed : kCityKeyCount;
    for (int i = 0; i < count; ++i) {
        if (contains(view.listing ? city_row(area, i) : city_key(area, i), x, y)) return i;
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

std::vector<std::string> home_hints(const HudState &state, Transport transport)
{
    std::vector<std::string> hints(kTileCount);
    // Each hint goes to its page's tile, wherever the order puts it.
    const auto hint = [&](Page page) -> std::string & {
        for (int i = 0; i < kTileCount; ++i) {
            if (kTiles[i] == page) return hints[static_cast<size_t>(i)];
        }
        return hints[0];
    };
    hint(Page::Settings) = transport == Transport::Usb    ? "USB"
                            : transport == Transport::WiFi ? "WI-FI"
                                                           : "NO LINK";
    const Snapshot *snapshot = state.snapshot();
    if (snapshot == nullptr) return hints;
    if (!snapshot->sessions.empty()) {
        const Session &first = snapshot->sessions.front();
        hint(Page::Agent) = upper(ascii_fold(first.harness, 8)) + " " + state_word(first.state);
    }
    const size_t total = snapshot->sessions.size() + snapshot->more;
    hint(Page::Dashboard) = std::to_string(total) + (total == 1 ? " SESSION" : " SESSIONS");
    const auto waiting = std::count_if(snapshot->sessions.begin(), snapshot->sessions.end(),
                                       [](const Session &s) { return s.state == State::NeedsYou; });
    hint(Page::Sessions) = std::to_string(waiting) + " WAITS";
    if (!snapshot->usage.empty()) {
        const Quota &q = snapshot->usage.front();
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
    const int body_y = area.y + kStatusBarHeight;
    if (narrow(area)) {
        return Rect{area.x + (area.w - mascot.size) / 2, body_y + kMargin, mascot.size, mascot.size};
    }
    const int body_h = area.h - kStatusBarHeight;
    return Rect{area.x + kMargin, body_y + (body_h - mascot.size) / 2, mascot.size, mascot.size};
}

namespace {

void home(Canvas &canvas, const Rect &area, const HudState &state, Transport transport, int selected)
{
    constexpr int char_width = kFontWidth + kFontSpacing;
    const std::vector<std::string> hints = home_hints(state, transport);
    for (int i = 0; i < kTileCount; ++i) {
        const Rect t = home_tile(area, i);
        const GrayLevel ink = GrayLevel::Black;
        for (int k = 0; k < 3; ++k) canvas.draw_rect(t.x + k, t.y + k, t.w - 2 * k, t.h - 2 * k);
        // The selected tile: a bar five times the frame's width down its right side (HUD-015).
        if (i == selected) fill(canvas, Rect{t.x + t.w - 15, t.y, 15, t.h}, GrayLevel::Black);
        constexpr int kPad = 10;
        tile_icon(canvas, kTiles[i], t.x + kPad + 4, t.y + kPad + 4, ink);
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
    // The free slot after the last tile names a problem, if there is one.
    const char *problem = state.problem() == Problem::UpdateFirmware ? "UPDATE FIRMWARE"
                          : state.problem() == Problem::Reprovision  ? "TOKEN REFUSED"
                          : state.snapshot() == nullptr               ? "NO DATA YET"
                                                                      : "";
    if (*problem != '\0') {
        const Rect slot = home_tile(area, kTileCount);
        const int scale = fit(problem, 3, slot.w - 28);
        text(canvas, slot.x + 14, slot.y + slot.h / 2 - kFontHeight * scale / 2, problem, scale);
    }
}

}  // namespace

// The time large with the date and zone under it, or (second view) when each quota window resets.
void clock_page(Canvas &canvas, const Rect &body, const HudState &state, int64_t local_ms,
                const Device &device)
{
    if (device.prefs.view(Page::Clock) == 1) {
        std::vector<std::string> lines = reset_lines(state, local_ms);
        if (lines.empty()) lines.push_back("NO QUOTA RESETS");
        int y = body.y + 2 * kMargin;
        centered(canvas, body, y, "RESETS", 4);
        y += kFontHeight * 4 + 30;
        for (const std::string &line : lines) {
            if (y + kFontHeight * 3 > body.y + body.h) break;
            centered(canvas, body, y, line, 3);
            y += kFontHeight * 3 + 16;
        }
        return;
    }
    const std::vector<std::string> lines =
        clock_lines(wall_time(state, device.clock, device.utc_offset, local_ms));
    const int big = fit(lines[0], 16, body.w - 2 * kMargin);
    const int under = lines.size() > 2 ? kFontHeight * 4 + 20 + kFontHeight * 3 : kFontHeight * 4;
    int y = body.y + (body.h - kFontHeight * big - 30 - under) / 2;
    centered(canvas, body, y, lines[0], big);
    y += kFontHeight * big + 30;
    centered(canvas, body, y, lines[1], 4);
    if (lines.size() > 2) centered(canvas, body, y + kFontHeight * 4 + 20, lines[2], 3);
}

// A weather symbol `size` pixels across at (x, y) for a WMO code: a sun, a cloud, and drops, flakes,
// fog lines or a bolt.
void weather_icon(Canvas &canvas, int x, int y, int size, int code)
{
    const int u = size / 12;  // one unit of the 12 x 12 design
    const bool sun = code >= 0 && code <= 2;
    const bool cloud = code != 0;
    if (sun) {
        const int cx = cloud ? x + 8 * u : x + 6 * u;
        const int cy = cloud ? y + 4 * u : y + 6 * u;
        const int r = cloud ? 2 * u + u / 2 : 3 * u;
        disc(canvas, cx, cy, r);
        const int ray = r + u + u / 2;
        for (const int k : {0, 1, 2, 3, 4, 5, 6, 7}) {
            static const int dx[] = {0, 7, 10, 7, 0, -7, -10, -7};
            static const int dy[] = {-10, -7, 0, 7, 10, 7, 0, -7};
            disc(canvas, cx + dx[k] * ray / 10, cy + dy[k] * ray / 10, u / 2 + 1);
        }
    }
    if (cloud) {
        const int base = y + 7 * u;
        // A white edge first, so a sun behind stays apart from the cloud.
        if (sun) {
            disc(canvas, x + 4 * u, base, 2 * u + u / 2, GrayLevel::White);
            disc(canvas, x + 6 * u + u / 2, base - u, 3 * u + u / 2, GrayLevel::White);
            disc(canvas, x + 9 * u, base, 2 * u + u / 2, GrayLevel::White);
        }
        disc(canvas, x + 4 * u, base, 2 * u);
        disc(canvas, x + 6 * u + u / 2, base - u, 3 * u);
        disc(canvas, x + 9 * u, base, 2 * u);
        fill(canvas, Rect{x + 4 * u, base, 5 * u, 2 * u}, GrayLevel::Black);
    }
    const int below = y + 10 * u;
    const bool fog = code == 45 || code == 48;
    const bool snow = (code >= 71 && code <= 77) || code == 85 || code == 86;
    const bool storm = code >= 95;
    const bool wet = (code >= 51 && code <= 67) || (code >= 80 && code <= 82);
    for (const int k : {0, 1, 2}) {
        const int px = x + (3 + 3 * k) * u;
        if (fog) fill(canvas, Rect{x + 2 * u, below + k * u - u / 2, 8 * u, u / 2 + 1}, GrayLevel::Black);
        if (snow) disc(canvas, px, below + u / 2 + (k % 2) * u, u * 3 / 4 + 1);
        if (wet) {
            // Slanted drops: three short steps down and to the left.
            for (const int step : {0, 1, 2}) {
                fill(canvas, Rect{px - step * u / 3, below + (k % 2) * u / 2 + step * u * 2 / 3, u * 2 / 3 + 1, u * 2 / 3 + 1},
                     GrayLevel::Black);
            }
        }
    }
    if (storm) {
        // A bolt: down, a step to the left, down again.
        fill(canvas, Rect{x + 6 * u, below - u, u + u / 2, 2 * u}, GrayLevel::Black);
        fill(canvas, Rect{x + 4 * u + u / 2, below + u / 2, 3 * u, u}, GrayLevel::Black);
        fill(canvas, Rect{x + 4 * u + u / 2, below + u / 2, u + u / 2, 2 * u + u / 2}, GrayLevel::Black);
    }
}

// A temperature written large with a degree ring before its C.
void big_temperature(Canvas &canvas, int x, int y, const std::string &value, int scale)
{
    const std::string number = value.substr(0, value.size() - 1);  // "6C" without the "C"
    text(canvas, x, y, number, scale);
    const int ring_x = x + text_width(number, scale) + scale;
    ring(canvas, ring_x + scale, y + scale + scale / 2, scale + scale / 2, scale / 2 + 1, GrayLevel::Black);
    text(canvas, ring_x + 3 * scale, y, "C", scale);
}

// The Weather page: the city, then now (the symbol and the temperature large, the word, today's
// range, the wind) or the next days; the room; the age when old; the source.
void weather_page(Canvas &canvas, const Rect &body, const Device &device, int64_t local_ms)
{
    const WeatherState &state = device.weather;
    const int view = device.prefs.view(Page::Weather);
    const std::vector<std::string> lines = weather_lines(state, device.provisioned, local_ms, view);
    if (lines.empty()) return;
    const bool now = device.provisioned && state.city && state.weather && view == 0;
    int y = body.y + 2 * kMargin;
    size_t first = 0;
    if (device.provisioned && state.city) {
        centered(canvas, body, y, lines[0], 4);
        y += kFontHeight * 4 + 24;
        first = 1;
    }
    if (now) {
        // The symbol and the temperature side by side, centred.
        const int scale = std::min(14, std::max(6, body.w / 70));
        const int icon = kFontHeight * scale * 8 / 5;
        const std::string &temperature = lines[1];
        const int width = icon + kMargin + text_width(temperature, scale) + 3 * scale;
        const int x = body.x + (body.w - width) / 2;
        weather_icon(canvas, x, y, icon, state.weather->code);
        big_temperature(canvas, x + icon + kMargin, y + (icon - kFontHeight * scale) / 2, temperature, scale);
        y += icon + 16;
        first = 2;
    }
    const bool source = lines.back() == "OPEN-METEO.COM";
    const size_t end = lines.size() - (source ? 1 : 0);
    for (size_t i = first; i < end; ++i) {
        const int scale = (now && i == 2) ? 4 : 3;
        if (y + kFontHeight * scale > body.y + body.h - kFontHeight * 2 - kMargin) break;
        centered(canvas, body, y, lines[i], scale);
        y += kFontHeight * scale + 16;
    }
    if (source) {
        centered(canvas, body, body.y + body.h - kFontHeight * 2 - kMargin, "WEATHER: OPEN-METEO.COM", 2);
    }
}

// The city picker (HUD-014): what was typed and how the search goes above the keys, or the
// cities found to pick from. The selected key or city is dark.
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
    // The name typed so far in a box, with a cursor.
    const Rect field{body.x + kMargin, body.y + 12, body.w - 2 * kMargin, kFontHeight * 4 + 16};
    fill(canvas, field, GrayLevel::Black);
    fill(canvas, Rect{field.x + 3, field.y + 3, field.w - 6, field.h - 6}, GrayLevel::White);
    const std::string shown = view.typed + "_";
    text(canvas, field.x + 12, field.y + 8, shown, fit(shown, 4, field.w - 24));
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
        status = view.typed.size() < kMinTyped ? "TYPE 2 LETTERS OR MORE" : "THEN PRESS SEARCH";
    }
    centered(canvas, body, field.y + field.h + 14, status, 2);
    static const char *const kWords[] = {"SPACE", "DEL", "SEARCH", "CLEAR", "BACK"};
    for (int i = 0; i < kCityKeyCount; ++i) {
        const Rect key = city_key(area, i);
        const bool selected = i == view.key;
        fill(canvas, key, GrayLevel::Black);
        if (!selected) fill(canvas, Rect{key.x + 2, key.y + 2, key.w - 4, key.h - 4}, GrayLevel::White);
        const GrayLevel ink = selected ? GrayLevel::White : GrayLevel::Black;
        const std::string label = i < kSpaceKey ? std::string(1, static_cast<char>('A' + i)) : kWords[i - kSpaceKey];
        const int scale = fit(label, i < kSpaceKey ? 4 : 2, key.w - 8);
        text(canvas, key.x + (key.w - text_width(label, scale)) / 2, key.y + (key.h - kFontHeight * scale) / 2,
             label, scale, ink);
    }
}

Screen screen_for(const HudState &state, const View &view)
{
    const Problem problem = state.problem();
    if (view.takeover && problem == Problem::None && state.any_needs_you()) return Screen::NeedsYou;
    if (view.page == Page::Settings) return view.city ? Screen::City : Screen::Settings;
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
        notice(canvas, body, "WAITING FOR AHERALD", 4,
               {"USB: set [hud] serial_port and connect the cable",
                "Wi-Fi: run aherald --hud-provision once over USB"});
        break;
    case Screen::Home:
        home(canvas, area, state, transport, view.tile);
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
    case Screen::NeedsYou:
        needs_you(canvas, body, *state.snapshot(), now);
        break;
    case Screen::Settings:
        settings_page(canvas, body, state, settings_lines(state, transport, local_ms, device,
                                                          view.setting));
        break;
    case Screen::Agent:
        agent(canvas, area, body, *state.snapshot(), now, device.prefs.mascots,
              device.prefs.view(Page::Agent));
        break;
    case Screen::Dashboard:
        draw_dashboard(canvas, area, *state.snapshot(), now, device.prefs.view(Page::Dashboard) == 1);
        break;
    case Screen::Sessions:
        sessions(canvas, body, *state.snapshot(), now, device.prefs.view(Page::Sessions) == 0);
        break;
    case Screen::Quota:
        if (device.prefs.view(Page::Quota) == 1) draw_quota_figures(canvas, body, *state.snapshot(), now);
        else quota(canvas, body, *state.snapshot(), now);
        break;
    }
}

void render(Canvas &canvas, const HudState &state, const View &view, Transport transport,
            int64_t local_ms, const Power &power, const Device &device)
{
    render(canvas, Rect{0, 0, canvas.width(), canvas.height()}, state, view, transport,
           local_ms, power, device);
}

}  // namespace hud
