#include "mascot.h"

#include "mascots_data.h"

#include <cstring>

namespace hud {

Mascot mascot_for(std::string_view harness, int max_size)
{
    Mascot best;
    for (int i = 0; i < mascot_data::kCount; ++i) {
        const mascot_data::Entry &entry = mascot_data::kEntries[i];
        if (harness != entry.harness || entry.size > max_size || entry.size <= best.size) continue;
        best = Mascot{entry.size, entry.data};
    }
    return best;
}

int mascot_pixel(const Mascot &mascot, int x, int y)
{
    if (!mascot || x < 0 || y < 0 || x >= mascot.size || y >= mascot.size) return -1;
    const int stride = (mascot.size + 3) / 4;
    const uint8_t byte = mascot.data[y * stride + x / 4];
    return (byte >> ((3 - (x & 3)) * 2)) & 3;
}


void draw_mascot(Canvas &canvas, int x, int y, const Mascot &mascot)
{
    if (!mascot) return;
    const int stride = (mascot.size + 3) / 4;
    // Whole bytes at a time when the image starts on a byte and its rows fit the canvas: drawing it
    // pixel by pixel kept the model locked for about 110 ms on the device (HUD-008).
    const bool aligned = x >= 0 && x % 4 == 0 && mascot.size % 4 == 0 &&
                         x + mascot.size <= canvas.width() && canvas.data() != nullptr;
    for (int j = 0; j < mascot.size; ++j) {
        const int row = y + j;
        if (row < 0 || row >= canvas.height()) continue;
        const size_t start = static_cast<size_t>(row) * canvas.stride() + static_cast<size_t>(x / 4);
        if (aligned && start + static_cast<size_t>(stride) <= canvas.capacity()) {
            const uint8_t *source = mascot.data + j * stride;
            uint8_t *target = canvas.data() + start;
            std::memcpy(target, source, static_cast<size_t>(stride));
            continue;
        }
        for (int i = 0; i < mascot.size; ++i) {
            canvas.draw_pixel(x + i, row, static_cast<GrayLevel>(mascot_pixel(mascot, i, j)));
        }
    }
}

}  // namespace hud
