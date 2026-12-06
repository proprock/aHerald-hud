#include "hud_state.h"

#include <algorithm>

namespace hud {

bool covers(const Session &session)
{
    return session.state == State::NeedsYou && !session.dismissed;
}

bool HudState::on_snapshot(Snapshot snapshot, int64_t local_ms)
{
    // A wait dismissed in aHerald (HUD-033) is not one to take the screen over for.
    bool rose = false;
    for (const Session &session : snapshot.sessions) {
        if (!covers(session)) continue;
        const bool before = snapshot_ &&
            std::any_of(snapshot_->sessions.begin(), snapshot_->sessions.end(),
                        [&](const Session &old) { return old.id == session.id && covers(old); });
        rose = rose || !before;
    }
    burn_.feed(snapshot);
    host_now_ = snapshot.now;
    host_now_at_ms_ = local_ms;
    confirmed_ms_ = local_ms;
    problem_ = Problem::None;
    snapshot_ = std::move(snapshot);
    return rose;
}

void HudState::on_heartbeat(int64_t host_now, int64_t local_ms)
{
    if (!snapshot_) return;
    burn_.seen(host_now);
    host_now_ = host_now;
    host_now_at_ms_ = local_ms;
    confirmed_ms_ = local_ms;
}

void HudState::on_confirmed(int64_t local_ms)
{
    if (!snapshot_) return;
    on_heartbeat(host_now(local_ms), local_ms);
}

Freshness HudState::freshness(int64_t local_ms) const
{
    if (!snapshot_) return Freshness::None;
    const int64_t limit = static_cast<int64_t>(snapshot_->stale_after) * 1000;
    return local_ms - confirmed_ms_ > limit ? Freshness::Stale : Freshness::Fresh;
}

int64_t HudState::host_now(int64_t local_ms) const
{
    return host_now_ + std::max<int64_t>(0, local_ms - host_now_at_ms_) / 1000;
}

bool HudState::any_needs_you() const
{
    return snapshot_ && std::any_of(snapshot_->sessions.begin(), snapshot_->sessions.end(),
                                    [](const Session &s) { return covers(s); });
}

}  // namespace hud
