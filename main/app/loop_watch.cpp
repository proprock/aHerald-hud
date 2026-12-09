#include "loop_watch.h"

#include <type_traits>

#include "debug_log.h"
#include "esp_attr.h"
#include "esp_system.h"
#include "esp_task_wdt.h"
#include "model.h"

namespace app {

namespace {

// RTC memory, not initialised at boot: it outlives the watchdog's restart (HUD-066).
RTC_NOINIT_ATTR hud::LoopMark s_mark;
static_assert(std::is_trivially_default_constructible_v<hud::LoopMark>);

bool s_watched = false;

}  // namespace

void loop_watch_report()
{
    if (esp_reset_reason() == ESP_RST_TASK_WDT) debug_milestone(hud::watchdog_line(s_mark));
    hud::clear_mark(s_mark);
}

esp_err_t loop_watch_start()
{
    const esp_err_t result = esp_task_wdt_add(nullptr);
    s_watched = result == ESP_OK;
    return result;
}

void loop_watch_pass()
{
    if (s_watched) esp_task_wdt_reset();
}

void loop_watch_stage(hud::LoopStage stage) { hud::mark_stage(s_mark, stage, now_ms()); }

}  // namespace app
