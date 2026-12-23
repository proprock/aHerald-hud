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

// A field missing from the reply is -1 (an empty text) and its part of the page is left out.
struct WeatherDay {
    std::string date;  // "2026-12-03", the place's own date
    int code = -1;     // WMO weather code
    double high = 0;   // degrees Celsius
    double low = 0;
    std::optional<double> feels_high;  // the day's highest apparent temperature (HUD-077)
    std::string sunrise;               // "07:33", the place's own time
    std::string sunset;
    int daylight = -1;          // seconds from sunrise to sunset
    double uv = -1;             // the day's highest UV index
    double precipitation = -1;  // the day's sum, mm of water
    double snowfall = -1;       // the day's snow, cm
    int chance = -1;            // the day's highest chance of precipitation, percent
};

struct Weather {
    double temperature = 0;  // degrees Celsius
    int humidity = -1;       // percent; -1 when absent
    int code = -1;           // WMO weather code
    double wind = -1;        // km/h; -1 when absent
    double pressure = -1;    // hPa at sea level (HUD-077)
    double visibility = -1;  // metres
    int air = -1;            // the current European AQI from the air quality request (HUD-079)
    std::optional<int> utc_offset;  // the city's offset from UTC in minutes, when valid (HUD-088)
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
// The air quality request that follows the forecast's (HUD-079).
std::string air_quality_url(const City &city);
// The current European AQI from that reply, or nothing when it is too large, an error, not JSON or
// has no number.
std::optional<int> parse_air_quality(std::string_view json);

// A word or two for a WMO code ("OVERCAST", "LIGHT RAIN"); "?" for one Open-Meteo does not list.
std::string weather_word(int code);

// When to ask for the forecast again: every 30 minutes once a city is chosen, after a failure
// 1 minute, doubling to 60; a new city is asked for at once.
class WeatherPoll {
public:
    static constexpr int64_t kInterval = 30 * 60 * 1000;
    static constexpr int64_t kFirstRetry = 60 * 1000;
    static constexpr int64_t kLastRetry = 60 * 60 * 1000;
    static constexpr int64_t kStationInterval = 60 * 60 * 1000;
    static constexpr int64_t kStationRetry = 15 * 60 * 1000;

    // Whether a request is due at `local_ms`; never without a city.
    bool due(bool city, int64_t local_ms) const;
    void on_city_changed();
    // In the weather station mode (HUD-087) every hour; a failure retried after kStationRetry,
    // doubling to kLastRetry.
    void on_success(int64_t local_ms, bool station = false);
    void on_failure(int64_t local_ms, bool station = false);
    // A swipe down (HUD-056): due at once, unless a forecast came within the last kFirstRetry.
    void on_refresh(int64_t local_ms);
    // Due at `local_ms`, the retries and failures left as they are: the weather station's wake
    // (HUD-090).
    void ask_now(int64_t local_ms) { next_ = local_ms; }
    // Milliseconds until the next request is due; none without one scheduled (HUD-089).
    std::optional<int64_t> due_in(int64_t local_ms) const;
    // Failures in a row since the last success, and after a wake from the weather station's deep
    // sleep the count it kept, so the next failure waits as it would have (HUD-089).
    int failures() const { return failures_; }
    void restore_failures(int failures);

private:
    std::optional<int64_t> next_;
    std::optional<int64_t> fetched_;  // the last success
    int64_t retry_ = kFirstRetry;
    int failures_ = 0;
};

// The board's own room reading (SHT40).
struct Indoor {
    double temperature = 0;
    double humidity = 0;
};

// Where the last city search stands.
enum class SearchStatus { Idle, Searching, Found, Failed };

// What the device knows for the page.
// The problem of a request that found no network joined.
inline constexpr const char *kNoWifiProblem = "NO WI-FI CONNECTION";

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

// The page's lines (tests check these; the page draws the temperature large). Parts of a line are
// joined by kPartGap, the title's by kTitleGap; a line too wide breaks between them (break_line).
// View 0 (HUD-077): the city, the word and today's precipitation ("WARSAW, DRIZZLE, <drop> 3MM 100%");
// the temperature ("6°C"); the day's high with what it feels like and the night's low (a sun, "7°
// (4°)", a bullet, a moon, "1°"), the wind ("<wind> 12 KM/H"); the pressure, the visibility and the
// UV index after their symbols; sunrise, sunset, the day's length and the room ("<house> 21.9°C 34%");
// the age when old; the attribution. View 1: the city, one line per day ("TODAY OVERCAST 7°/1°",
// "FRI LIGHT RAIN 1°/-1°"), the room, the attribution. Without a city: what to do, the room.
// `wifi` is whether the device has Wi-Fi provisioned.
constexpr const char *kPartGap = "  ";
// Between groups of parts that keep to one row when the line breaks (the owner, 2026-12-10): the
// pressure with the visibility, the UV index with the air quality; the sun's times apart from the
// room. Drawn as kPartGap where the line fits whole.
constexpr const char *kGroupGap = "   ";
constexpr const char *kTitleGap = ", ";
std::vector<std::string> weather_lines(const WeatherState &state, bool wifi, int64_t local_ms, int view);
// The Dashboard's weather block (HUD-077): the temperature, then fewer parts than the page: the word
// and today's precipitation, the day's high and low (without what it feels like) and the wind, the
// room, the age when old. Empty without a forecast to show.
std::vector<std::string> weather_block_lines(const WeatherState &state, bool wifi, int64_t local_ms);
// The forecast view's table (HUD-078): a row per day, its columns the day's name ("TODAY", "FRI"),
// the weather symbol, the word, the high and low ("3°/-1°") and the precipitation_text.
struct ForecastRow {
    std::string day;
    int code = -1;
    std::string word;
    std::string range;
    std::string rain;
};
std::vector<ForecastRow> forecast_rows(const Weather &weather);
// How the table fits `width` pixels: the largest scale from 3 down to 2 at which it fits, with the
// words where they fit at that scale and without them where only that fits; scale 1 without words
// when nothing does. The symbol takes three characters' width; one character between columns.
constexpr int kForecastSymbolChars = 3;
struct ForecastFit {
    int scale = 1;
    bool words = false;
};
ForecastFit forecast_fit(const std::vector<ForecastRow> &rows, int width);

// A day's precipitation: a drop for rain, a flake for snow (both for a mix), the sum in mm ("0.4MM",
// "3MM", "12MM") and the chance ("80%") when known; empty when the day brings none (under 0.1 mm)
// or its sum is unknown.
std::string precipitation_text(const WeatherDay &day);
// `line` broken between its parts (split at `gap`) into rows of at most `max_chars` characters, as
// many parts on a row as fit; a part longer than `max_chars` has a row to itself. A line with groups
// (split at kGroupGap) is one row joined by `gap` where it fits; else it breaks between groups, as
// many whole groups on a row as fit, and a group too long for a row between its parts.
std::vector<std::string> break_line(const std::string &line, const std::string &gap, size_t max_chars);

// A temperature rounded to whole degrees with its unit: "6°C", "-1°C" (the degree sign is kDegree,
// the bullet kBullet, both from text.h).
std::string format_temperature(double celsius);

}  // namespace hud
