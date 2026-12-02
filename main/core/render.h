#pragma once

// Draws the HUD on the Sticky's 800 x 480 canvas, in black and white only so every update can use
// the panel's partial refresh.

#include <cstdint>

#include "canvas.h"
#include "hud_state.h"

namespace hud {

enum class Page { Sessions, Quota };
enum class Transport { None, Usb, WiFi };

// What fills the screen below the status bar.
enum class Screen { Waiting, UpdateFirmware, Reprovision, NeedsYou, Sessions, Quota };

constexpr int kWidth = 800;
constexpr int kHeight = 480;
constexpr int kStatusBarHeight = 48;
constexpr int kRowHeight = 60;
constexpr int kMaxRows = 6;
constexpr int kQuotaBarX = 140;
constexpr int kQuotaBarWidth = 480;

// The screen for this state and the page the buttons chose: a problem first, then waiting for
// data, then any session that needs you, then the chosen page.
Screen screen_for(const HudState &state, Page page);

void render(Canvas &canvas, const HudState &state, Page page, Transport transport,
            int64_t local_ms);

}  // namespace hud
