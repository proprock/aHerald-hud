#pragma once

// What the device knows: the last snapshot, when it arrived, and whether it is still fresh.
// Pure: local time is passed in as milliseconds since boot.

#include <cstdint>
#include <optional>

#include "burn.h"
#include "message.h"

namespace hud {

enum class Freshness { None, Fresh, Stale };
enum class Problem { None, UpdateFirmware, Reprovision };

// Whether a session's wait is one to take the screen over for: it needs you and its card was not
// closed in aHerald (HUD-033).
bool covers(const Session &session);

class HudState {
public:
    // Takes a snapshot; returns true when a session now needs you that did not before.
    bool on_snapshot(Snapshot snapshot, int64_t local_ms);
    // A heartbeat (or a `204` poll) confirms the snapshot; `host_now` is the host's clock.
    void on_heartbeat(int64_t host_now, int64_t local_ms);
    void on_confirmed(int64_t local_ms);
    void set_problem(Problem problem) { problem_ = problem; }

    Freshness freshness(int64_t local_ms) const;
    // The host's clock now: its last report plus the time passed here.
    int64_t host_now(int64_t local_ms) const;
    const Snapshot *snapshot() const { return snapshot_ ? &*snapshot_ : nullptr; }
    uint64_t rev() const { return snapshot_ ? snapshot_->rev : 0; }
    // Whether a session waits for you and was not dismissed in aHerald (HUD-033).
    bool any_needs_you() const;
    Problem problem() const { return problem_; }
    // The quota's samples since the start (HUD-054).
    const BurnLog &burn() const { return burn_; }
    // Milliseconds since the last snapshot or heartbeat; 0 before any.
    int64_t silent_ms(int64_t local_ms) const { return snapshot_ ? local_ms - confirmed_ms_ : 0; }

private:
    std::optional<Snapshot> snapshot_;
    int64_t host_now_ = 0;
    int64_t host_now_at_ms_ = 0;
    int64_t confirmed_ms_ = 0;
    Problem problem_ = Problem::None;
    BurnLog burn_;
};

}  // namespace hud
