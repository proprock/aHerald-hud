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

#include <cstdint>
#include <optional>
#include <string>

#include <vector>

#include "hud_state.h"
#include "keyboard.h"
#include "networks.h"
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
    ScanWifi,    // list the networks around (HUD-035)
    JoinWifi,    // join View::wifi_ssid, with View::keyboard.typed when View::with_password
    Refresh,     // poll aHerald and ask for the forecast now (HUD-056)
    Sleep,       // deep sleep now, confirmed on Settings (HUD-049)
    PowerOff,    // switch the board off, confirmed on Settings
    ChangeSwitch,  // change View::switch_item on the DEBUG screen (HUD-065)
    ChangeAgent,   // switch View::agent_item on the AGENTS screen (HUD-080)
};

// How long a first press on SLEEP or POWER OFF waits for the second (HUD-049).
constexpr int64_t kArmMs = 5'000;

// The Wi-Fi screen over Settings (HUD-035): what a scan heard, the keyboard for a password, the
// join under way, and how it went.
enum class WifiStep { Off, List, Keys, Joining, Result };
// The entries below the networks listed, and on the result of a failed join.
constexpr int kListExtra = 2;  // BACK, SCAN AGAIN
constexpr int kTryAgain = 0;
constexpr int kPassword = 1;
constexpr int kResultBack = 2;
constexpr int kFailedEntries = 3;


// What the screen shows, as the buttons left it.
struct View {
    Page page = Page::Home;
    bool takeover = false;  // a new wait covers the page until a button is pressed
    int setting = 0;        // the selected item on Settings
    int tile = 0;           // the selected tile on Home, an index into kTiles
    bool city = false;      // the city picker covers Settings (HUD-014)
    std::string typed;      // what was typed in it
    bool listing = false;   // it lists the cities found instead of the keys
    int choice = 0;         // the selected city
    WifiStep wifi = WifiStep::Off;  // the Wi-Fi screen covers Settings (HUD-035)
    std::vector<Listed> heard;      // what the last scan heard
    bool scanning = false;
    int entry = 0;                  // the selected network or entry
    std::string wifi_ssid;          // the network picked
    bool with_password = false;     // joined with the password typed, not a saved one or none
    Keyboard keyboard;
    bool joined = false;            // how the last join went
    int debug = -1;                 // the debug page open over About, -1 none (HUD-046)
    int log = 0;                    // the problems' screen, taken modulo their count
    int armed = -1;                 // SLEEP or POWER OFF after a first press, -1 none (HUD-049)
    bool unplug = false;            // on external power: both are off
    bool debug_menu = false;        // Settings offers DEBUG, a debug build (HUD-065)
    bool debug_screen = false;      // the DEBUG screen covers Settings
    int switch_item = 0;            // its selected switch, or kSwitchBack
    bool agents = false;            // the AGENTS screen covers Settings (HUD-080)
    int agent_item = 0;             // its selected entry (agents.h), BACK last
    int agent_entries = 10;         // its entries, BACK included (agent_entries())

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
        return prefs.sound != Volume::Off;
    }
    // A debug build: Settings offers DEBUG as its last item (HUD-065).
    void set_debug_menu(bool on) { debug_menu_ = on; }
    // The AGENTS screen's entries, BACK included (agent_entries(); HUD-080).
    void set_agent_entries(int entries) { agent_entries_ = entries; }
    // A press of `button`; `settings` is the number of items on Settings. A press while a wait
    // covers the screen only acknowledges it.
    Action press(Button button, const HudState &state, int settings);
    // A tap (HUD-009): on Home it opens tile `tile` (-1 when it missed every tile); elsewhere it is a
    // short OK. While a wait covers the screen it only acknowledges it.
    Action tap(int tile, const HudState &state, int settings);
    // On the city picker a tap hits a key or a listed city (-1: neither); see tap_target().
    // A city search ended with `found` cities: the picker lists them (none keeps the keys).
    void on_search_result(int found);
    // A scan for the Wi-Fi screen ended with these networks.
    void on_wifi_scan(std::vector<Listed> heard);
    // A join asked from the Wi-Fi screen ended.
    void on_wifi_join(bool joined);
    // Whether external power is in: SLEEP and POWER OFF do nothing then (HUD-049).
    void on_power(bool external);
    // The local time, before presses and on every pass; true when a first press on SLEEP or POWER
    // OFF ran out (kArmMs) and the page changed.
    bool tick(int64_t now_ms);
    // A swipe up: Home, as OK held.
    void go_home(const HudState &state);
    // A swipe down (HUD-056): Action::Refresh, or nothing when it only acknowledged a wait that
    // covered the screen.
    Action refresh(const HudState &state);
    // Shows `page` on a request over USB (HUD-019), as if chosen with the buttons; it also
    // acknowledges a wait that covers the screen.
    void show(Page page);
    // On About, opens its view `view` on a request over USB (HUD-051, aHerald's AH-361): 0 About,
    // 1 the system page, 2 the log (HUD-052), then the log's later screens, counted round as DOWN
    // does. Returns false on any other page, whose views live in Prefs.
    bool show_view(int view);
    // About's view as show_view numbers it, for the answer; nullopt on any other page.
    std::optional<int> own_view() const;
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
    Action wifi_press(Button button, int step);
    Action switch_press(Button button, int step);
    // The AGENTS screen (HUD-080): UP and DOWN step its entries, OK switches one or takes BACK.
    Action agent_press(Button button, int step);
    Action open_wifi();
    void close_wifi();
    Action pick_network();

    Page page_ = Page::Home;
    int setting_ = 0;
    int debug_ = -1;  // the debug page open over About (HUD-046)
    int log_ = 0;     // the problems' screen, taken modulo their count
    int tile_ = 0;
    bool takeover_ = false;
    bool city_ = false;
    Keyboard city_keys_;  // the city picker types on the Wi-Fi keyboard (HUD-037)
    bool listing_ = false;
    int found_ = 0;
    int choice_ = 0;
    WifiStep wifi_ = WifiStep::Off;
    std::vector<Listed> heard_;
    bool scanning_ = false;
    int entry_ = 0;
    std::string wifi_ssid_;
    bool with_password_ = false;
    Keyboard keyboard_;
    bool joined_ = false;
    int armed_ = -1;
    int64_t armed_ms_ = 0;
    int64_t now_ms_ = 0;
    bool external_ = false;
    bool debug_menu_ = false;
    bool debug_screen_ = false;
    bool agents_ = false;
    int agent_item_ = 0;
    int agent_entries_ = 10;
    int switch_item_ = 0;
};

}  // namespace hud
