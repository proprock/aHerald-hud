#pragma once

// Which link the HUD's data comes from. USB wins while its data is fresh; otherwise Wi-Fi is
// taken. Pure: local time is passed in as milliseconds since boot.

#include <algorithm>
#include <cstdint>

#include "render.h"

namespace hud {

// What a link delivered.
enum class Delivery {
    Snapshot,   // a snapshot frame or a `200` poll
    Heartbeat,  // a heartbeat frame
    Confirmed,  // a `204` poll: the snapshot shown is still current
    Refused,    // a `401` poll: the HUD token was refused
    Notice,     // anything else that is taken, such as a newer protocol version
};

class Links {
public:
    // Whether a delivery over `link` (Usb or WiFi) is to be taken. Wi-Fi is ignored while USB is
    // fresh; a heartbeat or a `204` counts only on the link the data came from. A taken refusal stops
    // polling; any other taken delivery records its link as the one shown in the status bar.
    bool take(Transport link, Delivery delivery, int64_t local_ms);
    // The stale_after of the last USB snapshot; USB stays fresh for half of it.
    void set_usb_stale_after(uint32_t seconds) { usb_stale_after_ = seconds; }
    // True while the last USB delivery is fresh: within half of stale_after.
    bool usb_fresh(int64_t local_ms) const;
    // Milliseconds until USB stops being fresh; 0 when it is not.
    int64_t usb_fresh_left_ms(int64_t local_ms) const;
    // The rev a Wi-Fi poll asks with: the shown snapshot's when it came over Wi-Fi, otherwise 0 for a
    // full snapshot, since each resident numbers its snapshots on its own (HUD-001).
    uint64_t poll_rev(uint64_t shown_rev) const { return data_ == Transport::WiFi ? shown_rev : 0; }
    // True once a refusal was taken: Wi-Fi stops polling until the device is provisioned again.
    bool polling_stopped() const { return refused_; }
    // The cable was pulled (HUD-069): USB is gone at once, not when its data stops being fresh, so
    // the status bar drops its icon and Wi-Fi may take over; the data stays shown and ages.
    void cable_out();
    // Whether the data shown came over USB; a pulled cable forgets it (HUD-073).
    bool usb_data() const { return data_ == Transport::Usb; }
    // The link shown in the status bar; None before anything was taken.
    Transport shown() const { return shown_; }

private:
    Transport shown_ = Transport::None;
    Transport data_ = Transport::None;  // the link the shown snapshot came over
    bool refused_ = false;
    int64_t usb_ms_ = -1;
    uint32_t usb_stale_after_ = 60;
};

// When the device says hello again (HUD-073, AH-372): after 60 s without a frame (three missed
// heartbeats), or on a heartbeat while the data shown did not come over USB, at most once every
// 20 s, since a hello sent before the host opened the port is lost.
bool hello_due(int64_t now_ms, int64_t last_frame_ms, int64_t last_hello_ms, bool heartbeat, bool usb_data);

// How long the Wi-Fi task sleeps before it looks again: its poll interval, or less, to poll as soon
// as USB stops being fresh.
int64_t next_poll_in_ms(int64_t usb_fresh_left_ms, int64_t interval_ms);

// How long to wait between polls: 15 s on the cable; on battery a minute, doubling after two
// `failed` polls in a row up to 5 minutes, so a host that is asleep or gone costs little (HUD-043).
int64_t poll_interval_ms(bool external, int failed);

// The polls in a row that aHerald did not answer, and the wait they make (HUD-043); a swipe down
// starts counting again (HUD-056).
class PollBackoff {
public:
    void on_poll(bool answered) { failed_ = answered ? 0 : std::min(failed_ + 1, 1000); }
    void on_refresh() { failed_ = 0; }
    int64_t interval_ms(bool external) const { return poll_interval_ms(external, failed_); }

private:
    int failed_ = 0;
};

// How long to wait before joining the network again after `failures` attempts in a row failed (0
// after the connection dropped): growing, so a missing access point is not asked over and over.
int64_t reconnect_delay_ms(int failures);

// How the joined radio sleeps between beacons (HUD-043): on the cable it listens to every one
// (quick answers to a poll), on battery to one in kListenBeacons, about once a second, since the
// device only polls and receives nothing unasked.
enum class WifiSleep { EveryBeacon, ListenInterval, Awake };
constexpr int kListenBeacons = 10;  // beacons of 102.4 ms: about a second
WifiSleep wifi_sleep(bool external);
// With the DEBUG screen's WI-FI SAVE (HUD-065): AUTO as above, MIN every beacon, NONE awake.
WifiSleep wifi_sleep(bool external, WifiSave save);

}  // namespace hud
