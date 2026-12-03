#include "draw.h"

#include <algorithm>
#include <cstring>

#include "font.h"
#include "text.h"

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

namespace {

// The glyphs the pages draw beyond Seeed's ASCII font, in its layout (five columns, bit 0 the top
// row): the degree sign a ring in the upper rows, against the left so it sits next to the number,
// and the bullet a dot in the middle of the line.
constexpr FontGlyph kDegreeGlyph{{0x06, 0x09, 0x09, 0x06, 0x00}};
constexpr FontGlyph kBulletGlyph{{0x00, 0x1C, 0x1C, 0x1C, 0x00}};

const FontGlyph &glyph(char c)
{
    if (c == kDegree) return kDegreeGlyph;
    if (c == kBullet) return kBulletGlyph;
    return font_get_glyph(c);
}

}  // namespace

// Canvas::draw_text, with the two glyphs of our own.
void text(Canvas &canvas, int x, int y, const std::string &value, int scale,
          GrayLevel color)
{
    if (scale <= 0) return;
    for (const char c : value) {
        const FontGlyph &g = glyph(c);
        for (int column = 0; column < kFontWidth; ++column)
            for (int row = 0; row < kFontHeight; ++row)
                if ((g.columns[column] & (1U << row)) != 0U)
                    canvas.fill_rect(x + column * scale, y + row * scale, scale, scale, color);
        x += (kFontWidth + kFontSpacing) * scale;
    }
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

std::vector<std::string> wrap(const std::string &value, size_t per_line, size_t max_lines)
{
    std::vector<std::string> lines;
    if (per_line == 0) return lines;
    size_t start = 0;
    while (start < value.size() && lines.size() < max_lines) {
        if (value.size() - start <= per_line || lines.size() + 1 == max_lines) {
            lines.push_back(value.substr(start, per_line));
            break;
        }
        // The last separator in reach; the break goes after it.
        size_t end = start + per_line;
        const bool space_after = value[end] == ' ';
        for (size_t i = start + per_line; i > start && !space_after; --i) {
            const char c = value[i - 1];
            if (c == ' ' || c == '-' || c == '_' || c == '/') {
                end = i;
                break;
            }
        }
        std::string line = value.substr(start, end - start);
        while (!line.empty() && line.back() == ' ') line.pop_back();
        lines.push_back(line);
        start = end;
        while (start < value.size() && value[start] == ' ') ++start;
    }
    return lines;
}

Fitted fit_lines(const std::string &value, int scale, int min_scale, int width, size_t max_lines)
{
    min_scale = std::max(1, std::min(min_scale, scale));
    for (int s = scale; s > min_scale; --s) {
        // One line more than allowed tells whether the text would need it.
        std::vector<std::string> lines = wrap(value, static_cast<size_t>(chars_in(width, s)), max_lines + 1);
        if (lines.size() <= max_lines) return Fitted{s, std::move(lines)};
    }
    return Fitted{min_scale, wrap(value, static_cast<size_t>(chars_in(width, min_scale)), max_lines)};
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

void ring(Canvas &canvas, int cx, int cy, int outer, int inner, GrayLevel ink)
{
    for (int dy = -outer; dy <= outer; ++dy)
        for (int dx = -outer; dx <= outer; ++dx) {
            const int d2 = dx * dx + dy * dy;
            if (d2 <= outer * outer && d2 >= inner * inner) canvas.draw_pixel(cx + dx, cy + dy, ink);
        }
}

// A weather symbol `size` pixels across at (x, y) for a WMO code: a sun, a cloud, and drops, flakes,
// fog lines or a bolt.
void weather_icon(Canvas &canvas, int x, int y, int size, int code)
{
    const int u = size / 12;  // one unit of the 12 x 12 design
    const bool sun = code >= 0 && code <= 2;
    const bool cloud = code != 0;
    if (sun) {
        const int cx = cloud ? x + 8 * u : x + 6 * u;
        const int cy = cloud ? y + 4 * u : y + 6 * u;
        const int r = cloud ? 2 * u + u / 2 : 3 * u;
        disc(canvas, cx, cy, r);
        const int ray = r + u + u / 2;
        for (const int k : {0, 1, 2, 3, 4, 5, 6, 7}) {
            static const int dx[] = {0, 7, 10, 7, 0, -7, -10, -7};
            static const int dy[] = {-10, -7, 0, 7, 10, 7, 0, -7};
            disc(canvas, cx + dx[k] * ray / 10, cy + dy[k] * ray / 10, u / 2 + 1);
        }
    }
    if (cloud) {
        const int base = y + 7 * u;
        // A white edge first, so a sun behind stays apart from the cloud.
        if (sun) {
            disc(canvas, x + 4 * u, base, 2 * u + u / 2, GrayLevel::White);
            disc(canvas, x + 6 * u + u / 2, base - u, 3 * u + u / 2, GrayLevel::White);
            disc(canvas, x + 9 * u, base, 2 * u + u / 2, GrayLevel::White);
        }
        disc(canvas, x + 4 * u, base, 2 * u);
        disc(canvas, x + 6 * u + u / 2, base - u, 3 * u);
        disc(canvas, x + 9 * u, base, 2 * u);
        fill(canvas, Rect{x + 4 * u, base, 5 * u, 2 * u}, GrayLevel::Black);
    }
    const int below = y + 10 * u;
    const bool fog = code == 45 || code == 48;
    const bool snow = (code >= 71 && code <= 77) || code == 85 || code == 86;
    const bool storm = code >= 95;
    const bool wet = (code >= 51 && code <= 67) || (code >= 80 && code <= 82);
    for (const int k : {0, 1, 2}) {
        const int px = x + (3 + 3 * k) * u;
        if (fog) fill(canvas, Rect{x + 2 * u, below + k * u - u / 2, 8 * u, u / 2 + 1}, GrayLevel::Black);
        if (snow) disc(canvas, px, below + u / 2 + (k % 2) * u, u * 3 / 4 + 1);
        if (wet) {
            // Slanted drops: three short steps down and to the left.
            for (const int step : {0, 1, 2}) {
                fill(canvas, Rect{px - step * u / 3, below + (k % 2) * u / 2 + step * u * 2 / 3, u * 2 / 3 + 1, u * 2 / 3 + 1},
                     GrayLevel::Black);
            }
        }
    }
    if (storm) {
        // A bolt: down, a step to the left, down again.
        fill(canvas, Rect{x + 6 * u, below - u, u + u / 2, 2 * u}, GrayLevel::Black);
        fill(canvas, Rect{x + 4 * u + u / 2, below + u / 2, 3 * u, u}, GrayLevel::Black);
        fill(canvas, Rect{x + 4 * u + u / 2, below + u / 2, u + u / 2, 2 * u + u / 2}, GrayLevel::Black);
    }
}

namespace {

// The large temperature's parts: the number, then a ring and the C, each `gap` from the last ink.
struct BigTemperature {
    std::string number;
    std::string unit;
    int ink = 0;    // from the left to past the number's last column inked beside the ring
    int outer = 0;  // the ring's radius
    int gap = 0;
};

BigTemperature big_parts(const std::string &value, int scale)
{
    BigTemperature parts;
    const size_t at = value.find(kDegree);
    parts.number = value.substr(0, at);
    parts.unit = at == std::string::npos ? "" : value.substr(at + 1);
    parts.outer = scale + scale / 2;
    parts.gap = std::max(1, scale * 3 / 4);
    int last = kFontWidth - 1;
    if (!parts.number.empty()) {
        const FontGlyph &g = glyph(parts.number.back());
        // Only the rows beside the ring count: the foot of a "1" sits below it.
        while (last > 0 && (g.columns[last] & 0x0F) == 0) --last;
    }
    parts.ink = parts.number.empty() ? 0 : text_width(parts.number, scale) - (kFontWidth + kFontSpacing - 1 - last) * scale;
    return parts;
}

}  // namespace

int big_temperature_width(const std::string &value, int scale)
{
    const BigTemperature parts = big_parts(value, scale);
    return parts.ink + 2 * parts.gap + 2 * parts.outer + 1 + text_width(parts.unit, scale) - kFontSpacing * scale;
}

// A temperature written large with a degree ring between the number and its C.
void big_temperature(Canvas &canvas, int x, int y, const std::string &value, int scale)
{
    const BigTemperature parts = big_parts(value, scale);
    text(canvas, x, y, parts.number, scale);
    const int cx = x + parts.ink + parts.gap + parts.outer;
    ring(canvas, cx, y + parts.outer, parts.outer, scale / 2 + 1, GrayLevel::Black);
    text(canvas, cx + parts.outer + 1 + parts.gap, y, parts.unit, scale);
}

}  // namespace hud
