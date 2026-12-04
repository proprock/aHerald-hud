#pragma once

// Large figures drawn with round strokes instead of the 5x7 font scaled up (HUD-017): the Clock's
// time and the Weather page's temperature. The digits, ':', '-', 'C' and the degree sign (kDegree,
// text.h) as lines and arcs of one thickness with round ends, smooth at any height. Black and white
// only, so a minute's change stays a partial refresh. Pure.

#include <string>

#include "canvas.h"

namespace hud {

// Fixed: every digit as wide as the others, so the time does not shift as it changes.
// Proportional: each character as wide as its ink, for "-1°C".
enum class Spacing { Fixed, Proportional };

// The width `value` ("14:05", "--:--") takes at `height` pixels; other characters take none.
int clock_digits_width(const std::string &value, int height, Spacing spacing = Spacing::Fixed);
// A stroke from (ax, ay) to (bx, by) with round ends: every pixel whose centre lies within `r` of
// the segment. The digits and the analog clock are drawn with it.
void stroke(Canvas &canvas, float ax, float ay, float bx, float by, float r, GrayLevel ink = GrayLevel::Black);

// `value` drawn from (x, y), `height` pixels tall.
void clock_digits(Canvas &canvas, int x, int y, const std::string &value, int height,
                  GrayLevel ink = GrayLevel::Black, Spacing spacing = Spacing::Fixed);

}  // namespace hud
