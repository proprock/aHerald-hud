#include "keyboard.h"

namespace hud {

std::vector<Key> keyboard_keys(const Keyboard &) { return {}; }
std::string key_label(const Key &, const Keyboard &) { return ""; }
KeyResult press_key(Keyboard &, int) { return KeyResult::None; }
void move_key(Keyboard &, int) {}
std::string masked(const Keyboard &) { return ""; }

}  // namespace hud
