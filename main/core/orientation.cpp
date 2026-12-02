#include "orientation.h"

namespace hud {

Orientation orientation_for(Gravity, Orientation current)
{
    return current;
}

int frame_width(Orientation)
{
    return 800;
}

int frame_height(Orientation)
{
    return 480;
}

void rotate_into(const Canvas &, Canvas &, Orientation) {}

}  // namespace hud
