#pragma once

#include <cstdint>
#include <string>

namespace hud {

// Where the display loop is (HUD-066): marked in RTC memory as it goes, so after the task watchdog
// restarts a stuck loop the next start can say where it stood.
enum class LoopStage : uint32_t {
    Draw = 1,   // drawing a page and refreshing the panel
    Sleep = 2,  // going to deep sleep or off
    Power = 3,  // the cable, the charger and the pace
    Wait = 4,   // waiting for the next event
    Event = 5,  // acting on an event
};

// Plain data with no default member initialisers: a constructor would clear it in RTC memory at
// every start.
struct LoopMark {
    uint32_t magic;
    uint32_t stage;
    uint32_t since_ms;  // milliseconds since that boot, as the debug log counts them
    uint32_t crc;
};

// Marks the stage the loop enters at `now_ms` since boot.
void mark_stage(LoopMark &mark, LoopStage stage, int64_t now_ms);

// Forgets the mark, so a later restart does not report an old one.
void clear_mark(LoopMark &mark);

// The line a start after the watchdog logs, at most 38 characters as the problem log keeps:
// "watchdog: stuck in draw at 63021 ms", or "watchdog: stage unknown" when the mark is missing or
// damaged.
std::string watchdog_line(const LoopMark &mark);

// The main task's stack peak since the start (HUD-066): the line for the debug log when a reading
// of the bytes used beats every earlier one, "stack: main peak 5120 of 16384 bytes"; empty
// otherwise.
class StackPeak {
public:
    explicit StackPeak(uint32_t size) : size_(size) {}
    std::string take(uint32_t used);

private:
    uint32_t size_;
    uint32_t peak_ = 0;
};

}  // namespace hud
