#include "model.h"

#include "app_event.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

namespace app {

namespace {

SemaphoreHandle_t s_lock = nullptr;
hud::HudState s_state;
Source s_source = Source::Usb;
bool s_have_source = false;
int64_t s_usb_ms = -1;
uint32_t s_usb_stale_after = 60;
bool s_cue = false;

struct Lock {
    Lock() { xSemaphoreTake(s_lock, portMAX_DELAY); }
    ~Lock() { xSemaphoreGive(s_lock); }
};

bool usb_fresh_locked(int64_t now)
{
    return s_usb_ms >= 0 && now - s_usb_ms <= static_cast<int64_t>(s_usb_stale_after) * 1000;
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
        if (source == Source::WiFi && usb_fresh_locked(now)) return;
        switch (message.kind) {
        case hud::Kind::Snapshot:
            s_cue = s_state.on_snapshot(message.snapshot, now) || s_cue;
            if (source == Source::Usb) s_usb_stale_after = message.snapshot.stale_after;
            break;
        case hud::Kind::Heartbeat:
            if (s_have_source && s_source != source) return;
            s_state.on_heartbeat(message.heartbeat_now, now);
            break;
        case hud::Kind::UnknownVersion:
            s_state.set_problem(hud::Problem::UpdateFirmware);
            break;
        default:
            return;
        }
        if (source == Source::Usb) s_usb_ms = now;
        s_source = source;
        s_have_source = true;
    }
    app_event_post(AppEvent::DataChanged);
}

void model_confirm(Source source)
{
    {
        Lock lock;
        if (source == Source::WiFi && usb_fresh_locked(now_ms())) return;
        s_state.on_confirmed(now_ms());
    }
    app_event_post(AppEvent::DataChanged);
}

void model_problem(hud::Problem problem)
{
    {
        Lock lock;
        s_state.set_problem(problem);
    }
    app_event_post(AppEvent::DataChanged);
}

bool model_usb_fresh()
{
    Lock lock;
    return usb_fresh_locked(now_ms());
}

uint64_t model_rev()
{
    Lock lock;
    return s_state.rev();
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
    const hud::Transport transport = !s_have_source ? hud::Transport::None
                                     : s_source == Source::Usb ? hud::Transport::Usb
                                                               : hud::Transport::WiFi;
    reader(s_state, transport);
}

}  // namespace app
