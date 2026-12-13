#pragma once

// The core dump a panic leaves in flash (HUD-082), in a debug build only: after a restart by a
// panic or a watchdog the start logs where it stopped. The dump itself is read by hand
// (README.md, "Reading a core dump").

#include "esp_system.h"

namespace app {

// After a restart by a panic or a watchdog, logs the dump's task, PC and exception cause as a
// problem and its first backtrace entries as debug events; after any other start, nothing.
void core_dump_report(esp_reset_reason_t reason);

// A build with AHUD_PANIC_TEST panics on purpose a minute after boot, to check that a
// dump is written and read back; never in a build for use.
void panic_test_start();

}  // namespace app
