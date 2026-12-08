#include "orientation.h"

#include <cmath>
#include <cstring>
#include <optional>

namespace hud {

namespace {

constexpr int kPanelWidth = 800;
constexpr int kPanelHeight = 480;

}  // namespace

Orientation orientation_for(Gravity gravity, Orientation current)
{
    // Seeed's calibration: ArrowDown is the panel's own landscape. Checked on the device: on the
    // ArrowLeft edge the frame reads upright turned a quarter clockwise.
    switch (gravity) {
    case Gravity::ArrowDown: return Orientation::Landscape;
    case Gravity::ArrowUp: return Orientation::LandscapeFlipped;
    case Gravity::ArrowLeft: return Orientation::Portrait;
    case Gravity::ArrowRight: return Orientation::PortraitFlipped;
    case Gravity::Unknown:
    case Gravity::FaceUp:
    case Gravity::FaceDown: break;
    }
    return current;
}

Stand stand_of(Orientation orientation)
{
    return frame_width(orientation) < frame_height(orientation) ? Stand::Portrait : Stand::Landscape;
}

int frame_width(Orientation orientation)
{
    return orientation == Orientation::Portrait || orientation == Orientation::PortraitFlipped
               ? kPanelHeight
               : kPanelWidth;
}

int frame_height(Orientation orientation)
{
    return frame_width(orientation) == kPanelWidth ? kPanelHeight : kPanelWidth;
}

namespace {

// A byte of four pixels in the opposite order.
uint8_t reversed(uint8_t byte)
{
    return static_cast<uint8_t>(((byte & 0x03) << 6) | ((byte & 0x0C) << 2) |
                                ((byte & 0x30) >> 2) | ((byte & 0xC0) >> 6));
}

}  // namespace

// Writes whole panel bytes, four pixels at a time, so no byte is read back and patched; the panel
// is 800 wide, a multiple of four.
void rotate_into(const Canvas &frame, Canvas &panel, Orientation orientation)
{
    const int w = frame_width(orientation);
    const int h = frame_height(orientation);
    if (frame.width() != w || frame.height() != h || panel.width() != kPanelWidth ||
        panel.height() != kPanelHeight || frame.data() == nullptr || panel.data() == nullptr) {
        return;
    }
    // Both buffers must hold a whole frame: the copy below works in whole bytes and blocks.
    if (frame.capacity() < frame.stride() * static_cast<size_t>(h) ||
        panel.capacity() < panel.stride() * kPanelHeight) {
        return;
    }
    const uint8_t *source = frame.data();
    uint8_t *target = panel.data();
    const size_t bytes = panel.stride() * kPanelHeight;
    switch (orientation) {
    case Orientation::Landscape:
        std::memcpy(target, source, bytes);
        return;
    case Orientation::LandscapeFlipped:
        for (size_t i = 0; i < bytes; ++i) target[i] = reversed(source[bytes - 1 - i]);
        return;
    case Orientation::Portrait:
    case Orientation::PortraitFlipped:
        break;
    }
    // In blocks of 4 x 4 pixels: panel rows py..py+3 show one byte column of the frame, so four
    // frame bytes make four panel bytes. Portrait: panel (799 - y, x) shows frame (x, y); flipped:
    // panel (y, 479 - x).
    const bool clockwise = orientation == Orientation::Portrait;
    const size_t source_stride = frame.stride();
    const size_t target_stride = panel.stride();
    for (int py = 0; py < kPanelHeight; py += 4) {
        const size_t column = static_cast<size_t>(clockwise ? py : kPanelHeight - 4 - py) / 4;
        for (int px = 0; px < kPanelWidth; px += 4) {
            uint8_t in[4];
            for (int k = 0; k < 4; ++k) {
                const int y = clockwise ? kPanelWidth - 1 - (px + k) : px + k;
                in[k] = source[static_cast<size_t>(y) * source_stride + column];
            }
            for (int r = 0; r < 4; ++r) {
                // Panel row py + r is frame pixel r of the byte (counted from the other end when
                // flipped).
                const int shift = (3 - (clockwise ? r : 3 - r)) * 2;
                uint8_t byte = 0;
                for (int k = 0; k < 4; ++k) {
                    byte = static_cast<uint8_t>(byte | (((in[k] >> shift) & 3) << ((3 - k) * 2)));
                }
                target[static_cast<size_t>(py + r) * target_stride + static_cast<size_t>(px / 4)] =
                    byte;
            }
        }
    }
}

Gravity gravity_of(float x, float y, float z)
{
    // The side down follows gravity in the panel's plane alone (HUD-053), so a device that leans up
    // to 60 degrees from upright still turns; Seeed's classify_orientation in sticky_imu.cpp wanted
    // 0.7 g on one axis, which a device upside down and leaning 45 degrees back never gives.
    constexpr float kEdgeG = 0.5F;   // in the plane: leaning at most 60 degrees from upright
    constexpr float kMarginG = 0.2F; // one side's axis carries this much more than the other's
    constexpr float kFaceG = 0.7F;
    const float ax = std::fabs(x);
    const float ay = std::fabs(y);
    if (std::hypot(x, y) < kEdgeG) {
        if (std::fabs(z) >= kFaceG) return z >= 0 ? Gravity::FaceUp : Gravity::FaceDown;
        return Gravity::Unknown;
    }
    if (ax >= kEdgeG && ax >= ay + kMarginG) return x < 0 ? Gravity::ArrowDown : Gravity::ArrowUp;
    if (ay >= kEdgeG && ay >= ax + kMarginG) return y < 0 ? Gravity::ArrowRight : Gravity::ArrowLeft;
    // Halfway between two sides.
    return Gravity::Unknown;
}

namespace {

// The difference between two directions, -180 to 180 degrees.
float degrees_between(float a, float b)
{
    float d = std::fmod(a - b + 540.0F, 360.0F) - 180.0F;
    return d;
}

}  // namespace

Orientation Settler::feed(const Reading &reading, int64_t ms)
{
    // Seeed's calibration (orientation_for): gravity towards -x is the panel's own landscape.
    struct Edge {
        float degrees;
        Orientation orientation;
    };
    static constexpr Edge kEdges[] = {{180, Orientation::Landscape},
                                      {90, Orientation::Portrait},
                                      {0, Orientation::LandscapeFlipped},
                                      {-90, Orientation::PortraitFlipped}};
    float turning = 0;  // degrees a second
    if (!have_last_ || ms <= last_ms_) {
        x_ = reading.x;
        y_ = reading.y;
    } else {
        const float dt = static_cast<float>(ms - last_ms_);
        const float a = 1.0F - std::exp(-dt / kSmoothingMs);
        x_ += a * (reading.x - x_);
        y_ += a * (reading.y - y_);
    }
    const float degrees = std::atan2(y_, x_) * 180.0F / 3.14159265F;
    if (have_last_ && ms > last_ms_) {
        turning = std::fabs(degrees_between(degrees, degrees_)) * 1000.0F / static_cast<float>(ms - last_ms_);
    }
    degrees_ = degrees;
    last_ms_ = ms;
    have_last_ = true;

    // The edge it stands on, if any; lying flat keeps what is shown.
    std::optional<Orientation> wanted;
    if (std::hypot(x_, y_) >= kEdgeG) {
        for (const Edge &edge : kEdges) {
            if (std::fabs(degrees_between(degrees, edge.degrees)) <= kConeDegrees) wanted = edge.orientation;
        }
    }
    if (!wanted || *wanted == shown_) {
        pending_ = false;
        return shown_;
    }
    if (!pending_ || *wanted != candidate_ || turning > kTurningDegreesPerS) {
        // A new candidate, or the hand still turns: start counting again.
        pending_ = true;
        candidate_ = *wanted;
        since_ = ms;
        return shown_;
    }
    if (ms - since_ >= kSettleMs) {
        shown_ = candidate_;
        pending_ = false;
    }
    return shown_;
}

int64_t SampleClock::stamp(int64_t now_ms, size_t index, size_t count)
{
    const int64_t span = static_cast<int64_t>(count > 0 ? count - 1 : 0) * period_ms_;
    if (index == 0) {
        // On from the last sample; held back to the read's time when running ahead of it by more
        // than a period, but never before the last; counted back from the read after a gap.
        int64_t first = last_ + period_ms_;
        if (!have_last_ || now_ms - (first + span) > 2 * period_ms_) {
            first = now_ms - span;
        } else if (first + span > now_ms + period_ms_) {
            first = now_ms + period_ms_ - span;
        }
        if (have_last_ && first <= last_) first = last_ + 1;
        first_ = first;
    }
    const int64_t at = first_ + static_cast<int64_t>(index) * period_ms_;
    if (index + 1 == count) {
        last_ = at;
        have_last_ = true;
    }
    return at;
}

int turn_poll_ms(bool external, bool settling, bool still)
{
    if (external || settling) return 100;
    return still ? 2000 : 500;
}

}  // namespace hud
