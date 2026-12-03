#pragma once

// Touch on the Sticky's GT911 (HUD-009): where a touch lands on the upright page, and what a stroke
// from press to release means. Pure.

#include "orientation.h"

namespace hud {

struct Point {
    int x = 0;
    int y = 0;
};

// The upright page's point for `panel`, a point on the panel's own 800 x 480 canvas, when the page
// is turned onto it for `orientation` (the inverse of rotate_into()).
Point upright_point(Point panel, Orientation orientation);

enum class GestureKind {
    None,
    Tap,   // acts as a short OK; on Home, opens the tile it lands on
    Home,  // a swipe from the bottom up
    Back,      // unused; removed with the green commit
    Next,      // a swipe to the left: as DOWN
    Previous,  // a swipe to the right: as UP
};

struct Gesture {
    GestureKind kind = GestureKind::None;
    Point at;  // where a tap landed
};

// A stroke moving at most this far is a tap.
constexpr int kTapRadius = 24;
// A swipe goes at least this far, mostly along one axis (more than twice the other).
constexpr int kSwipeDistance = 120;

// What a stroke from `from` to `to` (upright page points) means.
Gesture classify(Point from, Point to);

}  // namespace hud
