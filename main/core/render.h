#pragma once

// Draws the HUD on the Sticky's 800 x 480 canvas, in black and white only so every update can use
// the panel's partial refresh.

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "canvas.h"
#include "hud_state.h"
#include "nav.h"
#include "prefs.h"

namespace hud {


// What fills the screen below the status bar.
enum class Screen {
    City,
    Wifi,  // the Wi-Fi screen over Settings (HUD-035)
    Waiting,
    UpdateFirmware,
    Reprovision,
    NeedsYou,
    Home,
    Agent,
    Dashboard,
    Sessions,
    Quota,
    Clock,
    Weather,
    Settings,
    About,
    Debug,  // a debug page over About (HUD-046)
    Switches,  // the DEBUG screen over Settings (HUD-065)
    Agents,    // the AGENTS screen over Settings (HUD-080)
};

constexpr int kWidth = 800;
constexpr int kHeight = 480;
constexpr int kStatusBarHeight = 48;

// The device's own power, shown at the right of the status bar.
struct Power {
    int percent = -1;       // state of charge, 0..100; -1 when the fuel gauge could not be read
    bool external = false;  // external (USB) power is present
    bool charging = true;   // on external power, whether the charger may charge (HUD-045)
};

// A part of the canvas a block draws into, so a page can be the whole screen or one tile of a
// larger one, in either orientation.
struct Rect {
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;
};

// The debug pages' screens (HUD-046): for `lines` (a title, then its lines) drawn in `body`, the
// index of the first line on each screen after the title, which every screen repeats; one screen
// when all fit. UP and DOWN step round them.
std::vector<size_t> debug_screen_starts(const std::vector<std::string> &lines, const Rect &body);
// Standing wide, a page with headings that would take more than one screen goes in two columns
// (HUD-052): the index of its last heading, which starts the right column; 0 for one column.
size_t debug_column_split(const std::vector<std::string> &lines, const Rect &body);


// How `area` stands: portrait when taller than wide (HUD-024).
inline Stand stand_of(const Rect &area) { return area.h > area.w ? Stand::Portrait : Stand::Landscape; }

// The screen for this state and what the buttons left: a takeover by a new wait first, then
// Settings, which every problem leaves reachable, then a problem, then waiting for data, then the
// chosen page.
Screen screen_for(const HudState &state, const View &view);

// Where Agent draws `harness`'s mascot in `area` (the whole page): a square half the page's height
// at its left in landscape and at its top in portrait; empty when the harness has no mascot.
Rect agent_mascot(const Rect &area, std::string_view harness, int view = 0);

// Tile `index` of Home in `area` (the whole page): four across in landscape, two in portrait.
Rect home_tile(const Rect &area, int index);

// The city picker's key `i` and listed city `i` in `area` (HUD-014).
Rect city_row(const Rect &area, int i);
// Settings' row `i` of `rows` in `area`, an item (HUD-036); lying wide in two columns, the first
// half of the rows on the left (HUD-086).
Rect settings_row(const Rect &area, int i, int rows = kSettingRows);
// Settings' button `i` (0 SLEEP, 1 POWER OFF, 2 DEBUG in a debug build) of `count` in one row at
// the bottom of `area` (HUD-049, HUD-065); the DEBUG screen's BACK is the one of one.
Rect settings_button(const Rect &area, int i, int count = 2);
// The AGENTS screen's entry `entry` (agents.h; not BACK, which is settings_button(area, 0, 1)) with
// `usage` usage agents listed: the harnesses' column and the usage column side by side in
// landscape, one above the other in portrait, each under its heading (HUD-080).
Rect agent_row(const Rect &area, int entry, int usage);
// The Wi-Fi screen's row `i` (a network, or an entry under a join's result)
// and keyboard key `i` in `area` (HUD-035).
Rect wifi_row(const Rect &area, int i);
// The Wi-Fi list's buttons in one row at the bottom: 0 BACK at the left, 1 SCAN AGAIN at the right.
Rect wifi_button(const Rect &area, int i);
// The keyboard's key `i` and the screen's buttons beside the field (0 CLEAR at its right, 1 BACK at
// its left), on
// the Wi-Fi password and the city picker alike (HUD-037).
Rect keyboard_key(const Rect &area, const Keyboard &keyboard, int i);
Rect keyboard_button(const Rect &area, int i);
// What a tap at (x, y) of `area` hits for Nav::tap(): the Home tile, the picker's key or listed
// city, the Wi-Fi screen's row or key; -1 for none.
int tap_target(const View &view, const Rect &area, int x, int y);

// The Home tile at upright point (x, y) of `area`; -1 when it is on none.
int home_tile_at(const Rect &area, int x, int y);

// The live hint under each Home tile, in kTiles order.
std::vector<std::string> home_hints(const HudState &state, Transport transport, const Device &device = Device{},
                                    int64_t local_ms = 0);

// Draws the page into `area`, laid out for its size (landscape 800 x 480 or portrait 480 x 800);
// nothing is drawn outside it.
void render(Canvas &canvas, Rect area, const HudState &state, const View &view, Transport transport,
            int64_t local_ms, const Power &power = {}, const Device &device = {});

// The whole canvas.
void render(Canvas &canvas, const HudState &state, const View &view, Transport transport,
            int64_t local_ms, const Power &power = {}, const Device &device = {});

}  // namespace hud
