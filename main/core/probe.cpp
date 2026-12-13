#include "probe.h"

namespace hud {

bool ProbeRetry::due(bool, int64_t)
{
    (void)last_ms_;
    (void)pause_ms_;
    return false;
}

}  // namespace hud
