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

// Shows a new orientation once the device stands still in it, so turning it over does not stop at
// the sideways layout on the way: while it moves, the reading keeps changing.
class Settler {
public:
    // How long the device must stay still in a new orientation.
    static constexpr int64_t kSettleMs = 300;
    // A change of acceleration between readings that counts as movement, in g.
    static constexpr float kMovingG = 0.2F;

    explicit Settler(Orientation shown = Orientation::Landscape) : shown_(shown) {}

    // Takes a reading at local time `ms`; returns the orientation to show.
    Orientation feed(const Reading &reading, int64_t ms);
    // Whether a new orientation waits to settle, so the caller reads again soon.
    bool pending() const { return pending_; }

private:
    Orientation shown_;
    bool pending_ = false;
    Orientation candidate_ = Orientation::Landscape;
    int64_t since_ = 0;
    bool have_last_ = false;
    Reading last_;
};

// How often to read the accelerometer, ms (HUD-043): every 100 ms on the cable or while a turn
// settles; on battery every 500 ms while the device is in use, so a turn shows within about a
// second and a half, and every 2 s while it lies `still` (hud::Pace), so the CPU sleeps longer.
int turn_poll_ms(bool external, bool settling, bool still);

}  // namespace hud
