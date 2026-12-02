#include "render.h"

#include <algorithm>
#include <cstdio>
#include <string>

#include "font.h"
#include "text.h"

namespace hud {

namespace {

constexpr int kMargin = 16;

int text_width(const std::string &text, int scale)
{
    return static_cast<int>(text.size()) * (kFontWidth + kFontSpacing) * scale;
}

void text(Canvas &canvas, int x, int y, const std::string &value, int scale,
          GrayLevel color = GrayLevel::Black)
{
    canvas.draw_text(x, y, value.c_str(), static_cast<uint8_t>(scale), color);
}

void centered(Canvas &canvas, int y, const std::string &value, int scale,
              GrayLevel color = GrayLevel::Black)
{
    text(canvas, (kWidth - text_width(value, scale)) / 2, y, value, scale, color);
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

void status_bar(Canvas &canvas, const HudState &state, Transport transport, int64_t local_ms)
{
    canvas.fill_rect(0, 0, kWidth, kStatusBarHeight, GrayLevel::Black);
    text(canvas, kMargin, 13, "aHerald", 3, GrayLevel::White);
    std::string right = transport == Transport::Usb    ? "USB"
                        : transport == Transport::WiFi ? "WI-FI"
                                                       : "NO LINK";
    if (state.freshness(local_ms) == Freshness::Stale) {
        right = "STALE " + format_duration(state.silent_ms(local_ms) / 1000) + "  " + right;
    }
    text(canvas, kWidth - kMargin - text_width(right, 3), 13, right, 3, GrayLevel::White);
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

void session_row(Canvas &canvas, int y, const Session &session, int64_t now, GrayLevel ink)
{
    badge(canvas, kMargin, y + 14, session.state, ink);
    text(canvas, 64, y + 20, upper(ascii_fold(session.harness, 8)), 3, ink);
    if (!session.label.empty()) {
        text(canvas, 230, y + 20, ascii_fold(session.label, 20), 3, ink);
    }
    const std::string right =
        std::string(state_word(session.state)) + " " + format_duration(now - session.since);
    text(canvas, kWidth - kMargin - text_width(right, 3), y + 20, right, 3, ink);
}

void footer_more(Canvas &canvas, size_t hidden, GrayLevel ink)
{
    if (hidden == 0) return;
    char line[32];
    std::snprintf(line, sizeof line, "+%u MORE", static_cast<unsigned>(hidden));
    text(canvas, kMargin, kStatusBarHeight + kMaxRows * kRowHeight + 20, line, 3, ink);
}

void sessions(Canvas &canvas, const Snapshot &snapshot, int64_t now)
{
    if (snapshot.sessions.empty() && snapshot.more == 0) {
        centered(canvas, 220, "NO SESSIONS", 5);
        return;
    }
    const size_t shown = std::min<size_t>(snapshot.sessions.size(), kMaxRows);
    for (size_t i = 0; i < shown; ++i) {
        const int y = kStatusBarHeight + static_cast<int>(i) * kRowHeight;
        session_row(canvas, y, snapshot.sessions[i], now, GrayLevel::Black);
        canvas.draw_line(kMargin, y + kRowHeight - 1, kWidth - kMargin, y + kRowHeight - 1);
    }
    footer_more(canvas, snapshot.sessions.size() - shown + snapshot.more, GrayLevel::Black);
}

void needs_you(Canvas &canvas, const Snapshot &snapshot, int64_t now)
{
    canvas.fill_rect(0, kStatusBarHeight, kWidth, kHeight - kStatusBarHeight, GrayLevel::Black);
    centered(canvas, kStatusBarHeight + 24, "NEEDS YOU", 8, GrayLevel::White);
    int row = 0;
    size_t waiting = 0;
    for (const Session &session : snapshot.sessions) {
        if (session.state != State::NeedsYou) continue;
        ++waiting;
        if (row >= 4) continue;
        session_row(canvas, kStatusBarHeight + 110 + row * kRowHeight, session, now,
                    GrayLevel::White);
        ++row;
    }
    footer_more(canvas, waiting - static_cast<size_t>(row), GrayLevel::White);
}

void quota_bar(Canvas &canvas, int y, const char *name, const Window &window, int64_t now)
{
    text(canvas, kMargin + 24, y + 8, name, 3);
    if (!window.present) {
        text(canvas, kQuotaBarX, y + 8, "-", 3);
        return;
    }
    canvas.draw_rect(kQuotaBarX, y, kQuotaBarWidth, 36);
    canvas.fill_rect(kQuotaBarX + 2, y + 2, (kQuotaBarWidth - 4) * window.used / 100, 32,
                     GrayLevel::Black);
    char percent[8];
    std::snprintf(percent, sizeof percent, "%d%%", window.used);
    text(canvas, kQuotaBarX + kQuotaBarWidth + 16, y + 8, percent, 3);
    if (window.has_resets) {
        text(canvas, kQuotaBarX, y + 44, "resets in " + format_duration(window.resets - now), 2);
    }
}

void quota(Canvas &canvas, const Snapshot &snapshot, int64_t now)
{
    if (snapshot.usage.empty()) {
        centered(canvas, 220, "NO QUOTA YET", 5);
        return;
    }
    int y = kStatusBarHeight + 16;
    for (size_t i = 0; i < snapshot.usage.size() && i < 2; ++i) {
        const Quota &q = snapshot.usage[i];
        text(canvas, kMargin, y, upper(ascii_fold(q.agent, 12)), 4);
        quota_bar(canvas, y + 44, "5H", q.five_hour, now);
        quota_bar(canvas, y + 112, "7D", q.seven_day, now);
        y += 200;
    }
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

void render(Canvas &canvas, Rect, const HudState &state, Page page, Transport transport,
            int64_t local_ms)
{
    render(canvas, state, page, transport, local_ms);
}

void render(Canvas &canvas, const HudState &state, Page page, Transport transport,
            int64_t local_ms)
{
    canvas.clear(GrayLevel::White);
    status_bar(canvas, state, transport, local_ms);
    const int64_t now = state.host_now(local_ms);
    switch (screen_for(state, page)) {
    case Screen::UpdateFirmware:
        centered(canvas, 180, "UPDATE FIRMWARE", 5);
        centered(canvas, 260, "aHerald speaks a newer HUD protocol", 2);
        break;
    case Screen::Reprovision:
        centered(canvas, 180, "TOKEN REFUSED", 5);
        centered(canvas, 260, "Connect the cable and run aherald --hud-provision", 2);
        break;
    case Screen::Waiting:
        centered(canvas, 170, "WAITING FOR AHERALD", 4);
        centered(canvas, 240, "USB: set [hud] serial_port and connect the cable", 2);
        centered(canvas, 270, "Wi-Fi: run aherald --hud-provision once over USB", 2);
        break;
    case Screen::NeedsYou:
        needs_you(canvas, *state.snapshot(), now);
        break;
    case Screen::Sessions:
        sessions(canvas, *state.snapshot(), now);
        break;
    case Screen::Quota:
        quota(canvas, *state.snapshot(), now);
        break;
    }
}

}  // namespace hud
