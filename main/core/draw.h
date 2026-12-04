#pragma once

// Drawing primitives the pages and their blocks share: text sized to fit, filled rectangles, discs
// and thick lines, in a Canvas.

#include <string>
#include <vector>

#include "canvas.h"
#include "render.h"

namespace hud {

constexpr int kMargin = 16;

int text_width(const std::string &text, int scale);
// The largest scale up to `scale` at which `text` fits `width`, at least 1.
int fit(const std::string &text, int scale, int width);
void text(Canvas &canvas, int x, int y, const std::string &value, int scale,
          GrayLevel color = GrayLevel::Black);
// One line centred in `area` at `y`, made smaller if it would not fit.
void centered(Canvas &canvas, const Rect &area, int y, const std::string &value, int scale,
              GrayLevel color = GrayLevel::Black);
// `value` broken into lines of at most `per_line` characters, at spaces where it can.
std::vector<std::string> lines_of(const std::string &value, int per_line);
// `value` in at most `max_lines` lines of at most `per_line` characters, broken after a space, '-',
// '_' or '/' where one is in reach and anywhere otherwise; what does not fit the last line is cut.
std::vector<std::string> wrap(const std::string &value, size_t per_line, size_t max_lines);
// Text laid out to a width: its scale and its lines.
struct Fitted {
    int scale = 1;
    std::vector<std::string> lines;
};
// `value` at the largest scale from `scale` down to `min_scale` at which it fits `width` in at most
// `max_lines` wrapped lines; at `min_scale`, cut, when it fits at none.
Fitted fit_lines(const std::string &value, int scale, int min_scale, int width, size_t max_lines);
// Characters of `scale` that fit `width`, at least 1.
int chars_in(int width, int scale);
// Words wrapped to `area`'s width, each line centred; returns the y below the last line.
int paragraph(Canvas &canvas, const Rect &area, int y, const std::string &value, int scale);
// fill_rect, but whole bytes (four pixels) at a time.
void fill(Canvas &canvas, const Rect &rect, GrayLevel color);
void disc(Canvas &canvas, int cx, int cy, int r, GrayLevel ink = GrayLevel::Black);
// A line three pixels wide.
void stroke(Canvas &canvas, int x0, int y0, int x1, int y1, GrayLevel ink = GrayLevel::Black);

// A ring between radii `inner` and `outer` around (cx, cy).
void ring(Canvas &canvas, int cx, int cy, int outer, int inner, GrayLevel ink);
// A weather symbol `size` pixels across at (x, y) for a WMO code: a sun, a cloud, and drops, flakes,
// fog lines or a bolt.
void weather_icon(Canvas &canvas, int x, int y, int size, int code);
// A temperature ("6°C", the degree as kDegree) written large, `scale` times the font's height, in
// the Clock's drawn figures (digits.h), each as wide as its ink.
void big_temperature(Canvas &canvas, int x, int y, const std::string &value, int scale);
// The width big_temperature draws `value` in.
int big_temperature_width(const std::string &value, int scale);

}  // namespace hud
