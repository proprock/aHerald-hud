#pragma once

// The HUD state shared by the USB and Wi-Fi links and the display loop, behind one mutex.

#include <functional>

#include "hud_state.h"
#include "message.h"
#include "render.h"

namespace app {

enum class Source { Usb, WiFi };

void model_init();
// Applies a snapshot or heartbeat from `source`. While USB data is fresh, Wi-Fi data is ignored.
void model_apply(const hud::Message &message, Source source);
// A `204` poll: the Wi-Fi snapshot is still current.
void model_confirm(Source source);
void model_problem(hud::Problem problem);
// True while the last USB snapshot or heartbeat is fresh.
bool model_usb_fresh();
uint64_t model_rev();
// True once after a session started to need you.
bool model_take_cue();
void model_read(const std::function<void(const hud::HudState &, hud::Transport)> &reader);
int64_t now_ms();

}  // namespace app
