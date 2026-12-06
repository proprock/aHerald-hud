#include "burn.h"

namespace hud {

int64_t window_seconds(int window) { return window == 0 ? kFiveHourS : kSevenDayS; }

Pace pace_of(const Window &window, int64_t length_s, int64_t now)
{
    (void)window;
    (void)length_s;
    (void)now;
    return {};
}

std::string pace_text(const Pace &pace)
{
    (void)pace;
    return "";
}

void BurnLog::feed(const Snapshot &snapshot) { (void)snapshot; }

void BurnLog::feed_window(const std::string &agent, int window, const Window &w, int64_t now)
{
    (void)agent;
    (void)window;
    (void)w;
    (void)now;
}

const std::vector<BurnPoint> &BurnLog::points(std::string_view agent, int window) const
{
    static const std::vector<BurnPoint> none;
    (void)agent;
    (void)window;
    return tracks_.empty() ? none : tracks_.front().points;
}

std::vector<size_t> burn_steps(const std::vector<BurnPoint> &points, int64_t start, int64_t length_s)
{
    (void)points;
    (void)start;
    (void)length_s;
    return {};
}

QuotaStyle quota_style(int view)
{
    (void)view;
    return QuotaStyle::Bars;
}

QuotaStyle dashboard_quota_style(int quota_view)
{
    (void)quota_view;
    return QuotaStyle::Bars;
}

}  // namespace hud
