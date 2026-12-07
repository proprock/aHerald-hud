#include "buttons.h"

#include <cstdlib>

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

bool held(Point from, Point now, int64_t held_ms)
{
    return held_ms >= kLongPressMs && std::abs(now.x - from.x) <= kTapRadius && std::abs(now.y - from.y) <= kTapRadius;
}

Click click_for(const Prefs &prefs, GestureKind gesture)
{
    if (!prefs.click || gesture == GestureKind::None) return Click::None;
    return gesture == GestureKind::Hold ? Click::Long : Click::Short;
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

// The buzzer's loudest frequency and the duties of the volume's steps, chosen by the owner by ear
// on the Sticky (2026-12-05, HUD-047); half duty drives a piezo hardest.
constexpr int kResonanceHz = 3600;
constexpr int kWaitMs = 60;
constexpr int kWaitDutyLow = 32;
constexpr int kWaitDutyMid = 96;
constexpr int kWaitDutyHigh = 512;
// A click sits well below the resonance and at a small duty: a soft tick, like a taptic tap.
constexpr int kClickHz = 1500;
constexpr int kClickDuty = 16;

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

Tone setting_tone(const Prefs &after, int item)
{
    if (item == kSoundItem) return wait_tone(after.sound);
    if (item == kClickItem && after.click) return click_tone(Click::Short);
    return {};
}

}  // namespace hud
