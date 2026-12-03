#pragma once

// How a drawn frame reaches the panel (HUD-010). The panel shows four grey levels only after a full
// greyscale refresh; a black-and-white partial refresh is quicker and does not flash, but it would
// spoil greys it passes over. So a frame with greys is refreshed partly only inside the rectangle
// that changed, and only when no grey lies in it; anything else is a full refresh.

#include <cstdint>

#include "render.h"

namespace hud {

enum class Refresh { None, Partial, Full };

struct RefreshPlan {
    Refresh kind = Refresh::None;
    // The frame to show has grey pixels: a full refresh is a greyscale one.
    bool grey = false;
    // For Partial: the canvas rectangle to refresh, its left edge and width multiples of 8 (whole
    // bytes of the panel's 1-bit rows). The whole frame when neither frame has greys.
    Rect area;
};

// Compares the frame on the panel (`shown`) with the next one, both canvases of `width` x `height`
// packed four pixels a byte with `stride` bytes a row. `force_full` asks for a full refresh anyway
// (the first frame, OK pressed, after a failure).
RefreshPlan plan_refresh(const uint8_t *shown, const uint8_t *next, int width, int height, int stride,
                         bool force_full);

}  // namespace hud
