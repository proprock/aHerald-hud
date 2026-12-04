#include "show.h"

namespace hud {

const char *page_name(Page) { return ""; }

std::optional<Page> page_named(std::string_view) { return std::nullopt; }

std::optional<Orientation> held_after(std::optional<Orientation> held, std::optional<Layout>)
{
    return held;
}

Orientation shown_orientation(std::optional<Orientation>, Orientation sensed) { return sensed; }

Prefs with_view(Prefs prefs, Page, int) { return prefs; }

std::string shown_record(uint32_t, Page, int, Orientation, bool) { return ""; }

}  // namespace hud
