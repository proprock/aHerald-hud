#include "watchdog.h"

namespace hud {

void mark_stage(LoopMark &, LoopStage, int64_t) {}

void clear_mark(LoopMark &) {}

std::string watchdog_line(const LoopMark &) { return ""; }

}  // namespace hud
