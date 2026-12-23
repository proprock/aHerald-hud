#include "station.h"

#include <algorithm>

#include "crc32.h"

namespace hud {

bool station_active(const Prefs &prefs, bool external) { return prefs.station && !external; }

bool minute_redraw(bool station, Page page) { return !station || page == Page::Clock; }

std::string station_label(const std::optional<WallTime> &fetched)
{
    return "WEATHER " + (fetched ? clock_lines(fetched).front() : std::string("--:--"));
}

std::string no_link_label(bool station, const std::string &problem)
{
    if (!station) return "NO LINK";
    return problem == kNoWifiProblem ? "NO WI-FI" : "";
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

namespace {

// "HWF1": the record's mark; then the fetch time, the air quality, the reply's length, the reply
// and a CRC-32 of all before it, little-endian.
constexpr uint32_t kKeptMagic = 0x31465748u;

void put(std::vector<uint8_t> &out, uint64_t value, int bytes)
{
    for (int i = 0; i < bytes; ++i) out.push_back(static_cast<uint8_t>(value >> (8 * i)));
}

uint64_t get(const uint8_t *data, int bytes)
{
    uint64_t value = 0;
    for (int i = 0; i < bytes; ++i) value |= static_cast<uint64_t>(data[i]) << (8 * i);
    return value;
}

}  // namespace

std::vector<uint8_t> encode_kept_forecast(const KeptForecast &kept)
{
    if (kept.json.size() > kMaxWeatherReply) return {};
    std::vector<uint8_t> out;
    out.reserve(20 + kept.json.size() + 4);
    put(out, kKeptMagic, 4);
    put(out, static_cast<uint64_t>(kept.fetched_utc), 8);
    put(out, static_cast<uint32_t>(kept.air), 4);
    put(out, kept.json.size(), 4);
    out.insert(out.end(), kept.json.begin(), kept.json.end());
    put(out, crc32(out.data(), out.size()), 4);
    return out;
}

std::optional<KeptForecast> decode_kept_forecast(const uint8_t *data, size_t size)
{
    if (data == nullptr || size < 24 || get(data, 4) != kKeptMagic) return std::nullopt;
    const size_t length = static_cast<size_t>(get(data + 16, 4));
    if (length > kMaxWeatherReply || 20 + length + 4 > size) return std::nullopt;
    if (get(data + 20 + length, 4) != crc32(data, 20 + length)) return std::nullopt;
    KeptForecast kept;
    kept.fetched_utc = static_cast<int64_t>(get(data + 4, 8));
    kept.air = static_cast<int32_t>(static_cast<uint32_t>(get(data + 12, 4)));
    kept.json.assign(reinterpret_cast<const char *>(data + 20), length);
    return kept;
}

int64_t station_sleep_ms(std::optional<int64_t> due_in_ms)
{
    constexpr int64_t kMinute = 60'000;
    constexpr int64_t kHour = 60 * kMinute;
    if (!due_in_ms) return kHour;
    return std::min(std::max(*due_in_ms, kMinute), kHour);
}

StationWake station_wake_of(std::string_view source)
{
    if (source == "timer") return StationWake::Timer;
    if (source == "up" || source == "down" || source == "ok" || source == "button") return StationWake::Button;
    return StationWake::Other;
}

void station_wake(WeatherPoll &poll, StationWake wake, bool station, int64_t local_ms)
{
    if (station && wake != StationWake::Other) poll.ask_now(local_ms);
}

void station_joined(WeatherPoll &poll, bool joined, bool station, int64_t local_ms)
{
    if (!joined || !station) return;
    poll.restore_failures(0);
    poll.on_refresh(local_ms);
}

void station_input(WeatherPoll &poll, bool station, int64_t quiet_ms, int64_t local_ms)
{
    if (station && poll.failures() > 0 && quiet_ms >= kStationQuietMs) poll.ask_now(local_ms);
}

}  // namespace hud
