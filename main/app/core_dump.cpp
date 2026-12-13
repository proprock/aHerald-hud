#include "core_dump.h"

#include <cinttypes>
#include <cstdio>
#include <string>

#include "debug_log.h"
#include "sdkconfig.h"

#if CONFIG_ESP_COREDUMP_ENABLE_TO_FLASH
#include "esp_core_dump.h"
#endif
#if AHUD_PANIC_TEST
#include "esp_timer.h"
#endif

namespace app {

void core_dump_report(esp_reset_reason_t reason)
{
#if CONFIG_ESP_COREDUMP_ENABLE_TO_FLASH
    if (reason != ESP_RST_PANIC && reason != ESP_RST_INT_WDT && reason != ESP_RST_TASK_WDT &&
        reason != ESP_RST_WDT) {
        return;
    }
    const esp_err_t check = esp_core_dump_image_check();
    if (check != ESP_OK) {
        debug_problem("core dump", check);
        return;
    }
    static esp_core_dump_summary_t summary;  // about 300 bytes: not on the boot's stack
    const esp_err_t read = esp_core_dump_get_summary(&summary);
    if (read != ESP_OK) {
        debug_problem("core dump summary", read);
        return;
    }
    char line[64];
    std::snprintf(line, sizeof line, "core dump: %.15s pc %08" PRIx32 " cause %" PRIu32,
                  summary.exc_task, summary.exc_pc, summary.ex_info.exc_cause);
    debug_problem(std::string(line));
    // The backtrace four entries a line, at most eight; `idf.py coredump-info` gives all of it.
    const uint32_t depth = summary.exc_bt_info.depth < 8 ? summary.exc_bt_info.depth : 8;
    for (uint32_t i = 0; i < depth; i += 4) {
        std::string bt = summary.exc_bt_info.corrupted ? "bt!" : "bt";
        for (uint32_t j = i; j < depth && j < i + 4; ++j) {
            char pc[12];
            std::snprintf(pc, sizeof pc, " %08" PRIx32, summary.exc_bt_info.bt[j]);
            bt += pc;
        }
        AHUD_EVENT(bt);
    }
#else
    (void)reason;
#endif
}

void panic_test_start()
{
#if AHUD_PANIC_TEST
    constexpr int64_t kPanicTestAfterUs = 60LL * 1000 * 1000;
    static esp_timer_handle_t timer = nullptr;
    esp_timer_create_args_t args = {};
    args.callback = [](void *) {
        // A store through a null pointer: a LoadStoreError panic in the timer task.
        volatile uint32_t *null_pointer = nullptr;
        *null_pointer = 1;
    };
    args.name = "panic_test";
    if (esp_timer_create(&args, &timer) == ESP_OK) esp_timer_start_once(timer, kPanicTestAfterUs);
#endif
}

}  // namespace app
