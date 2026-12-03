#include "touch.h"

namespace hud {

Point upright_point(Point panel, Orientation) { return panel; }

Gesture classify(Point, Point) { return {}; }

}  // namespace hud
