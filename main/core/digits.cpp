#include "digits.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include "draw.h"
#include "text.h"

namespace hud {

namespace {

// The shapes are designed on a grid 100 units tall; strokes are kStroke units thick with round ends,
// their centre lines kept half a stroke inside the box, so the ink spans the full height.
constexpr double kStroke = 13;
constexpr double kPi = 3.14159265358979323846;

struct Point {
    double x;
    double y;
};

// A shape is a list of polylines along the strokes' centre lines.
using Path = std::vector<Point>;
using Shape = std::vector<Path>;

// An arc around (cx, cy) from angle `from` to `to` in degrees, counter-clockwise positive and 0 to
// the right, as the screen sees it (y grows down).
Path arc(double cx, double cy, double r, double from, double to)
{
    const int steps = std::max(8, static_cast<int>(std::abs(to - from) / 6));
    Path path;
    for (int i = 0; i <= steps; ++i) {
        const double a = (from + (to - from) * i / steps) * kPi / 180;
        path.push_back({cx + r * std::cos(a), cy - r * std::sin(a)});
    }
    return path;
}

// The digits' box: 72 units wide with a 5-unit margin either side.
constexpr double kLeft = 11.5;
constexpr double kRight = 60.5;
constexpr double kMid = 36;
constexpr double kTop = 6.5;
constexpr double kBottom = 93.5;
constexpr double kRound = 24.5;  // the radius of a full-width curve

// The width a character takes, in units; 0 for one there is no shape for.
double advance(char c)
{
    if (c >= '0' && c <= '9') return 72;
    if (c == ':') return 30;
    if (c == '-') return 50;
    if (c == 'C') return 72;
    if (c == kDegree) return 38;
    return 0;
}

Shape shape(char c)
{
    switch (c) {
    case '0':
        return {arc(kMid, 31, kRound, 180, 0), {{kRight, 31}, {kRight, 69}}, arc(kMid, 69, kRound, 0, -180),
                {{kLeft, 69}, {kLeft, 31}}};
    case '1': return {{{22, 24}, {42, kTop}, {42, kBottom}}};
    case '2': {
        Path top = arc(kMid, 31, kRound, 160, -30);
        top.push_back({kLeft, kBottom});
        top.push_back({kRight, kBottom});
        return {top};
    }
    case '3': return {arc(kMid, 28.5, 22, 150, -90), arc(kMid, 72, 21.5, 90, -150), {{26, 50.5}, {kMid, 50.5}}};
    case '4': return {{{46, kBottom}, {46, kTop}, {kLeft, 68}, {kRight, 68}}};
    case '5': {
        Path top{{58, kTop}, {16, kTop}, {14, 46}};
        const Path bowl = arc(kMid, 69, kRound, 135, -150);
        top.insert(top.end(), bowl.begin(), bowl.end());
        return {top};
    }
    case '6': return {arc(kMid, 69, kRound, 0, 360), {{12.5, 62}, {44, kTop}}};
    case '7': return {{{kLeft, kTop}, {kRight, kTop}, {26, kBottom}}};
    case '8': return {arc(kMid, 28.5, 22, 0, 360), arc(kMid, 71, 22.5, 0, 360)};
    case '9': return {arc(kMid, 31, kRound, 0, 360), {{59.5, 38}, {28, kBottom}}};
    case ':': return {{{15, 32}}, {{15, 70}}};
    case '-': return {{{12, 50}, {38, 50}}};
    case 'C':
        return {arc(kMid, 31, kRound, 40, 180), {{kLeft, 31}, {kLeft, 69}}, arc(kMid, 69, kRound, 180, 320)};
    default:
        if (c == kDegree) return {arc(19, 18.5, 12, 0, 360)};
        return {};
    }
}

}  // namespace

// Row by row: the pixels of a row within reach of the segment form one span (the stroke is convex),
// the union of what the two end discs and the band between them cover, filled whole bytes at a
// time. In float, which the ESP32-S3 computes in hardware; testing every pixel of the stroke's box
// in double took over five seconds for the portrait Clock (HUD-020).
void stroke(Canvas &canvas, float ax, float ay, float bx, float by, float r, GrayLevel ink)
{
    if (!(r > 0)) return;
    const float dx = bx - ax;
    const float dy = by - ay;
    const float length2 = dx * dx + dy * dy;
    const float reach = r * std::sqrt(length2);
    const int top = std::max(0, static_cast<int>(std::floor(std::min(ay, by) - r)));
    const int bottom = std::min<int>(canvas.height() - 1, static_cast<int>(std::ceil(std::max(ay, by) + r)));
    constexpr float kNone = 1e30f;
    for (int y = top; y <= bottom; ++y) {
        const float cy = static_cast<float>(y) + 0.5f;
        float low = kNone;
        float high = -kNone;
        const auto disc = [&](float px, float py) {
            const float v = cy - py;
            const float d = r * r - v * v;
            if (d < 0) return;
            const float half = std::sqrt(d);
            low = std::min(low, px - half);
            high = std::max(high, px + half);
        };
        disc(ax, ay);
        disc(bx, by);
        if (length2 > 0) {
            // u = x - ax within the band: 0 <= u dx + v dy <= length2 and |u dy - v dx| <= r length.
            const float v = cy - ay;
            float from = -kNone;
            float to = kNone;
            bool empty = false;
            const auto within = [&](float k, float min, float max) {  // min <= u k <= max
                if (k > 0) {
                    from = std::max(from, min / k);
                    to = std::min(to, max / k);
                } else if (k < 0) {
                    from = std::max(from, max / k);
                    to = std::min(to, min / k);
                } else if (min > 0 || max < 0) {
                    empty = true;
                }
            };
            within(dx, -v * dy, length2 - v * dy);
            within(dy, v * dx - reach, v * dx + reach);
            if (!empty && from <= to) {
                low = std::min(low, ax + from);
                high = std::max(high, ax + to);
            }
        }
        if (low > high) continue;
        // Pixels whose centre x + 0.5 lies in [low, high].
        const int first = static_cast<int>(std::ceil(low - 0.5f));
        const int last = static_cast<int>(std::floor(high - 0.5f));
        if (first <= last) fill(canvas, Rect{first, y, last - first + 1, 1}, ink);
    }
}

namespace {

void capsule(Canvas &canvas, Point a, Point b, double r, GrayLevel ink)
{
    stroke(canvas, static_cast<float>(a.x), static_cast<float>(a.y), static_cast<float>(b.x),
           static_cast<float>(b.y), static_cast<float>(r), ink);
}

// The margin either side of a character's ink when spaced by its ink.
constexpr double kSide = 5;
constexpr double kDot = 8;  // the radius of the colon's dots

// Where a character starts within its box and how wide it is, in units.
struct Place {
    double shift = 0;
    double width = 0;
};

Place place(char c, Spacing spacing)
{
    if (spacing == Spacing::Fixed || advance(c) == 0) return {0, advance(c)};
    double low = 1e9;
    double high = -1e9;
    const double r = c == ':' ? kDot : kStroke / 2;
    for (const Path &path : shape(c))
        for (const Point &p : path) {
            low = std::min(low, p.x - r);
            high = std::max(high, p.x + r);
        }
    return {kSide - low, high - low + 2 * kSide};
}

}  // namespace

int clock_digits_width(const std::string &value, int height, Spacing spacing)
{
    int width = 0;
    for (const char c : value) width += static_cast<int>(std::lround(place(c, spacing).width * height / 100));
    return width;
}

void clock_digits(Canvas &canvas, int x, int y, const std::string &value, int height, GrayLevel ink,
                  Spacing spacing)
{
    if (height <= 0) return;
    const double scale = height / 100.0;
    const double r = kStroke / 2 * scale;
    for (const char c : value) {
        const double shift = place(c, spacing).shift;
        for (const Path &path : shape(c)) {
            const auto at = [&](Point p) { return Point{x + (p.x + shift) * scale, y + p.y * scale}; };
            if (path.size() == 1) capsule(canvas, at(path[0]), at(path[0]), c == ':' ? kDot * scale : r, ink);
            for (size_t i = 1; i < path.size(); ++i) capsule(canvas, at(path[i - 1]), at(path[i]), r, ink);
        }
        x += clock_digits_width(std::string(1, c), height, spacing);
    }
}

}  // namespace hud
