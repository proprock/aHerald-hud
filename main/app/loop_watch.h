#pragma once

#include "esp_err.h"
#include "watchdog.h"

namespace app {

// The display loop's watchdog (HUD-066). After a restart by the task watchdog, logs the stage the
// loop stood in ("watchdog: stuck in <stage> at <ms> ms", next to "start: watchdog"); then forgets
// the mark. Call once early at boot, after debug_log_open().
void loop_watch_report();

// Subscribes the calling task, the display loop, to the task watchdog: a loop that does not pass
// within CONFIG_ESP_TASK_WDT_TIMEOUT_S restarts the device, keeping the logs.
esp_err_t loop_watch_start();

// One pass of the loop: feeds the watchdog; a debug build logs each new peak of the stack used.
void loop_watch_pass();

// The stage the loop enters, marked in RTC memory.
void loop_watch_stage(hud::LoopStage stage);

}  // namespace app
