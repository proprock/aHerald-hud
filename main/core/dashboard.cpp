#include "dashboard.h"

namespace hud {

DashboardLayout dashboard_layout(const Rect &) { return {}; }

DashboardText dashboard_text(const Snapshot &, int64_t, size_t, size_t) { return {}; }

}  // namespace hud
