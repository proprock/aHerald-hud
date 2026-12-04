#pragma once

// The HUD's pages and the tiles of Home (HUD-012).

namespace hud {

// About comes last so the views kept in NVS by page keep their places (HUD-023).
enum class Page { Home, Agent, Dashboard, Sessions, Quota, Clock, Weather, Settings, About };

// Which way a page stands; each keeps its own views (HUD-024).
enum class Stand { Landscape, Portrait };

// The tiles on Home, in order: every page but Home.
// The owner's order (HUD-015), About in the eighth place (HUD-023); the ring (nav.cpp) follows it.
constexpr Page kTiles[] = {Page::Dashboard, Page::Agent,   Page::Quota,    Page::Sessions,
                           Page::Clock,     Page::Weather, Page::Settings, Page::About};
constexpr int kTileCount = 8;

}  // namespace hud
