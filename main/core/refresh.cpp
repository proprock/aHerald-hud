#include "refresh.h"

#include <algorithm>
#include <cmath>

#include "clock.h"

namespace hud {

namespace {

int level(const uint8_t *frame, int stride, int x, int y)
{
    return (frame[y * stride + x / 4] >> ((3 - (x & 3)) * 2)) & 3;
}

bool grey(int level) { return level == 1 || level == 2; }

// Whether the frame has a grey pixel; whole black or white bytes are skipped.
bool any_grey(const uint8_t *frame, int stride, int width, int height)
{
    for (int y = 0; y < height; ++y) {
        for (int i = 0; i < stride; ++i) {
            const uint8_t byte = frame[y * stride + i];
            if (byte == 0x00 || byte == 0xFF) continue;
            for (int k = 0; k < 4 && i * 4 + k < width; ++k) {
                if (grey(level(frame, stride, i * 4 + k, y))) return true;
            }
        }
    }
    return false;
}

}  // namespace

RefreshPlan plan_refresh(const uint8_t *shown, const uint8_t *next, int width, int height, int stride,
                         bool force_full)
{
    RefreshPlan plan;
    plan.grey = any_grey(next, stride, width, height);
    if (force_full) {
        plan.kind = Refresh::Full;
        return plan;
    }
    bool changed = false;
    for (int y = 0; y < height; ++y) {
        const uint8_t *a = shown + y * stride;
        const uint8_t *b = next + y * stride;
        for (int i = 0; i < stride; ++i) {
            if (a[i] == b[i]) continue;
            for (int k = 0; k < 4; ++k) {
                const int x = i * 4 + k;
                if (x >= width) break;
                const int before = level(shown, stride, x, y);
                const int after = level(next, stride, x, y);
                if (before == after) continue;
                // A grey pixel changing, or one turning grey, needs the greyscale waveform.
                if (grey(before) || grey(after)) {
                    plan.kind = Refresh::Full;
                    return plan;
                }
                changed = true;
            }
        }
    }
    plan.kind = changed ? Refresh::Partial : Refresh::None;
    return plan;
}

bool timer_redraw_due(bool clock_known, int64_t since_drawn_ms)
{
    return !clock_known && since_drawn_ms >= kTimerRedrawMs;
}

std::optional<const char *> redraw_cause(const RedrawInput &input)
{
    if (input.falls_asleep) return "sleep";
    if (input.disarmed) return "disarm";
    if (input.cable_changed) return "power";
    if (timer_redraw_due(input.utc.has_value(), input.since_drawn_ms)) return "timer";
    if (input.utc && input.minute_on && *input.utc / 60 != input.minute_shown) return "minute";
    if (input.room_changed) return "room";
    if (input.turned) return "turn";
    return std::nullopt;
}

bool indoor_changed(const std::optional<Indoor> &before, const Indoor &now)
{
    return !before || std::lround(before->temperature * 10) != std::lround(now.temperature * 10) ||
           std::lround(before->humidity) != std::lround(now.humidity);
}

int64_t loop_wait_ms(bool imu, int turn_poll_ms, std::optional<int64_t> utc, bool minute_on)
{
    int64_t wait = imu ? turn_poll_ms : kTimerRedrawMs;
    if (utc && minute_on) wait = std::min(wait, ms_to_next_minute(*utc) + 20);
    return wait;
}

}  // namespace hud
