#include "links.h"

#include <algorithm>

namespace hud {

namespace {

// USB stays the link for half of stale_after: the host's heartbeat comes every 20 s, so by then at
// least one was missed, and a Wi-Fi poll still confirms the data before it goes stale (AH-342).
int64_t usb_window_ms(uint32_t stale_after) { return static_cast<int64_t>(stale_after) * 500; }

}  // namespace

bool Links::usb_fresh(int64_t local_ms) const
{
    return usb_ms_ >= 0 && local_ms - usb_ms_ <= usb_window_ms(usb_stale_after_);
}

int64_t Links::usb_fresh_left_ms(int64_t local_ms) const
{
    if (!usb_fresh(local_ms)) return 0;
    return usb_ms_ + usb_window_ms(usb_stale_after_) - local_ms;
}

int64_t next_poll_in_ms(int64_t usb_fresh_left_ms, int64_t interval_ms)
{
    // One millisecond past the window, so USB is no longer fresh when the task wakes.
    if (usb_fresh_left_ms <= 0) return interval_ms;
    return std::min(interval_ms, usb_fresh_left_ms + 1);
}

bool Links::take(Transport link, Delivery delivery, int64_t local_ms)
{
    if (link == Transport::WiFi && usb_fresh(local_ms)) return false;
    if (delivery == Delivery::Heartbeat && shown_ != Transport::None && shown_ != link) {
        return false;
    }
    // A `204` confirms only a snapshot of its own host (HUD-001).
    if (delivery == Delivery::Confirmed && data_ != link) return false;
    if (delivery == Delivery::Refused) {
        refused_ = true;
        return true;
    }
    if (link == Transport::Usb && delivery != Delivery::Confirmed) usb_ms_ = local_ms;
    if (delivery == Delivery::Snapshot) data_ = link;
    shown_ = link;
    return true;
}

void Links::cable_out()
{
    usb_ms_ = -1;
    if (data_ == Transport::Usb) data_ = Transport::None;
    if (shown_ == Transport::Usb) shown_ = Transport::None;
}

bool hello_due(int64_t now_ms, int64_t last_frame_ms, int64_t last_hello_ms, bool external, bool usb_data)
{
    constexpr int64_t kSilentMs = 60'000;  // three missed 20-second heartbeats
    constexpr int64_t kCableMs = 1'000;    // on the cable, until the data comes over it
    if (now_ms - last_frame_ms > kSilentMs && now_ms - last_hello_ms > kSilentMs) return true;
    return external && !usb_data && now_ms - last_hello_ms >= kCableMs;
}

int64_t poll_interval_ms(bool external, int failed)
{
    constexpr int64_t kCableMs = 15'000;
    constexpr int64_t kBatteryMs = 60'000;
    constexpr int64_t kLongestMs = 300'000;
    constexpr int kForgiven = 2;  // a missed poll or two is the network's, not the host's
    if (external) return kCableMs;
    const int doublings = std::clamp(failed - kForgiven, 0, 3);
    return std::min(kLongestMs, kBatteryMs << doublings);
}

int64_t reconnect_delay_ms(int failures)
{
    constexpr int64_t kFirstMs = 1'000;
    constexpr int64_t kLongestMs = 60'000;
    const int doublings = std::clamp(failures, 0, 6);
    return std::min(kLongestMs, kFirstMs << doublings);
}

WifiSleep wifi_sleep(bool external)
{
    return external ? WifiSleep::EveryBeacon : WifiSleep::ListenInterval;
}

WifiSleep wifi_sleep(bool external, WifiSave save)
{
    switch (save) {
    case WifiSave::Min: return WifiSleep::EveryBeacon;
    case WifiSave::None: return WifiSleep::Awake;
    case WifiSave::Auto: break;
    }
    return wifi_sleep(external);
}

}  // namespace hud
