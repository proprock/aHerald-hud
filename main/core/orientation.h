#pragma once

// Which way the Sticky stands, and turning a frame drawn upright into the panel's own 800 x 480
// layout. Pure, so the choice and the pixel mapping are tested on the host.

#include <cstdint>

#include "canvas.h"

namespace hud {

// How the device stands, as Seeed's accelerometer driver reports it (StickyImuOrientation):
// the arrow names the side of the case that points down.
enum class Gravity { Unknown, ArrowUp, ArrowDown, ArrowLeft, ArrowRight, FaceUp, FaceDown };

// The frame's rotation on the panel, clockwise. Landscape is the panel's own 800 x 480.
enum class Orientation { Landscape, Portrait, LandscapeFlipped, PortraitFlipped };

// The orientation for a stable reading: standing on any edge picks it; lying flat or an unknown
// reading keeps `current`.
Orientation orientation_for(Gravity gravity, Orientation current);

// The upright frame's size: 800 x 480 or 480 x 800.
int frame_width(Orientation orientation);
int frame_height(Orientation orientation);

// Copies the upright `frame` (frame_width x frame_height) into the panel's 800 x 480 `panel`,
// turned so it reads upright on a device standing that way.
void rotate_into(const Canvas &frame, Canvas &panel, Orientation orientation);

}  // namespace hud
