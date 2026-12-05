#pragma once

// Touch on the Sticky's GT911 (HUD-009): where a touch lands on the upright page, and what a stroke
// from press to release means. Pure.

#include <cstdint>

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

// Reading the GT911 on its INT line instead of every 30 ms (HUD-043). Module_Switch1 (0x804D) bits
// 0-1 choose INT's trigger: 0 a rising edge, 1 a falling edge, 2 low while a report waits, 3 high.
// True when INT goes high for a report, so the device wakes on a high level.
bool touch_int_active_high(uint8_t module_switch1);

// Whether INT can be trusted. A slow poll backs it up: a report the poll finds with no interrupt
// since the previous poll is a miss; two misses in a row and the touch task polls every 30 ms again,
// for good. An interrupt in between clears the count.
class TouchIntWatch {
public:
    void on_interrupt();
    // After a backstop poll; `report` is whether the controller had a report ready.
    void on_backstop(bool report);
    bool broken() const;

private:
    bool interrupted_ = false;
    int misses_ = 0;
};

}  // namespace hud
