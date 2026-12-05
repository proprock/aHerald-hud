#include "debug.h"

namespace hud {

void ProblemLog::add(int64_t, std::string_view)
{
    (void)next_;
}

std::vector<LoggedProblem> ProblemLog::newest_first() const
{
    return {};
}

std::vector<std::string> debug_lines(const DebugInfo &, int, const std::string &, std::optional<int64_t>,
                                     int64_t)
{
    return {};
}

}  // namespace hud
