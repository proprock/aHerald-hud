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

std::string title(const char *name, int page)
{
    return std::string(name) + " " + std::to_string(page + 1) + "/" + std::to_string(kDebugPages);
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

std::vector<std::string> debug_lines(const DebugInfo &info, int page, const std::string &link,
                                     std::optional<int64_t> data_age_ms, int64_t local_ms)
{
    std::vector<std::string> lines;
    if (page == 0) {
        lines.push_back(title("SYSTEM", page));
        lines.push_back("RESET: " + upper(info.reset));
        lines.push_back("UP " + upper(format_duration(info.uptime_ms / 1000)));
        lines.push_back("HEAP " + kib(info.heap_k) + ", MIN " + kib(info.heap_min_k));
        lines.push_back("PSRAM " + kib(info.psram_k) + " FREE");
        lines.push_back("WOKE: " + upper(info.woke));
        lines.push_back("REFRESHES: " + std::to_string(info.full_refreshes) + " FULL, " +
                        std::to_string(info.partial_refreshes) + " PARTIAL");
    } else if (page == 1) {
        lines.push_back(title("LINK & BATTERY", page));
        lines.push_back("LINK: " + link);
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
        std::string head = title("PROBLEMS", page);
        if (info.problems_total > info.problems.size()) {
            head += ", LAST " + std::to_string(info.problems.size()) + " OF " +
                    std::to_string(info.problems_total);
        }
        lines.push_back(head);
        if (info.problems.empty()) lines.push_back("NONE SINCE BOOT");
        for (const LoggedProblem &problem : info.problems) {
            lines.push_back(ago(local_ms - problem.ms) + " " + problem.what);
        }
    }
    return lines;
}

}  // namespace hud
