#include "debug.h"

#include <algorithm>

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

}  // namespace

void ProblemLog::add(int64_t ms, std::string_view what)
{
    LoggedProblem problem{ms, ascii_fold(what, kChars)};
    if (problem.what.size() > kChars) problem.what.resize(kChars);
    if (ring_.size() < kCapacity) {
        ring_.push_back(std::move(problem));
    } else {
        ring_[next_] = std::move(problem);
    }
    next_ = (next_ + 1) % kCapacity;
    ++total_;
}

std::vector<LoggedProblem> ProblemLog::newest_first() const
{
    std::vector<LoggedProblem> kept;
    for (size_t i = 0; i < ring_.size(); ++i) {
        kept.push_back(ring_[(next_ + kCapacity - 1 - i) % kCapacity]);
    }
    return kept;
}

std::vector<std::string> debug_lines(const DebugInfo &info, int page, const std::vector<std::string> &links,
                                     std::optional<int64_t> data_age_ms, int64_t local_ms, int from)
{
    std::vector<std::string> lines;
    if (page == 0) {
        lines.push_back("SYSTEM");
        lines.push_back("RESET: " + upper(info.reset));
        lines.push_back("UP " + upper(format_duration(info.uptime_ms / 1000)));
        lines.push_back("HEAP " + kib(info.heap_k) + ", MIN " + kib(info.heap_min_k));
        lines.push_back("PSRAM " + kib(info.psram_k) + " FREE");
        lines.push_back("WOKE: " + upper(info.woke));
        lines.push_back("REFRESHES: " + std::to_string(info.full_refreshes) + " FULL, " +
                        std::to_string(info.partial_refreshes) + " PARTIAL");
    } else if (page == 1) {
        lines.push_back("LINK & BATTERY");
        lines.insert(lines.end(), links.begin(), links.end());
        lines.push_back(info.rssi ? "WI-FI: " + std::to_string(*info.rssi) + " DBM" : "WI-FI: NOT JOINED");
        lines.push_back(data_age_ms ? "DATA: " + ago(*data_age_ms) : "DATA: NONE");
        lines.push_back(info.poll_ms ? "POLL: " + ago(local_ms - *info.poll_ms) : "POLL: NONE");
        lines.push_back("BATTERY: " + (info.percent >= 0 ? std::to_string(info.percent) : std::string("--")) +
                        "%, " + known(info.mv) + " MV, " + known(info.ma) + " MA");
        lines.push_back(!info.external  ? "CHARGER: ON BATTERY"
                        : info.charging ? "CHARGER: CHARGING"
                                        : "CHARGER: HELD BY ECO CHARGE");
        if (!info.run.empty()) lines.push_back(info.run);
    } else {
        const int kept = static_cast<int>(info.problems.size());
        from = kept == 0 ? 0 : std::clamp(from, 0, kept - 1);
        std::string head = "PROBLEMS";
        if (from > 0) {
            head += " FROM " + std::to_string(from + 1) + " OF " + std::to_string(kept);
        } else if (info.problems_total > info.problems.size()) {
            head += ", LAST " + std::to_string(info.problems.size()) + " OF " +
                    std::to_string(info.problems_total);
        }
        lines.push_back(head);
        if (info.problems.empty()) lines.push_back("NONE SINCE BOOT");
        for (int i = from; i < kept; ++i) {
            const LoggedProblem &problem = info.problems[static_cast<size_t>(i)];
            lines.push_back(ago(local_ms - problem.ms) + " " + problem.what);
        }
    }
    return lines;
}

}  // namespace hud
