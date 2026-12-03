#include "draw.h"

#include <algorithm>
#include <cstring>

#include "font.h"

namespace hud {

int text_width(const std::string &text, int scale)
{
    return static_cast<int>(text.size()) * (kFontWidth + kFontSpacing) * scale;
}

// The largest scale up to `scale` at which `text` fits `width`, at least 1.
int fit(const std::string &text, int scale, int width)
{
    while (scale > 1 && text_width(text, scale) > width) --scale;
    return scale;
}

void text(Canvas &canvas, int x, int y, const std::string &value, int scale,
          GrayLevel color)
{
    canvas.draw_text(x, y, value.c_str(), static_cast<uint8_t>(scale), color);
}

// One line centred in `area` at `y`, made smaller if it would not fit.
void centered(Canvas &canvas, const Rect &area, int y, const std::string &value, int scale,
              GrayLevel color)
{
    scale = fit(value, scale, area.w - 2 * kMargin);
    text(canvas, area.x + (area.w - text_width(value, scale)) / 2, y, value, scale, color);
}

// `value` broken into lines of at most `per_line` characters, at spaces where it can.
std::vector<std::string> lines_of(const std::string &value, int per_line)
{
    std::vector<std::string> lines;
    std::string line;
    size_t start = 0;
    while (start <= value.size()) {
        size_t end = value.find(' ', start);
        if (end == std::string::npos) end = value.size();
        std::string word = value.substr(start, end - start);
        if (word.size() > static_cast<size_t>(per_line)) word.resize(static_cast<size_t>(per_line));
        if (!line.empty() && static_cast<int>(line.size() + 1 + word.size()) > per_line) {
            lines.push_back(line);
            line.clear();
        }
        line += (line.empty() ? "" : " ") + word;
        start = end + 1;
    }
    if (!line.empty()) lines.push_back(line);
    return lines;
}

int chars_in(int width, int scale)
{
    return std::max(1, width / ((kFontWidth + kFontSpacing) * scale));
}

// Words wrapped to `area`'s width, each line centred; returns the y below the last line.
int paragraph(Canvas &canvas, const Rect &area, int y, const std::string &value, int scale)
{
    for (const std::string &line : lines_of(value, chars_in(area.w - 2 * kMargin, scale))) {
        centered(canvas, area, y, line, scale);
        y += (kFontHeight + 4) * scale;
    }
    return y;
}

// fill_rect, but whole bytes (four pixels) at a time: Seeed's fill_rect sets pixel by pixel, which
// on the device made a page take a third of a second.
void fill(Canvas &canvas, const Rect &rect, GrayLevel color)
{
    const int x0 = std::max(0, rect.x);
    const int y0 = std::max(0, rect.y);
    const int x1 = std::min<int>(canvas.width(), rect.x + rect.w);
    const int y1 = std::min<int>(canvas.height(), rect.y + rect.h);
    if (x0 >= x1 || y0 >= y1 || canvas.data() == nullptr) return;
    const int first = (x0 + 3) / 4;  // First whole byte.
    const int last = x1 / 4;         // One past the last whole byte.
    const uint8_t packed = static_cast<uint8_t>((static_cast<uint8_t>(color) & 3) * 0x55);
    for (int y = y0; y < y1; ++y) {
        const size_t row = static_cast<size_t>(y) * canvas.stride();
        // A row the buffer does not hold in full goes pixel by pixel, which stops at its end.
        if (first >= last || row + static_cast<size_t>(last) > canvas.capacity()) {
            for (int x = x0; x < x1; ++x) canvas.draw_pixel(x, y, color);
            continue;
        }
        for (int x = x0; x < first * 4; ++x) canvas.draw_pixel(x, y, color);
        std::memset(canvas.data() + row + first, packed,
                    static_cast<size_t>(last - first));
        for (int x = last * 4; x < x1; ++x) canvas.draw_pixel(x, y, color);
    }
}

void disc(Canvas &canvas, int cx, int cy, int r, GrayLevel ink)
{
    for (int y = -r; y <= r; ++y)
        for (int x = -r; x <= r; ++x)
            if (x * x + y * y <= r * r) canvas.draw_pixel(cx + x, cy + y, ink);
}

// A line three pixels wide.
void stroke(Canvas &canvas, int x0, int y0, int x1, int y1, GrayLevel ink)
{
    for (int d = -1; d <= 1; ++d) {
        canvas.draw_line(x0 + d, y0, x1 + d, y1, ink);
        canvas.draw_line(x0, y0 + d, x1, y1 + d, ink);
    }
}

}  // namespace hud
