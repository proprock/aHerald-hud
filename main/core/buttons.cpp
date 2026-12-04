#include "buttons.h"

namespace hud {

Click click_for(const Prefs &, Button) { return Click::None; }
Click click_for(const Prefs &, GestureKind) { return Click::None; }
int click_ms(Click) { return 0; }

}  // namespace hud
