#include "links.h"

namespace hud {

bool Links::usb_fresh(int64_t local_ms) const
{
    return usb_ms_ >= 0 && local_ms - usb_ms_ <= static_cast<int64_t>(usb_stale_after_) * 1000;
}

int64_t Links::usb_fresh_left_ms(int64_t local_ms) const
{
    if (!usb_fresh(local_ms)) return 0;
    return usb_ms_ + static_cast<int64_t>(usb_stale_after_) * 1000 - local_ms;
}

int64_t next_poll_in_ms(int64_t, int64_t interval_ms) { return interval_ms; }

bool Links::take(Transport link, Delivery delivery, int64_t local_ms)
{
    if (link == Transport::WiFi && usb_fresh(local_ms)) return false;
    if (delivery == Delivery::Heartbeat && shown_ != Transport::None && shown_ != link) {
        return false;
    }
    // A `204` confirms the data shown, which therefore now comes over this link (AH-341).
    if (link == Transport::Usb && delivery != Delivery::Confirmed) usb_ms_ = local_ms;
    shown_ = link;
    return true;
}

}  // namespace hud
