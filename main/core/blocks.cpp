#include "blocks.h"

namespace hud {

const Session *first_session(const Snapshot &, std::string_view) { return nullptr; }

Rect agent_half(const Rect &, int) { return {}; }

Rect half_mascot(const Rect &, std::string_view) { return {}; }

Rect row_mascot(const Rect &, std::string_view) { return {}; }

}  // namespace hud
