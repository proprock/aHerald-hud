#pragma once

// The weather station mode (HUD-087): on battery the device asks aHerald nothing and starts the
// radio only to fetch the forecast, once an hour. Pure: the device glue reports what it sees.

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "clock.h"
#include "pages.h"
#include "prefs.h"

namespace hud {

// Whether the mode is active: chosen on Settings and running from the battery.
bool station_active(const Prefs &prefs, bool external);

// Whether a new minute redraws the page: always outside the mode; in it only on Clock, since the
// status bar shows the forecast's time instead of the current one.
bool minute_redraw(bool station, Page page);

// The status bar's middle in the mode: "WEATHER HH:MM", the forecast's time, "WEATHER --:--"
// before one.
std::string station_label(const std::optional<WallTime> &fetched);

// How often the room is read: each minute, in the mode every 15 minutes.
int64_t room_every_ms(bool station);

// The lines under WAITING FOR AHERALD; in the mode a line says aHerald is not asked.
std::vector<std::string> waiting_lines(bool station);

// When the radio runs in the mode: only while a forecast is due or asked. When joining takes
// longer than kJoinLimitMs, the forecast counts as failed (WeatherPoll::on_failure) so that a
// missing network does not keep the radio up.
enum class RadioCall { Off, On, GiveUp };
class StationRadio {
public:
    static constexpr int64_t kJoinLimitMs = 90'000;
    // Called on every pass of the display loop while the mode is active; `wanted`: a forecast is
    // due or asked.
    RadioCall step(int64_t now_ms, bool wanted, bool connected);

private:
    std::optional<int64_t> joining_since_;
};

}  // namespace hud
