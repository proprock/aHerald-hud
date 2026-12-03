#pragma once

// The Clock's large time drawn with round strokes instead of the 5x7 font scaled up (HUD-017):
// the digits, ':' and '-' as lines and arcs of one thickness with round ends, smooth at any height.
// Black and white only, so a minute's change stays a partial refresh. Pure.

#include <string>

#include "canvas.h"

namespace hud {

// The width `value` ("14:05", "--:--") takes at `height` pixels; other characters take none.
int clock_digits_width(const std::string &value, int height);
// `value` drawn from (x, y), `height` pixels tall.
void clock_digits(Canvas &canvas, int x, int y, const std::string &value, int height,
                  GrayLevel ink = GrayLevel::Black);

}  // namespace hud
