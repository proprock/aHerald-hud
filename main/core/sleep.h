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
    // True when the device should sleep now; called on every pass of the display loop. Never while
    // the weather station mode (HUD-087) keeps the radio off by choice.
    bool due(int64_t now_ms, bool external, bool out_of_reach, const View &view, bool station = false);

private:
    int64_t quiet_since_ms_ = 0;
};

// The status bar's middle while the device sleeps: "SLEEPING SINCE HH:MM" (the time it fell asleep),
// "SLEEPING" when the time is unknown.
std::string sleeping_label(const std::optional<WallTime> &time);

// What a wake from deep sleep resumes (HUD-049): the page it showed, kept in one word of RTC
// memory, which deep sleep keeps and a power cycle does not. The orientation is the
// accelerometer's at every start (HUD-074).
struct Resume {
    Page page = Page::Home;
    // Forecasts failed in a row before a timer wake in the weather station mode (HUD-089), up to
    // kResumeFailures; the retry after the next failure follows from it.
    int failures = 0;
};
constexpr int kResumeFailures = 15;
uint32_t encode_resume(const Resume &resume);
// Empty for a word that encode_resume() did not make (RTC memory after a power cycle).
std::optional<Resume> decode_resume(uint32_t word);

// The page shown, kept in NVS across any start (HUD-072): a stable code per page, so a firmware
// with other pages opens Home for a code it does not know; nothing for one it does not know.
std::string page_code(Page page);
std::optional<Page> page_from_code(const std::string &code);

// When to write the page shown to NVS (HUD-072): once it has stayed kSettleMs and differs from the
// one written, so paging through does not wear the flash.
class PageKeeper {
public:
    static constexpr int64_t kSettleMs = 10'000;
    explicit PageKeeper(Page written) : written_(written), shown_(written) {}
    // The page to write now, if any; call with the page shown at each pass.
    std::optional<Page> due(Page shown, int64_t local_ms);
    // The page was written.
    void written(Page page) { written_ = page; }
    Page written_page() const { return written_; }

private:
    Page written_;
    Page shown_;
    int64_t since_ = 0;
};

// The same when switching off (HUD-049): "OFF SINCE HH:MM", "OFF" when the time is unknown.
std::string off_label(const std::optional<WallTime> &time);

}  // namespace hud
