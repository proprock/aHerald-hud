#include "dashboard.h"

#include <algorithm>
#include <string>

#include "agents.h"
#include "blocks.h"
#include "clock.h"
#include "draw.h"
#include "font.h"
#include "mascot.h"
#include "text.h"

namespace hud {

namespace {

constexpr int kGap = 16;   // between the blocks, with a divider in its middle
constexpr int kInset = 8;  // inside a block

const Quota *quota_of(const Snapshot &snapshot, std::string_view agent)
{
    for (const Quota &q : snapshot.usage) {
        if (q.agent == agent) return &q;
    }
    return nullptr;
}

std::string doing(const Session &session, int64_t now)
{
    return std::string(state_word(session.state)) + " " + format_duration(now - session.since);
}

// The smallest text the blocks draw: below it a line is cut, not shrunk (HUD-058).
constexpr int kMinScale = 2;

// `line` at up to `scale`, smaller to fit `width` but not below kMinScale, cut if it still does not.
int write(Canvas &canvas, int x, int y, const std::string &line, int scale, int width)
{
    scale = std::max(std::min(scale, kMinScale), fit(line, scale, width));
    text(canvas, x, y, line.substr(0, static_cast<size_t>(chars_in(width, scale))), scale);
    return kFontHeight * scale;
}

// The quota at the bottom of a block as the Quota page's view has it (HUD-054): bars, bars with
// the time marked, or lines of figures.
void block_quota(Canvas &canvas, const Rect &block, const Quota &quota, bool remaining, int64_t now,
                 QuotaStyle style)
{
    const Rect area = block_bars(block);
    if (style != QuotaStyle::Lines) {
        quota_bars(canvas, area, quota, remaining, now, kBlockScale, style);
        return;
    }
    std::vector<std::string> lines = quota_lines(quota, remaining, now);
    if (!quota.status.empty()) lines.insert(lines.begin(), upper(ascii_fold(quota.status, 20)));
    int y = area.y;
    for (const std::string &line : lines) {
        if (y + kFontHeight * kBlockScale > block.y + block.h) break;
        y += write(canvas, area.x, y, line, kBlockScale, area.w) + 10;
    }
}

// The first view: the mascot at the top right, the session name and state left of it, the folder
// under both, the quota at the bottom.
void agent_block(Canvas &canvas, const Rect &block, std::string_view harness, const Session *session,
                 const Quota *quota, bool remaining, int64_t now, bool mascots, QuotaStyle style)
{
    const Rect spot = block_mascot(block, harness);
    const std::string name = upper(ascii_fold(std::string(harness), 12));
    if (mascots && spot.w > 0) {
        draw_mascot(canvas, spot.x, spot.y, mascot_for(harness, spot.w));
    } else {
        text(canvas, block.x + block.w - kInset - text_width(name, 3), block.y + kInset, name, 3);
    }
    const int left = block.x + kInset;
    const int width = (spot.w > 0 ? spot.x : block.x + block.w - text_width(name, 3)) - kInset - left;
    int y = block.y + kInset + 8;
    if (session == nullptr) {
        write(canvas, left, y, "NO SESSION", 3, width);
    } else {
        // The name as large as two lines allow, the state, then the folder right under it; each
        // beside the mascot while level with it, across the block below it.
        const auto room = [&](int at) { return spot.w > 0 && at < spot.y + spot.h ? width : block.w - 2 * kInset; };
        const auto lines = [&](const std::string &value, int scale, int min_scale) {
            const Fitted fitted = fit_lines(ascii_fold(value, 80), scale, min_scale, room(y), 2);
            for (const std::string &line : fitted.lines) {
                text(canvas, left, y, line, fitted.scale);
                y += kFontHeight * fitted.scale + 8;
            }
            y += 4;
        };
        // The state first, then the name and the folder (the owner, 2026-12-04).
        y += write(canvas, left, y, doing(*session, now), 3, room(y)) + 12;
        if (!session->name.empty()) lines(session->name, 3, 2);
        if (!session->folder.empty()) lines(session->folder, 3, 2);
    }
    if (quota != nullptr) block_quota(canvas, block, *quota, remaining, now, style);
}

// The second view: "CLAUDE Fix the build WAITS 50s", the folder, the quota lines, or the quota's
// bars as the Quota page's view has them (HUD-054).
void agent_lines(Canvas &canvas, const Rect &block, std::string_view harness, const Session *session,
                 const Quota *quota, bool remaining, int64_t now, QuotaStyle style)
{
    const int x = block.x + kInset;
    const int width = block.w - 2 * kInset;
    int y = block.y + kInset;
    // The agent and its state whole, the session name cut between them when the line is too long
    // at the small size (HUD-058).
    const std::string agent = upper(ascii_fold(std::string(harness), 12));
    const std::string name = session != nullptr ? ascii_fold(session->name, 40) : "";
    const std::string state = session != nullptr ? doing(*session, now) : "NO SESSION";
    const int scale = std::max(kMinScale, fit(join_cut(agent, name, state, 200), 3, width));
    const std::string first = join_cut(agent, name, state, static_cast<size_t>(chars_in(width, scale)));
    y += write(canvas, x, y, first, scale, width) + 14;
    if (session != nullptr && !session->folder.empty()) {
        y += write(canvas, x, y, ascii_fold(session->folder, 60), 3, width) + 14;
    }
    if (quota == nullptr) return;
    if (style != QuotaStyle::Lines) {
        quota_bars(canvas, block_bars(block), *quota, remaining, now, kBlockScale, style);
        return;
    }
    std::vector<std::string> lines = quota_lines(*quota, remaining, now);
    if (!quota->status.empty()) lines.insert(lines.begin(), upper(ascii_fold(quota->status, 20)));
    for (const std::string &line : lines) {
        if (y + kFontHeight * 2 > block.y + block.h) break;
        y += write(canvas, x, y, line, 3, width) + 14;
    }
}

}  // namespace

DashboardLayout dashboard_layout(const Rect &area, int agents)
{
    const Rect body{area.x, area.y + kStatusBarHeight, area.w, area.h - kStatusBarHeight};
    const int half = (body.w - kGap) / 2;
    DashboardLayout l;
    if (body.w >= body.h) {
        const int top = (body.h - kGap) / 2;
        const int y = body.y + top + kGap;
        l = {Rect{body.x, body.y, half, top}, Rect{body.x + half + kGap, body.y, body.w - half - kGap, top},
             Rect{body.x, y, half, body.y + body.h - y},
             Rect{body.x + half + kGap, y, body.w - half - kGap, body.y + body.h - y}};
    } else {
        const int row = (body.h - 2 * kGap) / 3;
        const int y = body.y + 2 * (row + kGap);
        l = {Rect{body.x, body.y, body.w, row}, Rect{body.x, body.y + row + kGap, body.w, row},
             Rect{body.x, y, half, body.y + body.h - y},
             Rect{body.x + half + kGap, y, body.w - half - kGap, body.y + body.h - y}};
    }
    // One agent block takes both blocks' room (HUD-081).
    if (agents < 2) {
        l.first = Rect{l.first.x, l.first.y, l.second.x + l.second.w - l.first.x, l.second.y + l.second.h - l.first.y};
        l.second = Rect{};
    }
    return l;
}

Rect block_mascot(const Rect &block, std::string_view harness)
{
    const Mascot mascot = mascot_for(harness, std::min(96, block.h / 2));
    if (!mascot) return {};
    return Rect{block.x + block.w - kInset - mascot.size, block.y + kInset, mascot.size, mascot.size};
}

Rect block_bars(const Rect &block)
{
    const int h = 2 * (kFontHeight + 5) * kBlockScale;
    return Rect{block.x + kInset, block.y + block.h - kInset - h, block.w - 2 * kInset, h};
}

void draw_dashboard(Canvas &canvas, const Rect &area, const HudState &state, const Device &device,
                    int64_t local_ms)
{
    const std::vector<AgentSlot> slots = agent_slots(device.agents);
    const DashboardLayout l = dashboard_layout(area, static_cast<int>(std::min<size_t>(slots.size(), 2)));
    const Snapshot snapshot = shown_snapshot(*state.snapshot(), device.agents);
    const int64_t now = state.host_now(local_ms);
    const bool lines = device.prefs.view(Page::Dashboard, stand_of(area)) == 1;
    const QuotaStyle style = dashboard_quota_style(device.prefs.view(Page::Quota, stand_of(area)));
    // Block N the N-th chosen harness's session with the N-th chosen usage (HUD-081); a block of
    // usage alone is named after its agent, and one with neither says where to choose.
    for (size_t i = 0; i < slots.size() && i < 2; ++i) {
        const AgentSlot &slot = slots[i];
        const Rect &block = i == 0 ? l.first : l.second;
        if (slot.harness.empty() && slot.usage.empty()) {
            paragraph(canvas, block, block.y + block.h / 2 - kFontHeight * 3, "CHOOSE AGENTS IN SETTINGS", 3);
            continue;
        }
        const std::string harness = slot.harness.empty() ? slot.usage : slot.harness;
        const Session *session = slot.harness.empty() ? nullptr : first_session(snapshot, slot.harness);
        const Quota *quota = slot.usage.empty() ? nullptr : quota_of(snapshot, slot.usage);
        if (lines) agent_lines(canvas, block, harness, session, quota, snapshot.show_remaining, now, style);
        else agent_block(canvas, block, harness, session, quota, snapshot.show_remaining, now, device.prefs.mascots,
                         style);
        // Another agent's usage under this harness's events says whose it is.
        if (quota != nullptr && !slot.harness.empty() && slot.usage != slot.harness && !lines) {
            const Rect bars = block_bars(block);
            text(canvas, bars.x, bars.y - kFontHeight * 2 - 6, upper(ascii_fold(slot.usage, 12)) + " USAGE", 2);
        }
    }
    time_face(canvas, l.clock, wall_time(state, device.clock, device.utc_offset, local_ms),
              device.prefs.view(Page::Clock, stand_of(area)));
    weather_face(canvas, l.weather, device, local_ms);
    // The dividers, in the middle of the gaps.
    const auto across = [&](const Rect &upper) {
        const int y = upper.y + upper.h + kGap / 2;
        canvas.draw_line(upper.x + kInset, y, upper.x + upper.w - kInset, y);
    };
    const auto down = [&](const Rect &left) {
        const int x = left.x + left.w + kGap / 2;
        canvas.draw_line(x, left.y + kInset, x, left.y + left.h - kInset);
    };
    if (l.second.w == 0) {
        across(Rect{area.x, l.first.y, area.w, l.first.h});
    } else if (l.second.x > l.first.x) {
        down(l.first);
        across(Rect{area.x, l.first.y, area.w, l.first.h});
    } else {
        across(l.first);
        across(l.second);
    }
    down(l.clock);
}

}  // namespace hud
