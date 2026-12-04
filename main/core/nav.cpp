#include "nav.h"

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
    if (page == Page::Home) tile_ = tile_index(page_);
    if (page == Page::Settings) setting_ = 0;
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
    case Page::About:  // one view, nothing to change (HUD-023)
        if (button == Button::LongOk) move_to(Page::Home);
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
        if (!listing_ && tile >= 0 && tile < kCityKeyCount) {
            key_ = tile;
            return city_press(Button::Ok, 0);
        }
        return Action::None;
    }
    if (page_ != Page::Home) return press(Button::Ok, state, settings);
    if (acknowledged(state)) return Action::None;
    if (tile >= 0 && tile < kTileCount) {
        tile_ = tile;
        move_to(kTiles[tile]);
    }
    return Action::None;
}

void Nav::go_home(const HudState &state)
{
    if (acknowledged(state)) return;
    move_to(Page::Home);
}

void Nav::show(Page page)
{
    takeover_ = false;
    move_to(page);
}

void Nav::open_city()
{
    city_ = true;
    typed_.clear();
    key_ = 0;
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
        key_ = wrap(key_ + step, kCityKeyCount);
        return Action::None;
    }
    if (key_ < kSpaceKey) {
        if (typed_.size() < kMaxTyped) typed_ += static_cast<char>('A' + key_);
    } else if (key_ == kSpaceKey) {
        if (typed_.size() < kMaxTyped && !typed_.empty() && typed_.back() != ' ') typed_ += ' ';
    } else if (key_ == kDeleteKey) {
        if (!typed_.empty()) typed_.pop_back();
    } else if (key_ == kSearchKey) {
        // Open-Meteo matches a name of two letters only exactly, and one not at all.
        if (typed_.size() >= kMinTyped) return Action::SearchCity;
    } else if (key_ == kClearKey) {
        city_ = false;
        return Action::ClearCity;
    } else {
        city_ = false;
    }
    return Action::None;
}

Action Nav::wifi_press(Button, int) { return Action::None; }
Action Nav::pick_network() { return Action::None; }
void Nav::on_wifi_scan(std::vector<Listed>) {}
void Nav::on_wifi_join(bool) {}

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
    view.typed = typed_;
    view.key = key_;
    view.listing = listing_;
    view.choice = choice_;
    return view;
}

}  // namespace hud
