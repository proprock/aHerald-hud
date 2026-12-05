#pragma once

// Deep sleep on battery when no network is in reach (HUD-044). Pure: the device glue reports what
// it sees and asks whether to sleep; waking is a restart.

#include <cstdint>
#include <optional>
#include <string>

#include "clock.h"
#include "nav.h"
#include "orientation.h"
#include "pages.h"

namespace hud {

// How long without a button or a touch before the device may sleep.
constexpr int64_t kSleepQuietMs = 180'000;

// Whether `failed_rounds` failed rounds of joining in a row (the Wi-Fi task's count) mean no saved
// network is in reach: the reconnect delay reached its longest (`reconnect_delay_ms`), the device
// waited it once and the round after it failed too.
bool out_of_reach(int failed_rounds);

// Decides when the device sleeps: on battery, with no saved network in reach, no input for
// kSleepQuietMs and the Wi-Fi screen not waiting for a scan or a join. Any input or the cable starts
// the quiet minutes again; the device's start counts as input.
class SleepRule {
public:
    // A button press or a touch.
    void input(int64_t now_ms);
    // True when the device should sleep now; called on every pass of the display loop.
    bool due(int64_t now_ms, bool external, bool out_of_reach, const View &view);

private:
    int64_t quiet_since_ms_ = 0;
};

// The status bar's middle while the device sleeps: "SLEEPING SINCE HH:MM" (the time it fell asleep),
// "SLEEPING" when the time is unknown.
std::string sleeping_label(const std::optional<WallTime> &time);

// What a wake from deep sleep resumes (HUD-049): the page and the orientation it showed, kept in
// one word of RTC memory, which deep sleep keeps and a power cycle does not.
struct Resume {
    Page page = Page::Home;
    Orientation orientation = Orientation::Landscape;
};
uint32_t encode_resume(const Resume &resume);
// Empty for a word that encode_resume() did not make (RTC memory after a power cycle).
std::optional<Resume> decode_resume(uint32_t word);

// The same when switching off (HUD-049): "OFF SINCE HH:MM", "OFF" when the time is unknown.
std::string off_label(const std::optional<WallTime> &time);

}  // namespace hud
