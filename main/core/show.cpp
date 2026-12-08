#include "show.h"

#include <algorithm>

namespace hud {

namespace {

struct Named {
    Page page;
    const char *name;
};

// The first name of a page is the one the answer gives (HUD-062: the quota page is "usage", as
// aHerald's AH-368 calls it; "quota" from an older aHerald still finds it).
constexpr Named kPageNames[] = {
    {Page::Home, "home"},         {Page::Dashboard, "dashboard"}, {Page::Agent, "agent"},
    {Page::Quota, "usage"},       {Page::Sessions, "sessions"},   {Page::Clock, "clock"},
    {Page::Weather, "weather"},   {Page::Settings, "settings"},   {Page::About, "about"},
    {Page::Quota, "quota"},
};

const char *orientation_name(Orientation orientation)
{
    switch (orientation) {
    case Orientation::Landscape: return "landscape";
    case Orientation::Portrait: return "portrait";
    case Orientation::LandscapeFlipped: return "landscape_flipped";
    case Orientation::PortraitFlipped: return "portrait_flipped";
    }
    return "landscape";
}

}  // namespace

const char *page_name(Page page)
{
    for (const Named &named : kPageNames) {
        if (named.page == page) return named.name;
    }
    return "home";
}

std::optional<Page> page_named(std::string_view name)
{
    for (const Named &named : kPageNames) {
        if (name == named.name) return named.page;
    }
    return std::nullopt;
}

std::optional<Orientation> held_after(std::optional<Orientation> held, std::optional<Layout> layout)
{
    if (!layout) return held;
    switch (*layout) {
    case Layout::Auto: return std::nullopt;
    case Layout::Landscape: return Orientation::Landscape;
    case Layout::Portrait: return Orientation::Portrait;
    }
    return held;
}

Orientation shown_orientation(std::optional<Orientation> held, Orientation sensed)
{
    return held.value_or(sensed);
}

Prefs with_view(Prefs prefs, Page page, int view, Stand stand)
{
    prefs.views[static_cast<size_t>(stand)][static_cast<size_t>(page)] =
        static_cast<uint8_t>(std::clamp(view, 0, view_count(page) - 1));
    return prefs;
}

std::string shown_record(uint32_t id, Page page, int view, Orientation orientation, bool automatic)
{
    return "{\"shown\":{\"id\":" + std::to_string(id) + ",\"page\":\"" + page_name(page) +
           "\",\"view\":" + std::to_string(view) + ",\"orientation\":\"" +
           orientation_name(orientation) + "\",\"auto\":" + (automatic ? "true" : "false") + "}}";
}

}  // namespace hud
