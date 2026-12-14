#pragma once

// The wall clock for the Clock page (HUD-013): calendar arithmetic, where the time comes from (the
// host's `now`, else the board's RTC as read at boot) and the lines the page shows. Pure.

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "hud_state.h"

namespace hud {

struct CivilTime {
    int year = 1970;
    int month = 1;  // 1-12
    int day = 1;    // 1-31
    int hour = 0;
    int minute = 0;
    int second = 0;
    int weekday = 3;  // 0 is Monday
};

// UTC seconds to the calendar, and back (weekday is ignored on the way back).
CivilTime civil_time(int64_t seconds);
int64_t unix_seconds(const CivilTime &time);

// The offsets in use on Earth, in minutes: UTC-12:00 to UTC+14:00.
constexpr int kMinUtcOffset = -12 * 60;
constexpr int kMaxUtcOffset = 14 * 60;
bool valid_utc_offset(int64_t minutes);

// A time kept on the device: UTC seconds at a moment of the local millisecond counter.
class Clock {
public:
    void set(int64_t utc_seconds, int64_t local_ms);
    std::optional<int64_t> utc(int64_t local_ms) const;

private:
    std::optional<int64_t> base_;
    int64_t base_ms_ = 0;
};

struct WallTime {
    int64_t utc = 0;
    std::optional<int> offset;  // minutes; absent: shown as UTC
};

// The time to show: the host's clock while there is a snapshot, else `kept` (the RTC); the offset
// from the snapshot, else `stored` (the last one received, kept in NVS).
std::optional<WallTime> wall_time(const HudState &state, const Clock &kept, std::optional<int> stored,
                                  int64_t local_ms);

// The Clock page's lines: the time and the date ("14:05", "TUE 2 DEC 2025"), in the zone of the
// offset but without naming it (HUD-021); "--:--" and "NO TIME YET" without any.
std::vector<std::string> clock_lines(const std::optional<WallTime> &time);

// The Clock page's views, in OK's order (HUD-022); the Dashboard's clock block draws the face the
// page last chose.
constexpr int kDigitalView = 0;
constexpr int kAnalogView = 1;
constexpr int kResetsView = 2;

// The local calendar time of `time`; none without one.
std::optional<CivilTime> local_time(const std::optional<WallTime> &time);

// An HTTP `Date` header (IMF-fixdate, "Sun, 06 Nov 1994 08:49:37 GMT") as UTC seconds; nothing
// for any other form (HUD-088).
std::optional<int64_t> parse_http_date(std::string_view value);

// Milliseconds from `utc_seconds` to the next whole minute.
int64_t ms_to_next_minute(int64_t utc_seconds);

// What keeping the device's clock in step with the host's asks (HUD-013, HUD-068): set the clock
// and the RTC when the kept time is unknown or off by more than two seconds; save the UTC offset
// when it changed. Nothing without the host's time (no snapshot yet).
struct ClockSync {
    bool set_rtc = false;
    bool save_offset = false;
};
ClockSync clock_sync(std::optional<int64_t> kept, std::optional<int64_t> host, std::optional<int> offset,
                     std::optional<int> saved_offset);

}  // namespace hud
