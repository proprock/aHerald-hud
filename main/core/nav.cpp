#include "nav.h"

namespace hud {

namespace {

constexpr Page kRing[] = {Page::Agent, Page::Dashboard, Page::Sessions,
                          Page::Quota, Page::Clock,     Page::Weather};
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
    if (remembered_ == kHistory) {
        for (int i = 1; i < kHistory; ++i) history_[i - 1] = history_[i];
        --remembered_;
    }
    history_[remembered_++] = page_;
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
        if (button == Button::Ok) return Action::ChangeSetting;
        if (button == Button::LongOk) {
            move_to(Page::Home);
        } else if (settings > 0) {
            setting_ = wrap(setting_ + step, settings);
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

void Nav::back(const HudState &state)
{
    if (acknowledged(state)) return;
    if (remembered_ == 0) {
        move_to(Page::Home);
        remembered_ = 0;
        return;
    }
    const Page left = page_;
    page_ = history_[--remembered_];
    if (page_ == Page::Home) tile_ = tile_index(left);
    if (page_ == Page::Settings) setting_ = 0;
}

View Nav::view(const HudState &state) const
{
    return View{page_, takeover_ && state.any_needs_you(), setting_, tile_};
}

}  // namespace hud
