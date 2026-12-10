#include "draw.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "digits.h"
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
// the bullet a dot in the middle of the line, a sun and a moon.
constexpr FontGlyph kDegreeGlyph{{0x06, 0x09, 0x09, 0x06, 0x00}};
constexpr FontGlyph kBulletGlyph{{0x00, 0x1C, 0x1C, 0x1C, 0x00}};

// The sun and the moon are drawn as shapes, not glyphs: at five by seven they did not read. Both
// fill the character's cell and its spacing, on a grid one unit per font pixel; `inside` says
// whether the point (u, v) of that grid has ink.
bool sun_has(double u, double v)
{
    const double dx = u - 3.0;
    const double dy = v - 3.5;
    const double d = std::sqrt(dx * dx + dy * dy);
    if (d <= 1.45) return true;
    if (d < 2.15 || d > 3.4) return false;
    // Within half a unit of one of eight rays.
    for (int k = 0; k < 8; ++k) {
        const double a = k * 3.14159265358979323846 / 4;
        const double along = dx * std::cos(a) + dy * std::sin(a);
        const double across = -dx * std::sin(a) + dy * std::cos(a);
        if (along > 0 && std::abs(across) <= 0.5) return true;
    }
    return false;
}

bool moon_has(double u, double v)
{
    const auto within = [&](double cx, double cy, double r) {
        return (u - cx) * (u - cx) + (v - cy) * (v - cy) <= r * r;
    };
    return within(3.0, 3.5, 3.1) && !within(4.5, 2.7, 2.5);
}

// The Weather page's symbols (HUD-077, HUD-079), on the same grid: six units wide, seven tall.
constexpr double kPi = 3.14159265358979323846;

// Within `half` of the segment from (x0, y0) to (x1, y1).
bool near_segment(double u, double v, double x0, double y0, double x1, double y1, double half)
{
    const double dx = x1 - x0;
    const double dy = y1 - y0;
    const double t = std::clamp(((u - x0) * dx + (v - y0) * dy) / (dx * dx + dy * dy), 0.0, 1.0);
    const double ex = u - (x0 + t * dx);
    const double ey = v - (y0 + t * dy);
    return ex * ex + ey * ey <= half * half;
}

double distance(double u, double v, double cx, double cy) { return std::hypot(u - cx, v - cy); }

// Three lines of different lengths, the top one curled back.
bool wind_has(double u, double v)
{
    if (near_segment(u, v, 0.4, 1.6, 4.0, 1.6, 0.5)) return true;
    const double d = distance(u, v, 4.1, 0.9);
    if (d >= 0.3 && d <= 1.2 && (u >= 4.1 || v <= 0.9)) return true;
    return near_segment(u, v, 0.4, 3.6, 5.4, 3.6, 0.5) || near_segment(u, v, 0.4, 5.6, 3.4, 5.6, 0.5);
}

// A gauge: an open ring with a needle up and to the right, a hub at its middle.
bool pressure_has(double u, double v)
{
    const double d = distance(u, v, 3.0, 4.0);
    if (d >= 2.2 && d <= 2.95 && v <= 5.4) return true;
    if (d <= 0.8) return true;
    return near_segment(u, v, 3.0, 4.0, 4.5, 2.4, 0.45);
}

// An eye: an almond's outline round a pupil.
bool eye_has(double u, double v)
{
    const auto almond = [&](double r, double off) {
        return distance(u, v, 3.0, 3.5 + off) <= r && distance(u, v, 3.0, 3.5 - off) <= r;
    };
    if (distance(u, v, 3.0, 3.5) <= 1.05) return true;
    return almond(3.6, 2.2) && !almond(3.0, 2.2);
}

// The UV index: a sun's outline with four rays on the diagonals (the day's sun is a full disc with
// eight).
bool uv_has(double u, double v)
{
    const double d = distance(u, v, 3.0, 3.5);
    if (d >= 1.15 && d <= 1.9) return true;
    for (int k = 0; k < 4; ++k) {
        const double a = kPi / 4 + k * kPi / 2;
        if (near_segment(u, v, 3.0 + 2.45 * std::cos(a), 3.5 + 2.45 * std::sin(a), 3.0 + 3.3 * std::cos(a),
                         3.5 + 3.3 * std::sin(a), 0.5))
            return true;
    }
    return false;
}

// A house: a filled roof over a wall's outline with a door.
bool house_has(double u, double v)
{
    if (v >= 0.3 && v <= 3.2 && std::abs(u - 3.0) <= (v - 0.3) * 1.0 + 0.2) return true;
    if (v < 3.2 || v > 6.9 || u < 0.8 || u > 5.2) return false;
    if (u <= 1.5 || u >= 4.5 || v >= 6.2) return true;
    return u >= 2.4 && u <= 3.6 && v >= 4.5;
}

