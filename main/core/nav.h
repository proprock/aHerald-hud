#pragma once

// What the three buttons do (HUD-003, reworked on 2026-12-03 by HUD-012). Pure.
//
// | Where              | UP             | DOWN        | OK               | OK held 2 s |
// |--------------------|----------------|-------------|------------------|-------------|
// | Home (launcher)    | previous tile  | next tile   | open the tile    | -           |
// | Agent ... Weather  | previous page  | next page   | switch the view  | Home        |
// | Settings           | previous item  | next item   | change the item  | Home        |
// | City keys          | previous key   | next key    | press the key    | Settings    |
// | City list          | previous city  | next city   | choose the city  | the keys    |
// | Needs-you takeover | acknowledge    | acknowledge | acknowledge      | acknowledge |
//
// The ring is Dashboard, Agent, Quota, Sessions, Clock, Weather, then Dashboard again; Home and
// Settings are not on it. Going Home selects the tile of the page left. A new wait takes the screen
// over once; any button acknowledges it and shows the page that was on before.

#include <string>

#include "hud_state.h"
#include "pages.h"
#include "prefs.h"

namespace hud {

enum class Button { Up, Down, Ok, LongOk };
// What a press asks of the device besides redrawing.
enum class Action {
    None,
    ChangeSetting,
    ChangeView,
    SearchCity,  // look up View::typed (HUD-014)
    ChooseCity,  // take the city at View::choice of the last search
    ClearCity,   // no city: the weather is off
};

// The city picker's keys (HUD-014): A to Z, then these. OK on CITY in Settings opens it.
constexpr int kSpaceKey = 26;
constexpr int kDeleteKey = 27;
constexpr int kSearchKey = 28;
constexpr int kClearKey = 29;
constexpr int kBackKey = 30;
constexpr int kCityKeyCount = 31;
// The longest name that can be typed, and the shortest Open-Meteo looks up.
constexpr size_t kMaxTyped = 24;
constexpr size_t kMinTyped = 2;

// What the screen shows, as the buttons left it.
struct View {
    Page page = Page::Home;
    bool takeover = false;  // a new wait covers the page until a button is pressed
    int setting = 0;        // the selected item on Settings
    int tile = 0;           // the selected tile on Home, an index into kTiles
    bool city = false;      // the city picker covers Settings (HUD-014)
    std::string typed;      // what was typed in it
    int key = 0;            // the selected key
    bool listing = false;   // it lists the cities found instead of the keys
    int choice = 0;         // the selected city

    View() = default;
    View(Page page_) : page(page_) {}  // NOLINT: a page alone is a view without takeover
    View(Page page_, bool takeover_, int setting_ = 0, int tile_ = 0)
        : page(page_), takeover(takeover_), setting(setting_), tile(tile_)
    {
    }
};

class Nav {
public:
    // A session started to need you: it takes the screen over. Returns whether to beep.
    bool on_new_wait(const Prefs &prefs = {})
    {
        takeover_ = true;
        return prefs.sound;
    }
    // A press of `button`; `settings` is the number of items on Settings. A press while a wait
    // covers the screen only acknowledges it.
    Action press(Button button, const HudState &state, int settings);
    // A tap (HUD-009): on Home it opens tile `tile` (-1 when it missed every tile); elsewhere it is a
    // short OK. While a wait covers the screen it only acknowledges it.
    Action tap(int tile, const HudState &state, int settings);
    // On the city picker a tap hits a key or a listed city (-1: neither); see tap_target().
    // A city search ended with `found` cities: the picker lists them (none keeps the keys).
    void on_search_result(int found);
    // A swipe up: Home, as OK held.
    void go_home(const HudState &state);
    // Shows `page` on a request over USB (HUD-019), as if chosen with the buttons; it also
    // acknowledges a wait that covers the screen.
    void show(Page page);
    View view(const HudState &state) const;
    Page page() const { return page_; }

private:
    // True when the press only acknowledged a wait that covered the screen.
    bool acknowledged(const HudState &state);
    // Shows `page`.
    void move_to(Page page);
    // The city picker: opened empty from Settings; a press on its keys or its list.
    void open_city();
    Action city_press(Button button, int step);

    Page page_ = Page::Home;
    int setting_ = 0;
    int tile_ = 0;
    bool takeover_ = false;
    bool city_ = false;
    std::string typed_;
    int key_ = 0;
    bool listing_ = false;
    int found_ = 0;
    int choice_ = 0;
};

}  // namespace hud
