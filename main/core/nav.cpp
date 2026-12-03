#include "nav.h"

namespace hud {

namespace {

constexpr int kPages = 5;

Page step(Page page, int by)
{
    return static_cast<Page>((static_cast<int>(page) + by + kPages) % kPages);
}

}  // namespace

Action Nav::press(Button button, const HudState &state, int settings)
{
    if (takeover_) {
        takeover_ = false;
        // A wait that ended before the press no longer covers anything to acknowledge.
        if (state.any_needs_you()) return Action::None;
    }
    if (button == Button::LongOk) {
        page_ = Page::Agent;
        setting_ = 0;
        return Action::None;
    }
    if (page_ == Page::Settings) {
        if (button == Button::Ok) return Action::ChangeSetting;
        if (settings > 0) {
            setting_ = (setting_ + (button == Button::Down ? 1 : -1) + settings) % settings;
        }
        return Action::None;
    }
    if (button == Button::Ok) return Action::FullRefresh;
    page_ = step(page_, button == Button::Down ? 1 : -1);
    setting_ = 0;
    return Action::None;
}

View Nav::view(const HudState &state) const
{
    return View{page_, takeover_ && state.any_needs_you(), setting_};
}

}  // namespace hud
