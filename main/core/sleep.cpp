#include "sleep.h"

#include <algorithm>

#include <vector>

#include "links.h"

namespace hud {

bool out_of_reach(int failed_rounds)
{
    // The delay before the latest round is the one after the round before it.
    if (failed_rounds < 2) return false;
    return reconnect_delay_ms(failed_rounds - 2) >= reconnect_delay_ms(1'000);
}

void SleepRule::input(int64_t now_ms)
{
    quiet_since_ms_ = now_ms;
}

bool SleepRule::due(int64_t now_ms, bool external, bool out_of_reach, const View &view, bool station)
{
    if (external) quiet_since_ms_ = now_ms;
    const bool wifi_waits = view.scanning || view.wifi == WifiStep::Joining;
    return !external && !station && out_of_reach && !wifi_waits && now_ms - quiet_since_ms_ >= kSleepQuietMs;
}

std::string sleeping_label(const std::optional<WallTime> &time)
{
    if (!time) return "SLEEPING";
    return "SLEEPING SINCE " + clock_lines(time).front();
}

namespace {

constexpr uint32_t kResumeMagic = 0xA4E50000u;
constexpr uint32_t kLastPage = static_cast<uint32_t>(Page::About);

}  // namespace

// The magic in the high half, then the page (bits 4-7); bits 0-3 held the orientation before
// HUD-074 and are 0.
uint32_t encode_resume(const Resume &resume)
{
    // The failures in the low four bits (HUD-089), which a word from before left at 0.
    const int failures = std::min(std::max(resume.failures, 0), kResumeFailures);
    return kResumeMagic | static_cast<uint32_t>(resume.page) << 4 | static_cast<uint32_t>(failures);
}

std::optional<Resume> decode_resume(uint32_t word)
{
    if ((word & 0xFFFF0000u) != kResumeMagic || (word & 0xFF00u) != 0) return std::nullopt;
    const uint32_t page = (word >> 4) & 0xFu;
    if (page > kLastPage) return std::nullopt;
    return Resume{static_cast<Page>(page), static_cast<int>(word & 0xFu)};
}

namespace {

// Never reuse or change a code: a device keeps it across firmware updates.
struct PageName {
    Page page;
    const char *code;
};
constexpr PageName kPageCodes[] = {
    {Page::Home, "home"},   {Page::Agent, "agent"},     {Page::Dashboard, "dashboard"},
    {Page::Sessions, "sessions"}, {Page::Quota, "quota"}, {Page::Clock, "clock"},
    {Page::Weather, "weather"}, {Page::Settings, "settings"}, {Page::About, "about"},
};

}  // namespace

std::string page_code(Page page)
{
    for (const PageName &name : kPageCodes) {
        if (name.page == page) return name.code;
    }
    return "home";
}

std::optional<Page> page_from_code(const std::string &code)
{
    for (const PageName &name : kPageCodes) {
        if (code == name.code) return name.page;
    }
    return std::nullopt;
}

std::optional<Page> PageKeeper::due(Page shown, int64_t local_ms)
{
    if (shown != shown_) {
        shown_ = shown;
        since_ = local_ms;
    }
    if (shown_ == written_ || local_ms - since_ < kSettleMs) return std::nullopt;
    return shown_;
}

std::string off_label(const std::optional<WallTime> &time)
{
    if (!time) return "OFF";
    return "OFF SINCE " + clock_lines(time).front();
}

}  // namespace hud
