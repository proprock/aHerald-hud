#include "touch.h"

#include <cstdlib>

namespace hud {

Point upright_point(Point panel, Orientation orientation)
{
    // rotate_into() puts frame (x, y) on the panel at: Landscape (x, y); LandscapeFlipped
    // (799 - x, 479 - y); Portrait (799 - y, x); PortraitFlipped (y, 479 - x).
    constexpr int kLastX = 799;
    constexpr int kLastY = 479;
    switch (orientation) {
    case Orientation::Landscape: return panel;
    case Orientation::LandscapeFlipped: return {kLastX - panel.x, kLastY - panel.y};
    case Orientation::Portrait: return {panel.y, kLastX - panel.x};
    case Orientation::PortraitFlipped: return {kLastY - panel.y, panel.x};
    }
    return panel;
}

Gesture classify(Point from, Point to)
{
    const int dx = to.x - from.x;
    const int dy = to.y - from.y;
    const int across = std::abs(dx);
    const int along = std::abs(dy);
    if (across <= kTapRadius && along <= kTapRadius) return {GestureKind::Tap, to};
    if (across >= kSwipeDistance && across > 2 * along)
        return {dx < 0 ? GestureKind::Next : GestureKind::Previous, {}};
    if (-dy >= kSwipeDistance && along > 2 * across) return {GestureKind::Home, {}};
    return {};
}

bool touch_int_active_high(uint8_t)
{
    return false;
}

void TouchIntWatch::on_interrupt()
{
    interrupted_ = false;
}

void TouchIntWatch::on_backstop(bool)
{
    misses_ = 0;
}

bool TouchIntWatch::broken() const
{
    return false;
}

}  // namespace hud
