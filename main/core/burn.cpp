#include "burn.h"

#include <algorithm>
#include <cstdlib>

#include "text.h"

namespace hud {

namespace {

// A reset that moves by more than this is a new window; less is the host's rounding.
constexpr int64_t kResetSlackS = 600;

// How far back a step is measured: a quarter of an hour on the five hours, six hours on the week.
int64_t step_span(int64_t length_s) { return length_s <= kFiveHourS ? 900 : 6 * 3600; }

}  // namespace

int64_t window_seconds(int window) { return window == 0 ? kFiveHourS : kSevenDayS; }

BurnPace pace_of(const Window &window, int64_t length_s, int64_t now)
{
    BurnPace pace;
    if (!window.present || !window.has_resets || length_s <= 0) return pace;
    const int64_t left = window.resets - now;
    if (left <= 0 || left > length_s) return pace;
    const int64_t elapsed = length_s - left;
    pace.timed = true;
    pace.time_share = static_cast<double>(elapsed) / static_cast<double>(length_s);
    // Too early for the average rate to mean anything.
    if (elapsed * 20 < length_s) return pace;
    pace.known = true;
    const int64_t used = std::clamp(window.used, 0, 100);
    pace.projected = static_cast<int>(std::min<int64_t>(100, used * length_s / elapsed));
    if (used == 0) {
        pace.margin_s = length_s;
        return pace;
    }
    pace.margin_s = elapsed * 100 / used - length_s;
    pace.on_pace = std::llabs(pace.margin_s) * 50 <= length_s;
    return pace;
}

std::string pace_text(const BurnPace &pace, bool remaining)
{
    if (!pace.known) return "";
    if (pace.on_pace) return "0";
    if (pace.margin_s < 0) return "-" + format_duration(-pace.margin_s);
    return "~" + std::to_string(remaining ? 100 - pace.projected : pace.projected) + "%";
}

void BurnLog::feed(const Snapshot &snapshot)
{
    for (const Quota &q : snapshot.usage) {
        if (q.five_hour.present) feed_window(q.agent, 0, q.five_hour, snapshot.now);
        if (q.seven_day.present) feed_window(q.agent, 1, q.seven_day, snapshot.now);
    }
}

void BurnLog::feed_window(const std::string &agent, int window, const Window &w, int64_t now)
{
    const int64_t resets = w.has_resets ? w.resets : 0;
    auto track = std::find_if(tracks_.begin(), tracks_.end(),
                              [&](const Track &t) { return t.agent == agent && t.window == window; });
    if (track == tracks_.end()) {
        tracks_.push_back(Track{agent, window, resets, {{now, w.used}}});
        return;
    }
    const bool moved = resets != 0 && track->resets != 0 && std::llabs(resets - track->resets) > kResetSlackS;
    if (moved || w.used < track->points.back().used) {
        track->points.assign(1, BurnPoint{now, w.used});
        track->resets = resets;
        return;
    }
    if (resets != 0) track->resets = resets;
    if (w.used == track->points.back().used || now <= track->points.back().t) return;
    track->points.push_back({now, w.used});
    if (track->points.size() <= kMaxPoints) return;
    // Full: every other sample goes, the first and the last stay.
    std::vector<BurnPoint> kept;
    const size_t n = track->points.size();
    for (size_t i = 0; i < n; ++i) {
        if (i % 2 == 0 || i == n - 1) kept.push_back(track->points[i]);
    }
    track->points = std::move(kept);
}

void BurnLog::seen(int64_t now) { (void)now; }

std::vector<std::pair<size_t, size_t>> burn_segments(const std::vector<BurnPoint> &points)
{
    if (points.empty()) return {};
    return {{0, points.size()}};
}

const std::vector<BurnPoint> &BurnLog::points(std::string_view agent, int window) const
{
    static const std::vector<BurnPoint> none;
    for (const Track &t : tracks_) {
        if (t.agent == agent && t.window == window) return t.points;
    }
    return none;
}

std::vector<size_t> burn_steps(const std::vector<BurnPoint> &points, int64_t start, int64_t length_s)
{
    std::vector<size_t> steps;
    const int64_t span = step_span(length_s);
    bool in_step = false;
    for (size_t i = 1; i < points.size(); ++i) {
        const BurnPoint &p = points[i];
        const int64_t since = p.t - start;
        // The use `span` ago: the last sample at or before then; none when the log starts later.
        const BurnPoint *before = nullptr;
        for (size_t j = 0; j < i && points[j].t <= p.t - span; ++j) before = &points[j];
        bool step = false;
        if (before != nullptr && since > 0 && p.used > 0) {
            const int64_t rise = p.used - before->used;
            // Rising at least three times the average rate: rise / span >= 3 * used / since.
            step = rise >= 5 && rise * since >= 3 * static_cast<int64_t>(p.used) * span;
        }
        if (step && !in_step) steps.push_back(i);
        in_step = step;
    }
    return steps;
}

QuotaStyle quota_style(int view)
{
    switch (view) {
    case 1: return QuotaStyle::Pace;
    case 2: return QuotaStyle::Graph;
    case 3: return QuotaStyle::Lines;
    default: return QuotaStyle::Bars;
    }
}

QuotaStyle dashboard_quota_style(int quota_view)
{
    switch (quota_style(quota_view)) {
    case QuotaStyle::Pace:
    case QuotaStyle::Graph: return QuotaStyle::Marker;
    case QuotaStyle::Lines: return QuotaStyle::Lines;
    default: return QuotaStyle::Bars;
    }
}

}  // namespace hud
