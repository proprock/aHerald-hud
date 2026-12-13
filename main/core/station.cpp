#include "station.h"

#include <algorithm>

namespace hud {

bool station_active(const Prefs &prefs, bool external) { return prefs.station && !external; }

bool minute_redraw(bool station, Page page) { return !station || page == Page::Clock; }

std::string station_label(const std::optional<WallTime> &fetched)
{
    return "WEATHER " + (fetched ? clock_lines(fetched).front() : std::string("--:--"));
}

int64_t room_every_ms(bool station) { return station ? 15 * 60'000 : 60'000; }

std::vector<std::string> waiting_lines(bool station)
{
    std::vector<std::string> lines = {"USB: set [hud] serial_port and connect the cable",
                                      "Wi-Fi: run aherald --hud-provision once over USB"};
    if (station) lines.push_back("WEATHER STATION on battery: aHerald is not asked");
    return lines;
}

RadioCall StationRadio::step(int64_t now_ms, bool wanted, bool connected)
{
    if (!wanted) {
        joining_since_.reset();
        return RadioCall::Off;
    }
    if (connected) return RadioCall::On;
    if (!joining_since_) joining_since_ = now_ms;
    if (now_ms - *joining_since_ >= kJoinLimitMs) {
        joining_since_.reset();
        return RadioCall::GiveUp;
    }
    return RadioCall::On;
}

bool station_sleep_due(const StationSleepInput &input)
{
    return input.station && input.page == Page::Weather && !input.covered && !input.forecast_wanted &&
           input.quiet_ms >= kStationQuietMs;
}

std::vector<uint8_t> encode_kept_forecast(const KeptForecast &) { return {}; }

std::optional<KeptForecast> decode_kept_forecast(const uint8_t *, size_t) { return std::nullopt; }

int64_t station_sleep_ms(std::optional<int64_t> due_in_ms)
{
    constexpr int64_t kMinute = 60'000;
    constexpr int64_t kHour = 60 * kMinute;
    if (!due_in_ms) return kHour;
    return std::min(std::max(*due_in_ms, kMinute), kHour);
}

}  // namespace hud
