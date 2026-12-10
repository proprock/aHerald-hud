#include "nav.h"

#include <algorithm>

namespace hud {

namespace {

constexpr Page kRing[] = {Page::Dashboard, Page::Agent,   Page::Quota,
                          Page::Sessions,  Page::Clock,   Page::Weather};
constexpr int kRingSize = 6;

int ring_index(Page page)
{
    for (int i = 0; i < kRingSize; ++i) {
        if (kRing[i] == page) return i;
    }
    return 0;
}

int tile_index(Page page)
{
    for (int i = 0; i < kTileCount; ++i) {
        if (kTiles[i] == page) return i;
    }
    return 0;
}

int wrap(int value, int size) { return (value % size + size) % size; }

}  // namespace

bool Nav::acknowledged(const HudState &state)
{
    if (!takeover_) return false;
    takeover_ = false;
    // A wait that ended before the press no longer covers anything to acknowledge.
    return state.any_needs_you();
}

void Nav::move_to(Page page)
{
    if (page == page_) return;
    city_ = false;
    debug_ = -1;
    log_ = 0;
    close_wifi();
    debug_screen_ = false;
    agents_ = false;
    if (page == Page::Home) tile_ = tile_index(page_);
    if (page == Page::Settings) setting_ = 0;
    armed_ = -1;
    page_ = page;
}

Action Nav::press(Button button, const HudState &state, int settings)
{
    if (acknowledged(state)) return Action::None;
    const int step = button == Button::Down ? 1 : -1;
    switch (page_) {
    case Page::Home:
        if (button == Button::Ok) {
            move_to(kTiles[tile_]);
        } else if (button != Button::LongOk) {
            tile_ = wrap(tile_ + step, kTileCount);
        }
        return Action::None;
    case Page::Settings:
        if (city_) return city_press(button, step);
        if (wifi_ != WifiStep::Off) return wifi_press(button, step);
#if AHUD_SWITCHES
        if (debug_screen_) return switch_press(button, step);
#endif
        if (agents_) return agent_press(button, step);
        if (button == Button::Ok && (setting_ == kSleepItem || setting_ == kPowerOffItem)) {
            // A first press arms the button, a second acts; on the cable neither (HUD-049).
            if (external_) return Action::None;
            if (armed_ == setting_) {
                armed_ = -1;
                return setting_ == kSleepItem ? Action::Sleep : Action::PowerOff;
            }
            armed_ = setting_;
            armed_ms_ = now_ms_;
            return Action::None;
        }
        armed_ = -1;  // any other press lets a first one go
#if AHUD_SWITCHES
        if (button == Button::Ok && debug_menu_ && setting_ == kDebugItem) {
            debug_screen_ = true;
            switch_item_ = 0;
            return Action::None;
        }
#endif
        if (button == Button::Ok && setting_ == kAgentsItem) {
            agents_ = true;
            agent_item_ = 0;
            return Action::None;
        }
        if (button == Button::Ok && setting_ == kWifiItem) return open_wifi();
        if (button == Button::Ok && setting_ == kCityItem) {
            open_city();
            return Action::None;
        }
        if (button == Button::Ok) return Action::ChangeSetting;
        if (button == Button::LongOk) {
            move_to(Page::Home);
        } else if (settings > 0) {
            setting_ = wrap(setting_ + step, settings);
        }
        return Action::None;
    case Page::About:
        // OK steps round About's views as on the other pages: About, then the debug pages (HUD-046);
        // they are not kept as the page's default.
        if (button == Button::LongOk) {
            move_to(Page::Home);
        } else if (button == Button::Ok) {
            debug_ = debug_ + 1 < kDebugPages ? debug_ + 1 : -1;
            log_ = 0;
        } else if (debug_ >= 0) {
            // On a debug page UP and DOWN step round its screens, on the log DOWN to older
            // problems; the page takes the step modulo its screens (HUD-052: the system page may
            // take two standing wide).
            log_ = std::clamp(log_ + step, -1000, 1000);
        }
        return Action::None;
    default:
        if (button == Button::Ok) return Action::ChangeView;
        if (button == Button::LongOk) {
            move_to(Page::Home);
        } else {
            move_to(kRing[wrap(ring_index(page_) + step, kRingSize)]);
        }
        return Action::None;
    }
}

Action Nav::tap(int tile, const HudState &state, int settings)
{
    if (page_ == Page::Settings && city_) {
        if (acknowledged(state)) return Action::None;
        if (listing_ && tile >= 0 && tile < found_) {
            choice_ = tile;
            return city_press(Button::Ok, 0);
        }
        if (!listing_ && tile >= 0 && tile <= back_index(city_keys_)) {
            city_keys_.key = tile;
            return city_press(Button::Ok, 0);
        }
        return Action::None;
    }
    if (page_ == Page::Settings && wifi_ != WifiStep::Off) {
        if (acknowledged(state)) return Action::None;
        int count = 0;
        switch (wifi_) {
        case WifiStep::List: count = static_cast<int>(heard_.size()) + kListExtra; break;
        case WifiStep::Keys: count = back_index(keyboard_) + 1; break;
        case WifiStep::Result: count = joined_ ? 1 : kFailedEntries; break;
        default: break;
        }
        if (tile < 0 || tile >= count) return Action::None;
        if (wifi_ == WifiStep::Keys) {
            keyboard_.key = tile;
        } else {
            entry_ = tile;
        }
        return wifi_press(Button::Ok, 0);
    }
#if AHUD_SWITCHES
    if (page_ == Page::Settings && debug_screen_) {
        if (acknowledged(state)) return Action::None;
        if (tile < 0 || tile >= kSwitchEntries) return Action::None;
        switch_item_ = tile;
        return switch_press(Button::Ok, 0);
    }
#endif
    if (page_ == Page::Settings && agents_) {
        if (acknowledged(state)) return Action::None;
        if (tile < 0 || tile >= agent_entries_) return Action::None;
        agent_item_ = tile;
        return agent_press(Button::Ok, 0);
    }
    // Settings acts on the row tapped; beside the rows nothing (HUD-036).
    if (page_ == Page::Settings && !city_) {
        if (acknowledged(state)) return Action::None;
        if (tile < 0 || tile >= settings) return Action::None;
        if (tile != setting_) armed_ = -1;
        setting_ = tile;
        return press(Button::Ok, state, settings);
    }
    if (page_ != Page::Home) return press(Button::Ok, state, settings);
    if (acknowledged(state)) return Action::None;
    if (tile >= 0 && tile < kTileCount) {
        tile_ = tile;
        move_to(kTiles[tile]);
    }
    return Action::None;
}

void Nav::on_power(bool external)
{
    external_ = external;
    if (external) armed_ = -1;
}

bool Nav::tick(int64_t now_ms)
{
    now_ms_ = now_ms;
    if (armed_ < 0 || now_ms - armed_ms_ < kArmMs) return false;
    armed_ = -1;
    return true;
}

void Nav::go_home(const HudState &state)
{
    if (acknowledged(state)) return;
    move_to(Page::Home);
}

Action Nav::refresh(const HudState &state)
{
    if (acknowledged(state)) return Action::None;
    return Action::Refresh;
}

void Nav::show(Page page)
{
    takeover_ = false;
    move_to(page);
}

bool Nav::show_view(int view)
{
    if (page_ != Page::About) return false;
    view = std::clamp(view, 0, 1000);
    debug_ = std::min(view, kDebugPages) - 1;
    log_ = std::max(0, view - kDebugPages);
    return true;
}

std::optional<int> Nav::own_view() const
{
    if (page_ != Page::About) return std::nullopt;
    if (debug_ < kDebugPages - 1) return debug_ + 1;
    return kDebugPages + std::max(0, log_);
}

void Nav::open_city()
{
    city_ = true;
    city_keys_ = Keyboard{};
    city_keys_.search = true;
    listing_ = false;
    found_ = 0;
    choice_ = 0;
}

Action Nav::city_press(Button button, int step)
{
    if (listing_) {
        if (button == Button::LongOk) {
            listing_ = false;
        } else if (button == Button::Ok) {
            city_ = false;
            return Action::ChooseCity;
        } else {
            choice_ = wrap(choice_ + step, found_);
        }
        return Action::None;
    }
    if (button == Button::LongOk) {
        city_ = false;
        return Action::None;
    }
    if (button != Button::Ok) {
        move_key(city_keys_, step);
        return Action::None;
    }
    switch (press_key(city_keys_, city_keys_.key)) {
    case KeyResult::Join: return Action::SearchCity;
    case KeyResult::Clear: city_ = false; return Action::ClearCity;
    case KeyResult::Back: city_ = false; return Action::None;
    case KeyResult::None: break;
    }
    return Action::None;
}

Action Nav::open_wifi()
{
    wifi_ = WifiStep::List;
    heard_.clear();
    scanning_ = true;
    entry_ = 0;
    return Action::ScanWifi;
}

void Nav::close_wifi()
{
    wifi_ = WifiStep::Off;
    // The password is not kept once the screen is left.
    keyboard_ = Keyboard{};
}

Action Nav::pick_network()
{
    const Listed &network = heard_[static_cast<size_t>(entry_)];
    wifi_ssid_ = network.ssid;
    keyboard_ = Keyboard{};
    if (network.saved || network.open) {
        with_password_ = false;
        wifi_ = WifiStep::Joining;
        return Action::JoinWifi;
    }
    wifi_ = WifiStep::Keys;
    return Action::None;
}

Action Nav::wifi_press(Button button, int step)
{
    const int listed = static_cast<int>(heard_.size());
    switch (wifi_) {
    case WifiStep::List:
        if (button == Button::LongOk) {
            close_wifi();
        } else if (button != Button::Ok) {
            entry_ = wrap(entry_ + step, listed + kListExtra);
        } else if (entry_ < listed) {
            return pick_network();
        } else if (entry_ == listed) {
            close_wifi();  // BACK, at the left of the bottom row
        } else {
            return open_wifi();  // SCAN AGAIN, at its right
        }
        return Action::None;
    case WifiStep::Keys:
        if (button == Button::LongOk) {
            wifi_ = WifiStep::List;
        } else if (button != Button::Ok) {
            move_key(keyboard_, step);
        } else {
            const KeyResult result = press_key(keyboard_, keyboard_.key);
            if (result == KeyResult::Back) wifi_ = WifiStep::List;
            if (result == KeyResult::Join) {
                with_password_ = true;
                wifi_ = WifiStep::Joining;
                return Action::JoinWifi;
            }
        }
        return Action::None;
    case WifiStep::Joining:
        // The join goes on; its result is dropped once the screen is left.
        if (button == Button::LongOk) close_wifi();
        return Action::None;
    case WifiStep::Result:
        if (joined_) {
            if (button == Button::Ok || button == Button::LongOk) close_wifi();
            return Action::None;
        }
        if (button == Button::LongOk) {
            wifi_ = WifiStep::List;
        } else if (button != Button::Ok) {
            entry_ = wrap(entry_ + step, kFailedEntries);
        } else if (entry_ == kTryAgain) {
            wifi_ = WifiStep::Joining;
            return Action::JoinWifi;
        } else if (entry_ == kPassword) {
            keyboard_ = Keyboard{};
            wifi_ = WifiStep::Keys;
        } else {
            wifi_ = WifiStep::List;
            entry_ = 0;
        }
        return Action::None;
    case WifiStep::Off: break;
    }
    return Action::None;
}

Action Nav::agent_press(Button button, int step)
{
    if (button == Button::LongOk || (button == Button::Ok && agent_item_ == agent_entries_ - 1)) {
        agents_ = false;
        return Action::None;
    }
    if (button == Button::Ok) return Action::ChangeAgent;
    agent_item_ = wrap(agent_item_ + step, agent_entries_);
    return Action::None;
}

#if AHUD_SWITCHES
Action Nav::switch_press(Button button, int step)
{
    if (button == Button::LongOk || (button == Button::Ok && switch_item_ == kSwitchBack)) {
        debug_screen_ = false;
        return Action::None;
    }
    if (button == Button::Ok) return Action::ChangeSwitch;
    switch_item_ = wrap(switch_item_ + step, kSwitchEntries);
    return Action::None;
}
#endif

void Nav::on_wifi_scan(std::vector<Listed> heard)
{
    if (wifi_ == WifiStep::Off) return;
    heard_ = std::move(heard);
    scanning_ = false;
    entry_ = 0;
}

void Nav::on_wifi_join(bool joined)
{
    if (wifi_ != WifiStep::Joining) return;
    wifi_ = WifiStep::Result;
    joined_ = joined;
    entry_ = 0;
    if (joined) keyboard_ = Keyboard{};
}

void Nav::on_search_result(int found)
{
    if (!city_ || found <= 0) return;
    found_ = found;
    choice_ = 0;
    listing_ = true;
}

View Nav::view(const HudState &state) const
{
    View view{page_, takeover_ && state.any_needs_you(), setting_, tile_};
    view.city = page_ == Page::Settings && city_;
    view.typed = city_keys_.typed;
    view.listing = listing_;
    view.choice = choice_;
    if (page_ == Page::Settings) view.wifi = wifi_;
    view.heard = heard_;
    view.scanning = scanning_;
    view.entry = entry_;
    view.wifi_ssid = wifi_ssid_;
    view.with_password = with_password_;
    view.keyboard = city_ ? city_keys_ : keyboard_;
    view.joined = joined_;
    if (page_ == Page::Settings) view.armed = armed_;
    view.unplug = external_;
    view.debug_menu = debug_menu_;
    view.debug_screen = page_ == Page::Settings && debug_screen_;
    view.switch_item = switch_item_;
    view.agents = page_ == Page::Settings && agents_;
    view.agent_item = agent_item_;
    view.agent_entries = agent_entries_;
    if (page_ == Page::About) {
        view.debug = debug_;
        view.log = log_;
    }
    return view;
}

}  // namespace hud
