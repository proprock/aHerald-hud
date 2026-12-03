#pragma once

// The HUD's pages and the tiles of Home (HUD-012).

namespace hud {

enum class Page { Home, Agent, Dashboard, Sessions, Quota, Clock, Weather, Settings };

// The tiles on Home, in order: every page but Home.
// The owner's order (HUD-015); the ring (nav.cpp) follows it.
constexpr Page kTiles[] = {Page::Dashboard, Page::Agent,   Page::Quota,   Page::Sessions,
                           Page::Clock,     Page::Weather, Page::Settings};
constexpr int kTileCount = 7;

}  // namespace hud
