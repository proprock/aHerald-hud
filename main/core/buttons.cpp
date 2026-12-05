#include "buttons.h"

namespace hud {

namespace {

constexpr int kClickShortMs = 20;
constexpr int kClickLongMs = 70;

}  // namespace

Click click_for(const Prefs &prefs, Button button)
{
    if (!prefs.click) return Click::None;
    return button == Button::LongOk ? Click::Long : Click::Short;
}

Click click_for(const Prefs &prefs, GestureKind gesture)
{
    if (!prefs.click || gesture == GestureKind::None) return Click::None;
    return Click::Short;
}

int click_ms(Click click)
{
    switch (click) {
    case Click::Short: return kClickShortMs;
    case Click::Long: return kClickLongMs;
    case Click::None: break;
    }
    return 0;
}

Tone wait_tone(Volume)
{
    return {};
}

Tone click_tone(Click)
{
    return {};
}

}  // namespace hud
