#include "debug.h"

#include "text.h"

namespace hud {

namespace {

std::string ago(int64_t ms)
{
    return ms < 1000 ? std::string("NOW") : upper(format_duration(ms / 1000)) + " AGO";
}

std::string known(std::optional<int> value)
{
    return value ? std::to_string(*value) : std::string("--");
}

std::string kib(int value)
{
    return (value >= 0 ? std::to_string(value) : std::string("--")) + "K";
}

// Bytes as KiB with one decimal ("4.2K"), "--K" when unknown.
std::string kib_tenths(int bytes)
{
    if (bytes < 0) return "--K";
    const int tenths = bytes * 10 / 1024;
    return std::to_string(tenths / 10) + "." + std::to_string(tenths % 10) + "K";
}

}  // namespace

std::vector<std::string> debug_lines(const DebugInfo &info, int page, const std::vector<std::string> &links,
                                     std::optional<int64_t> data_age_ms, int64_t local_ms)
{
    std::vector<std::string> lines;
    if (page == 0) {
        lines.push_back("SYSTEM");
        lines.push_back("RESET: " + upper(info.reset));
        lines.push_back("UP " + upper(format_duration(info.uptime_ms / 1000)));
        lines.push_back("HEAP " + kib(info.heap_k) + ", MIN " + kib(info.heap_min_k));
        lines.push_back("PSRAM " + kib(info.psram_k) + " FREE");
        lines.push_back("STACK " + kib_tenths(info.stack_used) + " OF " +
                        kib(info.stack_size >= 0 ? info.stack_size / 1024 : -1));
        lines.push_back("WOKE: " + upper(info.woke));
        lines.push_back("REFRESHES: " + std::to_string(info.full_refreshes) + " FULL, " +
                        std::to_string(info.partial_refreshes) + " PARTIAL");
        lines.push_back(std::string(1, kDebugHeading) + "BATTERY");
        lines.push_back("BATTERY: " + (info.percent >= 0 ? std::to_string(info.percent) : std::string("--")) +
                        "%, " + known(info.mv) + " MV, " + known(info.ma) + " MA");
        lines.push_back(!info.external  ? "CHARGER: ON BATTERY"
                        : info.charging ? "CHARGER: CHARGING"
                                        : "CHARGER: HELD BY ECO CHARGE");
        if (!info.run.empty()) lines.push_back(info.run);
        if (!info.probe.empty()) lines.push_back(info.probe);
        lines.push_back(std::string(1, kDebugHeading) + "LINK");
        lines.insert(lines.end(), links.begin(), links.end());
        lines.push_back(info.rssi ? "WI-FI: " + std::to_string(*info.rssi) + " DBM" : "WI-FI: NOT JOINED");
        lines.push_back(data_age_ms ? "DATA: " + ago(*data_age_ms) : "DATA: NONE");
        lines.push_back(info.poll_ms ? "POLL: " + ago(local_ms - *info.poll_ms) : "POLL: NONE");
    } else {
        std::string head = "LOG";
        if (info.problems_total > info.problems.size()) {
            head += ", LAST " + std::to_string(info.problems.size()) + " OF " +
                    std::to_string(info.problems_total);
        }
        lines.push_back(head);
        // Kept through restarts (HUD-059): one from an earlier boot whose time is unknown is EARLIER.
        if (info.problems.empty()) lines.push_back("NONE");
        for (const LoggedProblem &problem : info.problems) {
            lines.push_back((problem.known ? ago(local_ms - problem.ms) : std::string("EARLIER")) + " " +
                            problem.what);
        }
    }
    return lines;
}

}  // namespace hud
