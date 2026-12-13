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
// A `204` to a poll that asked with `asked_rev`: that source's snapshot is still current.
void model_confirm(Source source, uint64_t asked_rev);
// A `401`: unless USB data is fresh, shows "provision again" and stops Wi-Fi polling.
void model_refused(Source source);
// The rev a Wi-Fi poll asks with: 0 for a full snapshot unless the one shown came over Wi-Fi.
uint64_t model_poll_rev();
// True after a current `401`: Wi-Fi does not poll again until the device is provisioned again.
bool model_polling_stopped();
// Milliseconds until the last USB snapshot or heartbeat stops being fresh; 0 when it is not.
int64_t model_usb_fresh_left_ms();
// The cable was pulled: USB is gone at once (HUD-069); the caller redraws.
void model_cable_out();
// The weather station mode began or ended (HUD-087). Beginning, the snapshot is let go, so the
// pages wait for aHerald, and what Wi-Fi brings while it lasts (a poll already out) is dropped;
// after it the next data comes whole.
void model_station(bool on);
// Whether the data shown came over USB (HUD-073).
bool model_usb_data();
// True once after a session started to need you.
bool model_take_cue();
void model_read(const std::function<void(const hud::HudState &, hud::Transport)> &reader);
int64_t now_ms();

}  // namespace app
