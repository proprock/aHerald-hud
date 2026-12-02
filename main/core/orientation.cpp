#include "orientation.h"

#include <cmath>

namespace hud {

namespace {

constexpr int kPanelWidth = 800;
constexpr int kPanelHeight = 480;

int pixel(const Canvas &canvas, int x, int y)
{
    const uint8_t byte = canvas.data()[static_cast<size_t>(y) * canvas.stride() + x / 4];
    return (byte >> ((3 - (x & 3)) * 2)) & 3;
}

void put(Canvas &canvas, int x, int y, int value)
{
    uint8_t &byte = canvas.data()[static_cast<size_t>(y) * canvas.stride() + x / 4];
    const int shift = (3 - (x & 3)) * 2;
    byte = static_cast<uint8_t>((byte & ~(3 << shift)) | (value << shift));
}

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

void rotate_into(const Canvas &frame, Canvas &panel, Orientation orientation)
{
    const int w = frame_width(orientation);
    const int h = frame_height(orientation);
    if (frame.width() != w || frame.height() != h || panel.width() != kPanelWidth ||
        panel.height() != kPanelHeight || frame.data() == nullptr || panel.data() == nullptr) {
        return;
    }
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            int px = x;
            int py = y;
            switch (orientation) {
            case Orientation::Landscape: break;
            case Orientation::LandscapeFlipped:
                px = kPanelWidth - 1 - x;
                py = kPanelHeight - 1 - y;
                break;
            case Orientation::Portrait:  // Turned a quarter clockwise.
                px = kPanelWidth - 1 - y;
                py = x;
                break;
            case Orientation::PortraitFlipped:
                px = y;
                py = kPanelHeight - 1 - x;
                break;
            }
            put(panel, px, py, pixel(frame, x, y));
        }
    }
}

Gravity gravity_of(float x, float y, float z)
{
    // Seeed's classify_orientation in sticky_imu.cpp, on the raw reading.
    constexpr float kThresholdG = 0.70F;
    const float ax = std::fabs(x);
    const float ay = std::fabs(y);
    const float az = std::fabs(z);
    if (az >= kThresholdG && az > ax && az > ay) return z >= 0 ? Gravity::FaceUp : Gravity::FaceDown;
    if (ax >= kThresholdG && ax > ay) return x < 0 ? Gravity::ArrowDown : Gravity::ArrowUp;
    if (ay >= kThresholdG && ay > ax) return y < 0 ? Gravity::ArrowRight : Gravity::ArrowLeft;
    return Gravity::Unknown;
}

Orientation Settler::feed(const Reading &reading, int64_t ms)
{
    const bool moving = have_last_ && (std::fabs(reading.x - last_.x) > kMovingG ||
                                       std::fabs(reading.y - last_.y) > kMovingG ||
                                       std::fabs(reading.z - last_.z) > kMovingG);
    last_ = reading;
    have_last_ = true;
    const Orientation wanted = orientation_for(gravity_of(reading.x, reading.y, reading.z), shown_);
    if (wanted == shown_) {
        pending_ = false;
        return shown_;
    }
    if (!pending_ || wanted != candidate_ || moving) {
        // A new candidate, or the device still moves: start counting again.
        pending_ = true;
        candidate_ = wanted;
        since_ = ms;
        return shown_;
    }
    if (ms - since_ >= kSettleMs) {
        shown_ = candidate_;
        pending_ = false;
    }
    return shown_;
}

}  // namespace hud
