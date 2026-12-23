#pragma once

// The weather station mode (HUD-087): on battery the device asks aHerald nothing and starts the
// radio only to fetch the forecast, once an hour. Pure: the device glue reports what it sees.

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "clock.h"
#include "pages.h"
#include "prefs.h"
#include "weather.h"

namespace hud {

// Whether the mode is active: chosen on Settings and running from the battery.
bool station_active(const Prefs &prefs, bool external);

// Whether a new minute redraws the page: always outside the mode; in it only on Clock, since the
// status bar shows the forecast's time instead of the current one.
bool minute_redraw(bool station, Page page);

// The status bar's middle in the mode: "WEATHER HH:MM", the forecast's time, "WEATHER --:--"
// before one.
std::string station_label(const std::optional<WallTime> &fetched);

// What stands for the link while none is live (HUD-092): NO LINK; in the mode, which never asks
// aHerald, nothing, or NO WI-FI once the last forecast's try found no network. `problem` is the
// last request's.
std::string no_link_label(bool station, const std::string &problem);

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

// Deep sleep on the Weather page in the mode (HUD-089): when nothing is fetched, no screen covers
// the page and nobody touched the device for kStationQuietMs; a timer wakes it for the next
// forecast. Other pages sleep lightly.
constexpr int64_t kStationQuietMs = 60'000;
struct StationSleepInput {
    bool station = false;          // the mode is active
    Page page = Page::Home;        // the page shown
    bool covered = false;          // a wait, the Wi-Fi screen or the city picker covers it
    bool forecast_wanted = false;  // a forecast is due or asked: the radio runs
    int64_t quiet_ms = 0;          // since the last button or touch
};
bool station_sleep_due(const StationSleepInput &input);
// The forecast kept in RTC memory through the deep sleep (HUD-089), so a wake shows it and a failed
// fetch after a wake keeps it: the reply as it came, its air quality and when it came (UTC).
struct KeptForecast {
    int64_t fetched_utc = 0;
    int air = -1;
    std::string json;
};
constexpr size_t kKeptForecastBytes = 20 + kMaxWeatherReply + 4;
// At most kKeptForecastBytes; empty for a reply longer than kMaxWeatherReply.
std::vector<uint8_t> encode_kept_forecast(const KeptForecast &kept);
// Nothing for bytes encode_kept_forecast() did not make (RTC memory after a power cycle).
std::optional<KeptForecast> decode_kept_forecast(const uint8_t *data, size_t size);

// How long to sleep: until the next forecast is due, at least a minute and at most an hour; an hour
// when nothing is due.
int64_t station_sleep_ms(std::optional<int64_t> due_in_ms);

// What woke the device from the weather station's deep sleep (HUD-090), from
// app::deep_sleep_wake_source()'s words: "timer"; "up", "down", "ok" or "button"; anything else.
enum class StationWake { Other, Timer, Button };
StationWake station_wake_of(std::string_view source);
// After such a wake in the mode the forecast is asked at once: the timer was set for it (it may
// fire a few seconds early), and a button means someone wants it fresh; the failures in a row and
// their retry stay. Nothing outside the mode or after another wake.
void station_wake(WeatherPoll &poll, StationWake wake, bool station, int64_t local_ms);
// A join asked for on the Wi-Fi screen ended (HUD-092): one that took, in the mode, asks for the
// forecast at once, unless one just came, rather than after the retry that failures without a
// network left (up to an hour); the radio rests again after it.
void station_joined(WeatherPoll &poll, bool joined, bool station, int64_t local_ms);
// A button or a touch while awake, `quiet_ms` after the last one (HUD-092): in the mode, the first
// after kStationQuietMs asks for the forecast at once when the last try failed, since the device may
// have been carried to a known network; the failures and their retry stay. One try for each time
// someone picks it up, so the radio still rests.
void station_input(WeatherPoll &poll, bool station, int64_t quiet_ms, int64_t local_ms);

}  // namespace hud
