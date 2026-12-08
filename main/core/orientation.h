#pragma once

// Which way the Sticky stands, and turning a frame drawn upright into the panel's own 800 x 480
// layout. Pure, so the choice and the pixel mapping are tested on the host.

#include <cstdint>

#include "canvas.h"
#include "pages.h"

namespace hud {

// How the device stands, as Seeed's accelerometer driver reports it (StickyImuOrientation):
// the arrow names the side of the case that points down.
enum class Gravity { Unknown, ArrowUp, ArrowDown, ArrowLeft, ArrowRight, FaceUp, FaceDown };

// The frame's rotation on the panel, clockwise. Landscape is the panel's own 800 x 480.
enum class Orientation { Landscape, Portrait, LandscapeFlipped, PortraitFlipped };

// The orientation for a stable reading: standing on any edge picks it; lying flat or an unknown
// reading keeps `current`.
Orientation orientation_for(Gravity gravity, Orientation current);

// The upright frame's size: 800 x 480 or 480 x 800.
int frame_width(Orientation orientation);
// Portrait for the two upright tall orientations (HUD-024).
Stand stand_of(Orientation orientation);
int frame_height(Orientation orientation);

// Copies the upright `frame` (frame_width x frame_height) into the panel's 800 x 480 `panel`,
// turned so it reads upright on a device standing that way. Does nothing when either buffer holds
// less than a whole frame.
void rotate_into(const Canvas &frame, Canvas &panel, Orientation orientation);

// Which side points down for an acceleration in g (HUD-053): in the panel's plane at least 0.5 g
// (leaning at most 60 degrees from upright), on one side's axis 0.2 g more than on the other's;
// closer to flat, face up or down with 0.7 g across the panel.
Gravity gravity_of(float x, float y, float z);

// One accelerometer reading, in g.
struct Reading {
    float x = 0;
    float y = 0;
    float z = 0;
};

// Shows a new orientation once the device has turned to it and stopped turning (HUD-060), so
// turning it over does not stop at the sideways layout on the way, and a walk's jolts do not hold
// a turn back. Feed it every sample of the accelerometer: the readings are smoothed over about
// 0.3 s, and only the direction of gravity in the panel's plane counts, not its size, which each
// step shakes.
class Settler {
public:
    // How long the smoothed direction must stay near the new orientation's edge and still.
    static constexpr int64_t kSettleMs = 300;
    // The smoothing's time constant.
    static constexpr float kSmoothingMs = 300;
    // How far from an edge's direction still counts as standing on it, degrees.
    static constexpr float kConeDegrees = 35;
    // Faster than this the hand still turns, degrees a second.
    static constexpr float kTurningDegreesPerS = 90;
    // Less gravity than this in the panel's plane is lying flat, g: within about 20 degrees of flat,
    // so a device leaning up to about 70 degrees back still turns (HUD-060; walking, it leaned that
    // far, about 0.44 g, where gravity_of's 0.5 g held turns back for seconds).
    static constexpr float kEdgeG = 0.35F;

    explicit Settler(Orientation shown = Orientation::Landscape) : shown_(shown) {}

    // Takes a sample taken at local time `ms`; returns the orientation to show.
    Orientation feed(const Reading &reading, int64_t ms);
    // Whether a new orientation waits to settle, so the caller reads again soon.
    bool pending() const { return pending_; }

private:
    Orientation shown_;
    bool pending_ = false;
    Orientation candidate_ = Orientation::Landscape;
    int64_t since_ = 0;
    bool have_last_ = false;
    int64_t last_ms_ = 0;
    float x_ = 0;  // smoothed, g
    float y_ = 0;
    float degrees_ = 0;  // direction of (x_, y_)
};

// Times the accelerometer's FIFO samples (HUD-060): each `period_ms` after the one before, as the
// sensor took them, rather than counted back from when a read happened to come; after a gap (the
// sensor stopped, samples dropped) it starts again from the read's time.
class SampleClock {
public:
    explicit SampleClock(int64_t period_ms) : period_ms_(period_ms) {}
    // The time of sample `index` of the `count` a read at `now_ms` took, oldest first.
    int64_t stamp(int64_t now_ms, size_t index, size_t count);

private:
    int64_t period_ms_;
    bool have_last_ = false;
    int64_t last_ = 0;
    int64_t first_ = 0;  // of the read in progress
};

// How often to read the accelerometer, ms (HUD-043): every 100 ms on the cable or while a turn
// settles; on battery every 500 ms while the device is in use, so a turn shows within about a
// second and a half, and every 2 s while it lies `still` (hud::Pace), so the CPU sleeps longer.
int turn_poll_ms(bool external, bool settling, bool still);

}  // namespace hud
