#include "probe.h"

#include <algorithm>

namespace hud {

bool ProbeRetry::due(bool missing, int64_t now_ms)
{
    if (!missing || now_ms - last_ms_ < pause_ms_) return false;
    last_ms_ = now_ms;
    pause_ms_ = std::min(2 * pause_ms_, kProbeMaxPauseMs);
    return true;
}

}  // namespace hud
