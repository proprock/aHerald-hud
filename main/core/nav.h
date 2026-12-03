#pragma once

// What the three buttons do (HUD-003, reworked on 2026-12-03 by HUD-012). Pure.
//
// | Where              | UP             | DOWN        | OK               | OK held 2 s |
// |--------------------|----------------|-------------|------------------|-------------|
// | Home (launcher)    | previous tile  | next tile   | open the tile    | -           |
// | Agent ... Weather  | previous page  | next page   | switch the view  | Home        |
// | Settings           | previous item  | next item   | change the item  | Home        |
// | Needs-you takeover | acknowledge    | acknowledge | acknowledge      | acknowledge |
//
// The ring is Agent, Dashboard, Sessions, Quota, Clock, Weather, then Agent again; Home and
// Settings are not on it. Going Home selects the tile of the page left. A new wait takes the screen
// over once; any button acknowledges it and shows the page that was on before.

#include "hud_state.h"
#include "pages.h"
#include "prefs.h"

namespace hud {

enum class Button { Up, Down, Ok, LongOk };
// What a press asks of the device besides redrawing.
enum class Action { None, ChangeSetting, ChangeView };

// What the screen shows, as the buttons left it.
struct View {
    Page page = Page::Home;
    bool takeover = false;  // a new wait covers the page until a button is pressed
    int setting = 0;        // the selected item on Settings
    int tile = 0;           // the selected tile on Home, an index into kTiles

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
    // A swipe up: Home, as OK held.
    void go_home(const HudState &state);
    // A swipe sideways: the page shown before this one; Home when there is none.
    void back(const HudState &state);
    View view(const HudState &state) const;
    Page page() const { return page_; }

private:
    // True when the press only acknowledged a wait that covered the screen.
    bool acknowledged(const HudState &state);
    // Shows `page`, remembering the one left for back().
    void move_to(Page page);

    static constexpr int kHistory = 8;
    Page history_[kHistory] = {};
    int remembered_ = 0;
    Page page_ = Page::Home;
    int setting_ = 0;
    int tile_ = 0;
    bool takeover_ = false;
};

}  // namespace hud
