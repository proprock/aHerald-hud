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

Action Nav::press(Button button, const HudState &state, int settings)
{
    if (takeover_) {
        takeover_ = false;
        // A wait that ended before the press no longer covers anything to acknowledge.
        if (state.any_needs_you()) return Action::None;
    }
    const int step = button == Button::Down ? 1 : -1;
    switch (page_) {
    case Page::Home:
        if (button == Button::Ok) {
            page_ = kTiles[tile_];
            setting_ = 0;
        } else if (button != Button::LongOk) {
            tile_ = wrap(tile_ + step, kTileCount);
        }
        return Action::None;
    case Page::Settings:
        if (button == Button::Ok) return Action::ChangeSetting;
        if (button == Button::LongOk) {
            tile_ = tile_index(page_);
            page_ = Page::Home;
        } else if (settings > 0) {
            setting_ = wrap(setting_ + step, settings);
        }
        return Action::None;
    default:
        if (button == Button::Ok) return Action::ChangeView;
        if (button == Button::LongOk) {
            tile_ = tile_index(page_);
            page_ = Page::Home;
        } else {
            page_ = kRing[wrap(ring_index(page_) + step, kRingSize)];
        }
        return Action::None;
    }
}

Action Nav::tap(int, const HudState &, int) { return Action::None; }

void Nav::go_home(const HudState &) {}

void Nav::back(const HudState &) {}

View Nav::view(const HudState &state) const
{
    return View{page_, takeover_ && state.any_needs_you(), setting_, tile_};
}

}  // namespace hud