// Half a sun on the horizon with an arrow over it, up for sunrise, down for sunset.
bool horizon_sun(double u, double v)
{
    if (v >= 6.1 && v <= 6.9) return true;
    return v < 6.1 && distance(u, v, 3.0, 6.1) <= 1.9;
}

bool sunrise_has(double u, double v)
{
    if (horizon_sun(u, v)) return true;
    if (v >= 0.2 && v <= 1.8 && std::abs(u - 3.0) <= (v - 0.2) * 1.0) return true;
    return u >= 2.55 && u <= 3.45 && v >= 1.6 && v <= 3.5;
}

bool sunset_has(double u, double v)
{
    if (horizon_sun(u, v)) return true;
    if (v >= 1.9 && v <= 3.5 && std::abs(u - 3.0) <= (3.5 - v) * 1.0) return true;
    return u >= 2.55 && u <= 3.45 && v >= 0.2 && v <= 2.1;
}

// An hourglass: two bars and two triangles meeting in the middle.
bool daylight_has(double u, double v)
{
    if ((v >= 0.2 && v <= 0.9) || (v >= 6.1 && v <= 6.8)) return u >= 0.6 && u <= 5.4;
    if (v < 0.9 || v > 6.1) return false;
    const double half = 0.35 + std::abs(v - 3.5) / 2.6 * 1.85;
    return std::abs(u - 3.0) <= half;
}

// A drop: a disc with a point on top.
bool drop_has(double u, double v)
{
    if (distance(u, v, 3.0, 4.7) <= 1.95) return true;
    return v >= 0.3 && v <= 4.7 && std::abs(u - 3.0) <= (v - 0.3) / 4.4 * 1.95;
}

// A flake: three lines through the middle.
bool flake_has(double u, double v)
{
    for (int k = 0; k < 3; ++k) {
        const double a = kPi / 2 + k * kPi / 3;
        const double dx = 2.9 * std::cos(a);
        const double dy = 3.0 * std::sin(a);
        if (near_segment(u, v, 3.0 - dx, 3.5 - dy, 3.0 + dx, 3.5 + dy, 0.45)) return true;
    }
    return false;
}

// A leaf: a lens across the cell from its lower left, its middle vein left white, a short stem.
bool leaf_has(double u, double v)
{
    if (near_segment(u, v, 0.4, 6.6, 1.3, 5.6, 0.4)) return true;
    // Along the lens (from the stem to the tip) and across it.
    const double ax = 0.64;
    const double ay = -0.77;
    const double along = (u - 3.0) * ax + (v - 3.5) * ay;
    const double across = -(u - 3.0) * ay + (v - 3.5) * ax;
    const double half = 3.4;  // half the lens's length
    const double width = 1.6;  // half its width
    const double r = (half * half + width * width) / (2 * width);
    const bool lens = std::hypot(along, across - (width - r)) <= r && std::hypot(along, across + (width - r)) <= r;
    return lens && std::abs(across) > 0.35;
}

bool (*shape_of(char c))(double, double)
{
    switch (c) {
    case kSun: return sun_has;
    case kMoon: return moon_has;
    case kWind: return wind_has;
    case kPressure: return pressure_has;
    case kEye: return eye_has;
    case kUv: return uv_has;
    case kHouse: return house_has;
    case kSunrise: return sunrise_has;
    case kSunset: return sunset_has;
    case kDaylight: return daylight_has;
    case kDrop: return drop_has;
    case kFlake: return flake_has;
    case kLeaf: return leaf_has;
    default: return nullptr;
    }
}

void shape_glyph(Canvas &canvas, int x, int y, int scale, bool (*inside)(double, double), GrayLevel color)
{
    for (int py = y; py < y + kFontHeight * scale; ++py)
        for (int px = x; px < x + (kFontWidth + kFontSpacing) * scale; ++px)
            if (inside((px + 0.5 - x) / scale, (py + 0.5 - y) / scale)) canvas.draw_pixel(px, py, color);
}

const FontGlyph &glyph(char c)
{
    if (c == kDegree) return kDegreeGlyph;
    if (c == kBullet) return kBulletGlyph;
    return font_get_glyph(c);
}

}  // namespace

// Canvas::draw_text, with the glyphs and shapes of our own.
void text(Canvas &canvas, int x, int y, const std::string &value, int scale,
          GrayLevel color)
{
    if (scale <= 0) return;
    for (const char c : value) {
        if (const auto shape = shape_of(c)) {
            shape_glyph(canvas, x, y, scale, shape, color);
            x += (kFontWidth + kFontSpacing) * scale;
            continue;
        }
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

int big_temperature_width(const std::string &value, int scale)
{
    return clock_digits_width(value, kFontHeight * scale, Spacing::Proportional);
}

// A temperature written large in the Clock's drawn figures, each as wide as its ink (HUD-017).
void big_temperature(Canvas &canvas, int x, int y, const std::string &value, int scale)
{
    clock_digits(canvas, x, y, value, kFontHeight * scale, GrayLevel::Black, Spacing::Proportional);
}

}  // namespace hud
