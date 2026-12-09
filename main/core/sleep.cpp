#include "sleep.h"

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

bool SleepRule::due(int64_t now_ms, bool external, bool out_of_reach, const View &view)
{
    if (external) quiet_since_ms_ = now_ms;
    const bool wifi_waits = view.scanning || view.wifi == WifiStep::Joining;
    return !external && out_of_reach && !wifi_waits && now_ms - quiet_since_ms_ >= kSleepQuietMs;
}

std::string sleeping_label(const std::optional<WallTime> &time)
{
    if (!time) return "SLEEPING";
    return "SLEEPING SINCE " + clock_lines(time).front();
}

namespace {

constexpr uint32_t kResumeMagic = 0xA4E50000u;
constexpr uint32_t kLastPage = static_cast<uint32_t>(Page::About);
constexpr uint32_t kLastOrientation = static_cast<uint32_t>(Orientation::PortraitFlipped);

}  // namespace

// The magic in the high half, then the page (bits 4-7) and the orientation (bits 0-3).
uint32_t encode_resume(const Resume &resume)
{
    return kResumeMagic | static_cast<uint32_t>(resume.page) << 4 | static_cast<uint32_t>(resume.orientation);
}

std::optional<Resume> decode_resume(uint32_t word)
{
    if ((word & 0xFFFF0000u) != kResumeMagic || (word & 0xFF00u) != 0) return std::nullopt;
    const uint32_t page = (word >> 4) & 0xFu;
    const uint32_t orientation = word & 0xFu;
    if (page > kLastPage || orientation > kLastOrientation) return std::nullopt;
    return Resume{static_cast<Page>(page), static_cast<Orientation>(orientation)};
}

std::string page_code(Page) { return ""; }

std::optional<Page> page_from_code(const std::string &) { return std::nullopt; }

std::optional<Page> PageKeeper::due(Page, int64_t) { return std::nullopt; }

std::string off_label(const std::optional<WallTime> &time)
{
    if (!time) return "OFF";
    return "OFF SINCE " + clock_lines(time).front();
}

}  // namespace hud
