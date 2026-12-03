#include "blocks.h"

#include <algorithm>
#include <string>

#include "draw.h"
#include "font.h"
#include "mascot.h"
#include "text.h"

namespace hud {

namespace {

constexpr int kStatusBar = kStatusBarHeight;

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

std::string doing(const Session &session, int64_t now)
{
    return std::string(state_word(session.state)) + " " + format_duration(now - session.since);
}

}  // namespace

const Session *first_session(const Snapshot &snapshot, std::string_view harness)
{
    for (const Session &session : snapshot.sessions) {
        if (session.harness == harness) return &session;
    }
    return nullptr;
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
    return Rect{half.x + kMargin, half.y + kMargin, mascot.size, mascot.size};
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
    int x = row.x + 64;
    if (spot.w > 0) {
        draw_mascot(canvas, spot.x, spot.y, mascot_for(session.harness, spot.w));
        x = spot.x + spot.w + kMargin;
    } else {
        badge(canvas, row.x + kMargin, row.y + kTop - 2, session.state, ink);
        text(canvas, x, row.y + kTop + 2, upper(ascii_fold(session.harness, 8)), 3, ink);
    }
    const std::string right = doing(session, now);
    const int right_x = row.x + row.w - kMargin - text_width(right, 3);
    text(canvas, right_x, row.y + kTop + 2, right, 3, ink);
    const std::string label = ascii_fold(session_label(session), 80);
    if (label.empty()) return;
    const int room = row.x + row.w - kMargin - x;
    text(canvas, x, row.y + kTop + 40, label.substr(0, static_cast<size_t>(chars_in(room, 2))), 2, ink);
}

void agent_half_card(Canvas &canvas, const Rect &half, std::string_view harness, const Session *session,
                     int64_t now, bool mascots)
{
    if (session == nullptr) return;
    const Rect spot = mascots ? half_mascot(half, harness) : Rect{};
    int beside = half.x + kMargin;
    int below = half.y + kMargin;
    if (spot.w > 0) {
        draw_mascot(canvas, spot.x, spot.y, mascot_for(harness, spot.w));
        beside = spot.x + spot.w + kMargin;
        below = spot.y + spot.h + kMargin;
    } else {
        const std::string name = upper(ascii_fold(std::string(harness), 12));
        text(canvas, beside, below, name, fit(name, 4, half.w - 2 * kMargin));
        below += kFontHeight * 4 + kMargin;
        beside = half.x + kMargin;
    }
    // What it does and for how long, beside the mascot.
    const int room = half.x + half.w - kMargin - beside;
    const std::string word = state_word(session->state);
    const std::string since = format_duration(now - session->since);
    if (spot.w > 0) {
        text(canvas, beside, spot.y + 8, word, fit(word, 4, room));
        text(canvas, beside, spot.y + 8 + kFontHeight * 4 + 16, since, fit(since, 4, room));
    } else {
        const std::string line = word + " " + since;
        text(canvas, beside, below, line, fit(line, 4, room));
        below += kFontHeight * 4 + kMargin;
    }
    const int width = half.w - 2 * kMargin;
    for (const std::string *line : {&session->name, &session->folder}) {
        if (line->empty()) continue;
        if (below + kFontHeight * 2 > half.y + half.h) break;
        const std::string folded = ascii_fold(*line, 40);
        const int scale = fit(folded, 3, width);
        text(canvas, half.x + kMargin, below, folded, scale);
        below += kFontHeight * scale + 12;
    }
}

std::string quota_heading(const Quota &) { return {}; }
std::vector<std::string> quota_lines(const Quota &, bool, int64_t) { return {}; }
Rect quota_band(const Rect &, size_t, size_t) { return {}; }
Rect quota_mascot(const Rect &, std::string_view) { return {}; }
Rect quota_bars_area(const Rect &, std::string_view, bool) { return {}; }
Rect window_bar(const Rect &, int, int) { return {}; }
void quota_bars(Canvas &, const Rect &, const Quota &, bool, int64_t, int) {}

}  // namespace hud
