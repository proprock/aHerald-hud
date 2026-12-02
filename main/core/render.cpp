#include "render.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <string>
#include <vector>

#include "font.h"
#include "text.h"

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
        if (first >= last) {
            for (int x = x0; x < x1; ++x) canvas.draw_pixel(x, y, color);
            continue;
        }
        for (int x = x0; x < first * 4; ++x) canvas.draw_pixel(x, y, color);
        std::memset(canvas.data() + static_cast<size_t>(y) * canvas.stride() + first, packed,
                    static_cast<size_t>(last - first));
        for (int x = last * 4; x < x1; ++x) canvas.draw_pixel(x, y, color);
    }
}

std::string upper(std::string value)
{
    for (char &c : value) {
        if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
    }
    return value;
}

const char *state_word(State state)
{
    switch (state) {
    case State::NeedsYou: return "WAITS";
    case State::Working: return "WORKS";
    case State::Done: return "DONE";
    case State::Idle: return "IDLE";
    }
    return "";
}

void status_bar(Canvas &canvas, const Rect &area, const HudState &state, Transport transport,
                int64_t local_ms)
{
    fill(canvas, Rect{area.x, area.y, area.w, kStatusBarHeight}, GrayLevel::Black);
    const std::string name = "aHerald";
    text(canvas, area.x + kMargin, area.y + 13, name, 3, GrayLevel::White);
    std::string right = transport == Transport::Usb    ? "USB"
                        : transport == Transport::WiFi ? "WI-FI"
                                                       : "NO LINK";
    if (state.freshness(local_ms) == Freshness::Stale) {
        right = "STALE " + format_duration(state.silent_ms(local_ms) / 1000) + "  " + right;
    }
    const int room = area.w - 3 * kMargin - text_width(name, 3);
    const int scale = fit(right, 3, room);
    text(canvas, area.x + area.w - kMargin - text_width(right, scale),
         area.y + (kStatusBarHeight - kFontHeight * scale) / 2, right, scale, GrayLevel::White);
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
                 GrayLevel ink)
{
    constexpr int kChar = (kFontWidth + kFontSpacing) * 3;
    badge(canvas, row.x + kMargin, row.y + 14, session.state, ink);
    const std::string agent = upper(ascii_fold(session.harness, 8));
    text(canvas, row.x + 64, row.y + 20, agent, 3, ink);
    const std::string right =
        std::string(state_word(session.state)) + " " + format_duration(now - session.since);
    const int right_x = row.x + row.w - kMargin - text_width(right, 3);
    text(canvas, right_x, row.y + 20, right, 3, ink);
    if (session.label.empty()) return;
    if (narrow(row)) {
        const int chars = (row.w - 64 - kMargin) / kChar;
        text(canvas, row.x + 64, row.y + 56, ascii_fold(session.label, chars), 3, ink);
    } else {
        const int label_x = row.x + 230;
        const int chars = std::min(20, (right_x - kMargin - label_x) / kChar);
        if (chars > 0) text(canvas, label_x, row.y + 20, ascii_fold(session.label, chars), 3, ink);
    }
}

void footer_more(Canvas &canvas, const Rect &area, int y, size_t hidden, GrayLevel ink)
{
    if (hidden == 0) return;
    char line[32];
    std::snprintf(line, sizeof line, "+%u MORE", static_cast<unsigned>(hidden));
    text(canvas, area.x + kMargin, y, line, 3, ink);
}

void sessions(Canvas &canvas, const Rect &body, const Snapshot &snapshot, int64_t now)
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
        session_row(canvas, row, snapshot.sessions[i], now, GrayLevel::Black);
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
        // As the tray writes it: at most two decimals, none when whole ("0.74", "12.5", "100").
        char number[24];
        std::snprintf(number, sizeof number, "%.2f", std::min(spend.percent, 9999.0));
        std::string figure = number;
        while (figure.back() == '0') figure.pop_back();
        if (figure.back() == '.') figure.pop_back();
        quota_row(canvas, area, y + 68, "%", spend.percent, figure + "%");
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

}  // namespace

Screen screen_for(const HudState &state, Page page)
{
    if (state.problem() == Problem::UpdateFirmware) return Screen::UpdateFirmware;
    if (state.problem() == Problem::Reprovision) return Screen::Reprovision;
    if (state.snapshot() == nullptr) return Screen::Waiting;
    if (state.any_needs_you()) return Screen::NeedsYou;
    return page == Page::Quota ? Screen::Quota : Screen::Sessions;
}

void render(Canvas &canvas, Rect area, const HudState &state, Page page, Transport transport,
            int64_t local_ms, const Power &)
{
    fill(canvas, area, GrayLevel::White);
    status_bar(canvas, area, state, transport, local_ms);
    const Rect body{area.x, area.y + kStatusBarHeight, area.w, area.h - kStatusBarHeight};
    const int64_t now = state.host_now(local_ms);
    switch (screen_for(state, page)) {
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
    case Screen::NeedsYou:
        needs_you(canvas, body, *state.snapshot(), now);
        break;
    case Screen::Sessions:
        sessions(canvas, body, *state.snapshot(), now);
        break;
    case Screen::Quota:
        quota(canvas, body, *state.snapshot(), now);
        break;
    }
}

void render(Canvas &canvas, const HudState &state, Page page, Transport transport,
            int64_t local_ms, const Power &power)
{
    render(canvas, Rect{0, 0, canvas.width(), canvas.height()}, state, page, transport,
           local_ms, power);
}

}  // namespace hud
