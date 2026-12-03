#include "refresh.h"

namespace hud {

namespace {

int level(const uint8_t *frame, int stride, int x, int y)
{
    return (frame[y * stride + x / 4] >> ((3 - (x & 3)) * 2)) & 3;
}

bool grey(int level) { return level == 1 || level == 2; }

// Whether a grey pixel lies in `area`, looked at byte by byte where whole bytes allow.
bool any_grey(const uint8_t *frame, int stride, const Rect &area)
{
    for (int y = area.y; y < area.y + area.h; ++y) {
        for (int x = area.x; x < area.x + area.w; ++x) {
            if (x % 4 == 0 && x + 4 <= area.x + area.w) {
                const uint8_t byte = frame[y * stride + x / 4];
                // All four pixels black (0x00) or white (0xFF) has no grey; otherwise look closer.
                if (byte == 0x00 || byte == 0xFF) {
                    x += 3;
                    continue;
                }
            }
            if (grey(level(frame, stride, x, y))) return true;
        }
    }
    return false;
}

}  // namespace

RefreshPlan plan_refresh(const uint8_t *shown, const uint8_t *next, int width, int height, int stride,
                         bool force_full)
{
    const Rect whole{0, 0, width, height};
    RefreshPlan plan;
    plan.grey = any_grey(next, stride, whole);
    if (force_full) {
        plan.kind = Refresh::Full;
        return plan;
    }
    // The rectangle of changed pixels, found byte by byte, then narrowed to pixels at its sides.
    int left = width;
    int right = -1;
    int top = height;
    int bottom = -1;
    for (int y = 0; y < height; ++y) {
        const uint8_t *a = shown + y * stride;
        const uint8_t *b = next + y * stride;
        for (int i = 0; i < stride; ++i) {
            if (a[i] == b[i]) continue;
            for (int k = 0; k < 4; ++k) {
                const int x = i * 4 + k;
                if (x >= width || level(shown, stride, x, y) == level(next, stride, x, y)) continue;
                left = x < left ? x : left;
                right = x > right ? x : right;
            }
            top = y < top ? y : top;
            bottom = y;
        }
    }
    if (right < 0) return plan;
    if (!plan.grey && !any_grey(shown, stride, whole)) {
        plan.kind = Refresh::Partial;
        plan.area = whole;
        return plan;
    }
    const int x0 = left / 8 * 8;
    const int x1 = (right / 8 + 1) * 8 < width ? (right / 8 + 1) * 8 : width;
    const Rect changed{x0, top, x1 - x0, bottom - top + 1};
    if (any_grey(shown, stride, changed) || any_grey(next, stride, changed)) {
        plan.kind = Refresh::Full;
        return plan;
    }
    plan.kind = Refresh::Partial;
    plan.area = changed;
    return plan;
}

}  // namespace hud
