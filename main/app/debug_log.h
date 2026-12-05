#pragma once

#include <string>
#include <vector>

#include "debug.h"
#include "esp_err.h"

namespace app {

// Records a problem for the debug pages (HUD-046) as "<stage>: <error>". Only a stage and an
// error's name: never the Wi-Fi password, the HUD token, aHerald's URL or snapshot content.
void debug_problem(const char *stage, esp_err_t error);
void debug_problem(const std::string &what);

// The problems kept since boot, the newest first, and how many there were.
void debug_problems(std::vector<hud::LoggedProblem> &problems, size_t &total);

}  // namespace app
