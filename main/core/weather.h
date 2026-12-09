#pragma once

// The Weather page (HUD-014): Open-Meteo's forecast and city search, read from their JSON replies,
// when to ask again, and what the page says. Pure. The device asks Open-Meteo itself over Wi-Fi,
// only once a city is chosen in Settings (docs/privacy.md).

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace hud {

// A reply larger than this is refused (Open-Meteo's are under 2 KiB for what is asked).
constexpr size_t kMaxWeatherReply = 4096;
// How many cities a search lists.
constexpr int kCitiesListed = 5;

struct City {
    std::string name;     // ASCII, upper case, at most 24 characters
    std::string region;   // the first-level region (admin1); may be empty
    std::string country;  // ISO 3166-1 alpha-2, e.g. "DE"; may be empty
    double latitude = 0;
    double longitude = 0;
};

struct WeatherDay {
    std::string date;  // "2026-12-03", the place's own date
    int code = -1;     // WMO weather code
    double high = 0;   // degrees Celsius
    double low = 0;
};

struct Weather {
    double temperature = 0;  // degrees Celsius
    int humidity = -1;       // percent; -1 when absent
    int code = -1;           // WMO weather code
    double wind = -1;        // km/h; -1 when absent
    std::vector<WeatherDay> days;  // today first
};

// The forecast reply, or nothing when it is too large, an error, not JSON, or has no current
// temperature and code. Daily arrays of unequal length are cut to the shortest.
std::optional<Weather> parse_weather(std::string_view json);
// The search reply: the cities found (none when nothing matched), or nothing when the reply is
// too large, an error or not JSON. Entries without coordinates are left out.
std::optional<std::vector<City>> parse_cities(std::string_view json);

// The chosen city as kept in NVS: "NAME|REGION|CC|latitude|longitude"; a stored text that is not
// one reads as no city.
std::string encode_city(const City &city);
std::optional<City> decode_city(std::string_view stored);

// The request URLs. `name` is what was typed (A-Z, digits, spaces).
std::string search_url(std::string_view name);
std::string forecast_url(const City &city);

// A word or two for a WMO code ("OVERCAST", "LIGHT RAIN"); "?" for one Open-Meteo does not list.
std::string weather_word(int code);

// When to ask for the forecast again: every 30 minutes once a city is chosen, after a failure
// 1 minute, doubling to 60; a new city is asked for at once.
class WeatherPoll {
public:
    static constexpr int64_t kInterval = 30 * 60 * 1000;
    static constexpr int64_t kFirstRetry = 60 * 1000;
    static constexpr int64_t kLastRetry = 60 * 60 * 1000;

    // Whether a request is due at `local_ms`; never without a city.
    bool due(bool city, int64_t local_ms) const;
    void on_city_changed();
    void on_success(int64_t local_ms);
    void on_failure(int64_t local_ms);
    // A swipe down (HUD-056): due at once, unless a forecast came within the last kFirstRetry.
    void on_refresh(int64_t local_ms);

private:
    std::optional<int64_t> next_;
    std::optional<int64_t> fetched_;  // the last success
    int64_t retry_ = kFirstRetry;
};

// The board's own room reading (SHT40).
struct Indoor {
    double temperature = 0;
    double humidity = 0;
};

// Where the last city search stands.
enum class SearchStatus { Idle, Searching, Found, Failed };

// What the device knows for the page.
struct WeatherState {
    SearchStatus search = SearchStatus::Idle;
    std::vector<City> found;     // the last search's cities
    std::string search_problem;  // why it failed
    std::optional<City> city;
    std::optional<Weather> weather;
    int64_t fetched_ms = 0;        // when `weather` arrived (local milliseconds)
    std::string problem;           // why the last request failed; empty when it did not
    std::optional<Indoor> indoor;
};

// The city picker's and the forecast's changes to the state (HUD-014, HUD-068); the device glue
// makes the requests and keeps the city in NVS.
// A search asked for: without Wi-Fi it fails at once; a busy worker turns it down.
enum class SearchStart { NoWifi, Busy, Started };
void on_search(WeatherState &state, SearchStart start);
// A city chosen from the last search: the city, or nothing for a choice out of range. Either way
// the search is over.
std::optional<City> choose_city(WeatherState &state, int choice);
// The city cleared, with its forecast.
void clear_city(WeatherState &state);
// A search's reply: its cities, or why it failed.
void on_search_reply(WeatherState &state, bool ok, const std::vector<City> &cities, const std::string &problem);
// A forecast's reply at `local_ms`: a failure keeps the forecast shown and says why.
void on_forecast(WeatherState &state, bool ok, const std::optional<Weather> &weather, const std::string &problem,
                 int64_t local_ms);

// After this long without a new forecast the page says how old it is.
constexpr int64_t kWeatherOldAfterMs = 3 * 60 * 60 * 1000;

// The page's lines below its title (tests check these; the page draws the temperature large).
// View 0: the city, the temperature ("6°C"), the word, today's high and low (a sun, "7°", a bullet, a moon, "1°"),
// the wind, the room ("ROOM 21.9°C 34%"), the age when old, the attribution. View 1: the city, one
// line per day ("TODAY OVERCAST 7°/1°", "FRI LIGHT RAIN 1°/-1°"), the room, the attribution. Without a
// city: what to do, the room.
// `wifi` is whether the device has Wi-Fi provisioned.
std::vector<std::string> weather_lines(const WeatherState &state, bool wifi, int64_t local_ms, int view);

// A temperature rounded to whole degrees with its unit: "6°C", "-1°C" (the degree sign is kDegree,
// the bullet kBullet, both from text.h).
std::string format_temperature(double celsius);

}  // namespace hud
