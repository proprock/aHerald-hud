#include "mascot.h"

#include "mascots_data.h"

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
    for (int j = 0; j < mascot.size; ++j) {
        for (int i = 0; i < mascot.size; ++i) {
            const bool dark = mascot_pixel(mascot, i, j) <= 1;
            canvas.draw_pixel(x + i, y + j, dark ? GrayLevel::Black : GrayLevel::White);
        }
    }
}

}  // namespace hud
