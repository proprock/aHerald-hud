#pragma once

// The HUD's pages and the tiles of Home (HUD-012).

namespace hud {

enum class Page { Home, Agent, Dashboard, Sessions, Quota, Clock, Weather, Settings };

// The tiles on Home, in order: every page but Home.
constexpr Page kTiles[] = {Page::Agent, Page::Dashboard, Page::Sessions, Page::Quota,
                           Page::Clock, Page::Weather,   Page::Settings};
constexpr int kTileCount = 7;

}  // namespace hud
