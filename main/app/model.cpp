#include "model.h"

#include "app_event.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "links.h"

namespace app {

namespace {

SemaphoreHandle_t s_lock = nullptr;
hud::HudState s_state;
hud::Links s_links;
bool s_cue = false;
bool s_station = false;  // the weather station mode: Wi-Fi's data is dropped (HUD-087)

struct Lock {
    Lock() { xSemaphoreTake(s_lock, portMAX_DELAY); }
    ~Lock() { xSemaphoreGive(s_lock); }
};

hud::Transport link(Source source)
{
    return source == Source::Usb ? hud::Transport::Usb : hud::Transport::WiFi;
}

hud::Delivery delivery(hud::Kind kind)
{
    switch (kind) {
    case hud::Kind::Snapshot:
        return hud::Delivery::Snapshot;
    case hud::Kind::Heartbeat:
        return hud::Delivery::Heartbeat;
    default:
        return hud::Delivery::Notice;
    }
}

}  // namespace

int64_t now_ms() { return esp_timer_get_time() / 1000; }

void model_init()
{
    if (s_lock == nullptr) s_lock = xSemaphoreCreateMutex();
}

void model_apply(const hud::Message &message, Source source)
{
    const int64_t now = now_ms();
    {
        Lock lock;
        if (s_station && source == Source::WiFi) return;
        switch (message.kind) {
        case hud::Kind::Snapshot:
        case hud::Kind::Heartbeat:
        case hud::Kind::UnknownVersion:
            break;
        default:
            return;
        }
        if (!s_links.take(link(source), delivery(message.kind), now)) return;
        switch (message.kind) {
        case hud::Kind::Snapshot:
            s_cue = s_state.on_snapshot(message.snapshot, now) || s_cue;
            if (source == Source::Usb) s_links.set_usb_stale_after(message.snapshot.stale_after);
            break;
        case hud::Kind::Heartbeat:
            s_state.on_heartbeat(message.heartbeat_now, now);
            break;
        default:
            s_state.set_problem(hud::Problem::UpdateFirmware);
            break;
        }
    }
    app_event_post(AppEvent::DataChanged);
}

void model_confirm(Source source, uint64_t asked_rev)
{
    {
        Lock lock;
        const int64_t now = now_ms();
        // The snapshot changed while the poll was out: the next poll asks again.
        if (asked_rev == 0 || asked_rev != s_state.rev()) return;
        if (!s_links.take(link(source), hud::Delivery::Confirmed, now)) return;
        s_state.on_confirmed(now);
    }
    app_event_post(AppEvent::DataChanged);
}

void model_refused(Source source)
{
    {
        Lock lock;
        if (s_station && source == Source::WiFi) return;
        if (!s_links.take(link(source), hud::Delivery::Refused, now_ms())) return;
        s_state.set_problem(hud::Problem::Reprovision);
    }
    app_event_post(AppEvent::DataChanged);
}

int64_t model_usb_fresh_left_ms()
{
    Lock lock;
    return s_links.usb_fresh_left_ms(now_ms());
}

void model_cable_out()
{
    Lock lock;
    s_links.cable_out();
}

void model_station(bool on)
{
    Lock lock;
    s_station = on;
    if (!on) return;
    s_state = hud::HudState{};
    s_cue = false;
}

bool model_usb_data()
{
    Lock lock;
    return s_links.usb_data();
}

uint64_t model_poll_rev()
{
    Lock lock;
    return s_links.poll_rev(s_state.rev());
}

bool model_polling_stopped()
{
    Lock lock;
    return s_links.polling_stopped();
}

bool model_take_cue()
{
    Lock lock;
    const bool cue = s_cue;
    s_cue = false;
    return cue;
}

void model_read(const std::function<void(const hud::HudState &, hud::Transport)> &reader)
{
    Lock lock;
    reader(s_state, s_links.shown());
}

}  // namespace app
