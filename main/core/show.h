#pragma once

// Showing a page on request over USB (HUD-019; aHerald's docs/hud-protocol.md, "Show a page (USB
// only)"): the page names, the orientation a request holds, the view it picks and the answer sent
// once the panel shows it. Nothing here is written to NVS.

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "message.h"
#include "orientation.h"
#include "pages.h"
#include "prefs.h"

namespace hud {

// The protocol's name of a page, and the page of a name.
const char *page_name(Page page);
std::optional<Page> page_named(std::string_view name);

// The orientation held after a request: unchanged without a layout, none (the accelerometer's)
// for Auto, else the one asked for.
std::optional<Orientation> held_after(std::optional<Orientation> held, std::optional<Layout> layout);

// The orientation to draw in: the held one, else the one the accelerometer settled on.
Orientation shown_orientation(std::optional<Orientation> held, Orientation sensed);

// `prefs` with `page` in view `view`, kept within the page's views.
Prefs with_view(Prefs prefs, Page page, int view, Stand stand);

// The answer once the panel shows `page` in `view` and `orientation`; `automatic` when the
// accelerometer decides the orientation. JSON, without the frame.
std::string shown_record(uint32_t id, Page page, int view, Orientation orientation, bool automatic);

}  // namespace hud
