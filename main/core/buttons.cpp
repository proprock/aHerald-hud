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

// The buzzer's loudest frequency and the duties of the volume's steps are set by ear on the panel
// (HUD-047); half duty drives a piezo hardest.
constexpr int kResonanceHz = 2400;
constexpr int kWaitMs = 60;
constexpr int kWaitDutyLow = 48;
constexpr int kWaitDutyMid = 160;
constexpr int kWaitDutyHigh = 512;
// A click sits well below the resonance and at a small duty: a soft tick, like a taptic tap.
constexpr int kClickHz = 1000;
constexpr int kClickDuty = 24;

Tone wait_tone(Volume volume)
{
    int duty = kWaitDutyHigh;
    switch (volume) {
    case Volume::Off: return {};
    case Volume::Low: duty = kWaitDutyLow; break;
    case Volume::Mid: duty = kWaitDutyMid; break;
    case Volume::High: break;
    }
    return {kResonanceHz, duty, kWaitMs};
}

Tone click_tone(Click click)
{
    const int ms = click_ms(click);
    if (ms == 0) return {};
    return {kClickHz, kClickDuty, ms};
}

}  // namespace hud
