#pragma once

// The debug pages opened from About (HUD-046): the system, the link and the battery, and the
// problems met since boot. Never the Wi-Fi password, the HUD token, aHerald's URL or snapshot
// content: what reaches DebugInfo and the problem log is named by the device glue for that.

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace hud {

// A problem for the debug pages; the log itself is diag.h's ProblemLog (HUD-059).
struct LoggedProblem {
    int64_t ms = 0;     // when it happened, on this boot's millisecond counter (earlier: negative)
    std::string what;   // "<stage>: <error>", folded to ASCII and cut
    bool known = true;  // false: from an earlier boot whose time is not known
};

// What the device glue reads for the debug pages, each time one is drawn.
struct DebugInfo {
    // System
    std::string reset;  // why the device last started: "POWER ON", "PANIC", ...
    int64_t uptime_ms = 0;
    int heap_k = -1;      // free internal heap, KiB; -1 unknown
    int heap_min_k = -1;  // its lowest since boot
    int psram_k = -1;     // free PSRAM, KiB
    int stack_used = -1;  // the main task's stack, the most used since the start, bytes; -1 unknown
    int stack_size = -1;  // and its size (HUD-071)
    std::string woke;     // what last woke the display loop ("minute", "button", ...)
    int full_refreshes = 0;
    int partial_refreshes = 0;
    // Link
    std::optional<int> rssi;          // the Wi-Fi signal, dBm, while joined
    std::optional<int64_t> poll_ms;   // local time of the last poll aHerald answered
    // Battery
    std::optional<int> mv;  // the battery's voltage
    std::optional<int> ma;  // its average current, negative while it discharges
    int percent = -1;
    bool external = false;
    bool charging = true;   // on the cable, whether eco charge lets it charge (HUD-045)
    std::string run;        // the run on battery (HUD-043)
    std::string probe;      // the probe build's touch panel averages (HUD-043 step 8)
    // Problems
    std::vector<LoggedProblem> problems;  // the newest first
    size_t problems_total = 0;
};

constexpr int kDebugPages = 2;
// Marks a line of a debug page as a heading inside it, drawn as large as the page's title.
constexpr char kDebugHeading = '\x01';

// The lines of debug page `page`, its title first: 0 the system, with the battery and the link under
// their own headings (lines starting with kDebugHeading), 1 the log of problems; OK steps through
// them after About's own view (HUD-046, HUD-052). `links` are link_lines() (the link and the
// token's state, HUD-048), `data_age_ms` is how old the data is (none without), `local_ms` the time
// now.
std::vector<std::string> debug_lines(const DebugInfo &info, int page, const std::vector<std::string> &links,
                                     std::optional<int64_t> data_age_ms, int64_t local_ms);

}  // namespace hud
