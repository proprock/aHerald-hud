#include "mascot.h"

#include "mascots_data.h"

namespace hud {

Mascot mascot_for(std::string_view, int) { return {}; }

int mascot_pixel(const Mascot &mascot, int x, int y)
{
    if (!mascot || x < 0 || y < 0 || x >= mascot.size || y >= mascot.size) return -1;
    const int stride = (mascot.size + 3) / 4;
    const uint8_t byte = mascot.data[y * stride + x / 4];
    return (byte >> ((3 - (x & 3)) * 2)) & 3;
}

void draw_mascot(Canvas &, int, int, const Mascot &) {}

}  // namespace hud
