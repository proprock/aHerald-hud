#include "debug_log.h"

#include <mutex>

#include "model.h"

namespace app {

namespace {
std::mutex s_lock;
hud::ProblemLog s_log;
}  // namespace

void debug_problem(const std::string &what)
{
    const std::lock_guard<std::mutex> hold(s_lock);
    s_log.add(now_ms(), what);
}

void debug_problem(const char *stage, esp_err_t error)
{
    debug_problem(std::string(stage) + ": " + esp_err_to_name(error));
}

void debug_problems(std::vector<hud::LoggedProblem> &problems, size_t &total)
{
    const std::lock_guard<std::mutex> hold(s_lock);
    problems = s_log.newest_first();
    total = s_log.total();
}

}  // namespace app
