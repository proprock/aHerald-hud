#include "debug_log.h"

#include <atomic>
#include <mutex>

#include "esp_attr.h"
#include "model.h"

namespace app {

namespace {

// RTC memory, not initialised at boot: the stores check themselves and start empty when it holds
// nothing of theirs (HUD-059).
RTC_NOINIT_ATTR hud::ProblemStore s_problem_store;
RTC_NOINIT_ATTR hud::PowerStore s_power_store;

#if AHUD_DEBUG_LOG
// The debug log (HUD-059): about 256 KB of PSRAM, not initialised at boot either, so it outlives a
// software restart or a panic but not deep sleep or a power loss.
constexpr size_t kEvents = 256 * 1024 / sizeof(hud::EventEntry);
EXT_RAM_NOINIT_ATTR hud::EventHead s_event_head;
EXT_RAM_NOINIT_ATTR hud::EventEntry s_events[kEvents];
#endif

std::mutex s_lock;
// The wall clock: UTC milliseconds minus now_ms(), once known.
std::atomic<int64_t> s_utc_base{0};
std::atomic<bool> s_utc_known{false};
std::atomic<uint32_t> s_polls{0};
std::atomic<uint32_t> s_failed{0};

hud::ProblemLog &problems_locked()
{
    static hud::ProblemLog log(s_problem_store);
    return log;
}

hud::PowerLog &power_locked()
{
    static hud::PowerLog log(s_power_store);
    return log;
}

#if AHUD_DEBUG_LOG
hud::EventLog &events_locked()
{
    static hud::EventLog log(s_event_head, s_events, kEvents);
    return log;
}
#endif

}  // namespace

void debug_log_open()
{
    const std::lock_guard<std::mutex> hold(s_lock);
    problems_locked();
#if AHUD_DEBUG_LOG
    events_locked();
#endif
    // Why the power log started empty, if it did, next to the start it belongs to: a power loss
    // gives "magic", a store damaged over deep sleep "crc" and where (HUD-059). At most 38
    // characters, as the problem log keeps.
    const std::string cleared = power_locked().cleared();
    if (!cleared.empty()) {
        const std::string what = "power log cleared: " + cleared;
        problems_locked().add(std::nullopt, now_ms(), what);
#if AHUD_DEBUG_LOG
        events_locked().add(std::nullopt, now_ms(), what);
#endif
    }
}

#if AHUD_DEBUG_LOG
void debug_event(const std::string &what)
{
    const std::optional<int64_t> utc = debug_utc();
    const std::lock_guard<std::mutex> hold(s_lock);
    events_locked().add(utc, now_ms(), what);
}

hud::EventPage debug_events(uint64_t from)
{
    const std::lock_guard<std::mutex> hold(s_lock);
    return events_locked().page(from, hud::kLogPageEvents);
}
#endif

void debug_clock(std::optional<int64_t> utc_seconds)
{
    if (!utc_seconds) return;
    s_utc_base.store(*utc_seconds * 1000 - now_ms());
    s_utc_known.store(true);
}

std::optional<int64_t> debug_utc()
{
    if (!s_utc_known.load()) return std::nullopt;
    return (s_utc_base.load() + now_ms()) / 1000;
}

void debug_problem(const std::string &what)
{
    const std::optional<int64_t> utc = debug_utc();
    const std::lock_guard<std::mutex> hold(s_lock);
    problems_locked().add(utc, now_ms(), what);
#if AHUD_DEBUG_LOG
    events_locked().add(utc, now_ms(), "problem: " + what);
#endif
}

void debug_milestone(const std::string &what)
{
    const std::optional<int64_t> utc = debug_utc();
    const std::lock_guard<std::mutex> hold(s_lock);
    problems_locked().add(utc, now_ms(), what);
#if AHUD_DEBUG_LOG
    events_locked().add(utc, now_ms(), what);
#endif
}

void debug_problem(const char *stage, esp_err_t error)
{
    debug_problem(std::string(stage) + ": " + esp_err_to_name(error));
}

void debug_problems(std::vector<hud::LoggedProblem> &problems, size_t &total)
{
    const std::optional<int64_t> utc = debug_utc();
    const std::lock_guard<std::mutex> hold(s_lock);
    problems = problems_locked().newest_first(utc, now_ms());
    total = problems_locked().total();
}

void debug_problems_sent(std::vector<std::pair<int64_t, std::string>> &problems, size_t &total)
{
    const std::optional<int64_t> utc = debug_utc();
    const std::lock_guard<std::mutex> hold(s_lock);
    problems = problems_locked().oldest_first(utc, now_ms());
    total = problems_locked().total();
}

void power_log_add(const hud::PowerRow &row)
{
    const std::lock_guard<std::mutex> hold(s_lock);
    power_locked().add(row);
}

std::vector<hud::PowerRow> power_log_rows()
{
    const std::lock_guard<std::mutex> hold(s_lock);
    return power_locked().oldest_first();
}

void power_count_poll(bool answered) { ++(answered ? s_polls : s_failed); }

void power_polls(uint32_t &answered, uint32_t &failed)
{
    answered = s_polls.load();
    failed = s_failed.load();
}

}  // namespace app
