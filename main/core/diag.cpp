#include "diag.h"

namespace hud {

PowerLog::PowerLog(PowerStore &store) : store_(store) {}
void PowerLog::add(const PowerRow &) { (void)store_; }
std::vector<PowerRow> PowerLog::oldest_first() const { return {}; }

PowerMeter::PowerMeter(int64_t local_ms) : start_ms_(local_ms), last_ms_(local_ms) {}
void PowerMeter::pass(int64_t, bool)
{
    (void)start_ms_; (void)last_ms_; (void)still_; (void)still_ms_; (void)wakes_; (void)first_;
}
bool PowerMeter::due(int64_t) const { return false; }
PowerRow PowerMeter::take(int64_t, const PowerReading &, bool) { return {}; }

ProblemLog::ProblemLog(ProblemStore &store) : store_(store) {}
void ProblemLog::add(std::optional<int64_t>, int64_t, std::string_view) {}
std::vector<LoggedProblem> ProblemLog::newest_first(std::optional<int64_t>, int64_t) const { return {}; }
std::vector<std::pair<int64_t, std::string>> ProblemLog::oldest_first(std::optional<int64_t>, int64_t) const
{
    return {};
}
size_t ProblemLog::total() const { return (void)store_, 0; }

std::vector<std::string> diag_records(const DiagInput &) { return {}; }

}  // namespace hud
