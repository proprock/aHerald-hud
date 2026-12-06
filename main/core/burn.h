#pragma once

// How fast quota burns (HUD-054): the pace of a window against an even burn, the history of its
// samples kept in memory, and the steps in it. Pure; times are the host's, in seconds.

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "message.h"

namespace hud {

constexpr int64_t kFiveHourS = 5 * 3600;
constexpr int64_t kSevenDayS = 7 * 86400;

// A window's length by its index in a Quota: 0 the five hours, 1 the seven days.
int64_t window_seconds(int window);

struct BurnPace {
    bool timed = false;     // the reset is known and ahead: time_share holds
    double time_share = 0;  // the part of the window gone, 0..1
    bool known = false;     // far enough into the window for the figures below
    bool on_pace = false;   // runs out within 2 % of the window from its reset
    int64_t margin_s = 0;   // when it runs out at the average rate, less the window's end
    int projected = 0;      // the percent used at the reset at the average rate, at most 100
};

// The pace of `window`, `length_s` long, at `now`: known once 5 % of the window has gone.
BurnPace pace_of(const Window &window, int64_t length_s, int64_t now);

// "0" on pace, "-1h30m" when the quota runs out that long before its reset, "~60%" (the use at
// the reset, or what is left then when the quota shows the part left) below pace; empty when not
// known.
std::string pace_text(const BurnPace &pace, bool remaining = false);

struct BurnPoint {
    int64_t t = 0;
    int used = 0;
    bool gap = false;  // the first sample after a break in the data
};

// The samples of each agent's windows since the device started: one when the window is first seen
// and one each time its use changes. A window that resets (its reset moves on by more than ten
// minutes, or its use falls) starts again. A break in the data, kGapS and more without a snapshot
// or a heartbeat, ends the samples before it with one where the data stopped and marks the first
// after it.
class BurnLog {
public:
    static constexpr size_t kMaxPoints = 160;
    static constexpr int64_t kGapS = 600;

    void feed(const Snapshot &snapshot);
    // A heartbeat or a confirmed poll at host time `now`: the data goes on unchanged.
    void seen(int64_t now);
    // The samples of `agent`'s window (0 five hours, 1 seven days); empty when none.
    const std::vector<BurnPoint> &points(std::string_view agent, int window) const;

private:
    struct Track {
        std::string agent;
        int window = 0;
        int64_t resets = 0;
        std::vector<BurnPoint> points;
        int64_t seen = 0;  // the last snapshot or heartbeat
    };
    void feed_window(const std::string &agent, int window, const Window &w, int64_t now);

    std::vector<Track> tracks_;
};

// The samples where the use rose sharply: over the last 15 minutes (five hours) or 6 hours (seven
// days) by at least 5 % and at least three times the window's average rate since `start`. The
// first sample of each run of such samples only.
std::vector<size_t> burn_steps(const std::vector<BurnPoint> &points, int64_t start, int64_t length_s);

// The runs of samples between breaks, as [first, last + 1) index pairs.
std::vector<std::pair<size_t, size_t>> burn_segments(const std::vector<BurnPoint> &points);

// How quota is drawn: the bars, the bars with a time bar under each, the bars with a time mark on
// them, the burn-up graph, or lines of text.
enum class QuotaStyle { Bars, Pace, Marker, Graph, Lines };

// The Quota page's style for its view: 0 bars, 1 pace, 2 graph, 3 text.
QuotaStyle quota_style(int view);
// The Dashboard's quota part for the Quota page's view: the pace and the graph as the compact mark.
QuotaStyle dashboard_quota_style(int quota_view);

}  // namespace hud
