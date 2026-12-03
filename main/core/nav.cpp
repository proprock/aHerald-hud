#include "nav.h"

namespace hud {

Action Nav::press(Button, const HudState &, int) { return Action::None; }

View Nav::view(const HudState &) const { return View{page_, takeover_, setting_}; }

}  // namespace hud
