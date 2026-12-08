#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "debug.h"
#include "diag.h"
#include "esp_err.h"

namespace app {

// The problem log and the power log (HUD-046, HUD-059), kept in RTC memory: they outlive deep sleep
// and restarts other than a power loss. Opened at the first call; call debug_log_open() early at
// boot so the boot is counted before anything is logged.
void debug_log_open();

// Records a problem for the debug pages and the diagnostics as "<stage>: <error>". Only a stage
// and an error's name: never the Wi-Fi password, the HUD token, aHerald's URL or snapshot content.
void debug_problem(const char *stage, esp_err_t error);
void debug_problem(const std::string &what);

// The problems kept, the newest first, for the debug pages, and how many there were.
void debug_problems(std::vector<hud::LoggedProblem> &problems, size_t &total);
// The same, the oldest first with Unix seconds, for the diagnostics.
void debug_problems_sent(std::vector<std::pair<int64_t, std::string>> &problems, size_t &total);

// The wall clock as the display loop knows it, so problems logged from any task carry the time.
void debug_clock(std::optional<int64_t> utc_seconds);
std::optional<int64_t> debug_utc();

// The power log's rows.
void power_log_add(const hud::PowerRow &row);
std::vector<hud::PowerRow> power_log_rows();

// Polls aHerald answered and those it did not, since boot (HUD-059).
void power_count_poll(bool answered);
void power_polls(uint32_t &answered, uint32_t &failed);

}  // namespace app
