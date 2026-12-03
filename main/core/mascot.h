#pragma once

// The harness mascots, made at build time from assets/mascots by scripts/mascots.py (HUD-004).

#include <cstdint>
#include <string_view>

#include "canvas.h"

namespace hud {

// A square image in the panel's four grey levels, packed like the canvas.
struct Mascot {
    int size = 0;
    const uint8_t *data = nullptr;

    explicit operator bool() const { return data != nullptr; }
};

// The largest image of `harness`'s mascot no taller than `max_size`; empty when the harness has no
// mascot (only harnesses with usage have one) or no image fits.
Mascot mascot_for(std::string_view harness, int max_size);

// The image's grey level at (x, y), 0 black to 3 white; -1 outside it or without an image.
int mascot_pixel(const Mascot &mascot, int x, int y);

// Draws the image with its top left at (x, y), white pixels too, with its four grey levels; the
// refresh policy (refresh.h, HUD-010) keeps partial refreshes off them.
void draw_mascot(Canvas &canvas, int x, int y, const Mascot &mascot);

}  // namespace hud
