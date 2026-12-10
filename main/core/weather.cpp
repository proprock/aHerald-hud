#include "weather.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>

#include "cJSON.h"
#include "clock.h"
#include "text.h"

namespace hud {

namespace {

using Json = std::unique_ptr<cJSON, decltype(&cJSON_Delete)>;

// The reply as JSON, or null when it is too large, not JSON or Open-Meteo's error object.
Json parse_reply(std::string_view json)
{
    Json none(nullptr, cJSON_Delete);
    if (json.size() > kMaxWeatherReply) return none;
    Json root(cJSON_ParseWithLength(json.data(), json.size()), cJSON_Delete);
    if (!cJSON_IsObject(root.get())) return none;
    if (cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(root.get(), "error"))) return none;
    return root;
}

bool read_number(const cJSON *object, const char *name, double &out)
{
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(object, name);
    if (!cJSON_IsNumber(item) || !std::isfinite(item->valuedouble)) return false;
    out = item->valuedouble;
    return true;
}

std::string read_text(const cJSON *object, const char *name, size_t max_chars)
{
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(object, name);
    if (!cJSON_IsString(item) || item->valuestring == nullptr) return {};
    return upper(ascii_fold(item->valuestring, max_chars));
}

const cJSON *array(const cJSON *object, const char *name)
{
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(object, name);
    return cJSON_IsArray(item) ? item : nullptr;
}

std::string encode(std::string_view text)
{
    static const char kHex[] = "0123456789ABCDEF";
    std::string out;
    for (const char c : text) {
        const auto byte = static_cast<unsigned char>(c);
        if ((byte >= 'A' && byte <= 'Z') || (byte >= 'a' && byte <= 'z') || (byte >= '0' && byte <= '9') ||
            byte == '-' || byte == '.' || byte == '_') {
            out += c;
        } else {
            out += '%';
            out += kHex[byte >> 4];
            out += kHex[byte & 15];
        }
    }
    return out;
}

std::string degrees(double value)
{
    const long rounded = std::lround(value);
    return std::to_string(rounded == 0 ? 0 : rounded);
}

std::string coordinate(double value)
{
    char text[24];
    std::snprintf(text, sizeof text, "%.4f", value);
    return text;
}

std::string room(const Indoor &indoor)
{
    char text[40];
    std::snprintf(text, sizeof text, "%.1f", indoor.temperature);
    return std::string("ROOM ") + text + kDegree + "C " + std::to_string(std::lround(indoor.humidity)) + "%";
}

// "TODAY", else the day's name from its date ("2026-12-04" is "FRI").
std::string day_name(const std::string &date, bool first)
{
    if (first) return "TODAY";
    CivilTime t;
    if (std::sscanf(date.c_str(), "%d-%d-%d", &t.year, &t.month, &t.day) != 3) return "?";
    static const char *const kDays[] = {"MON", "TUE", "WED", "THU", "FRI", "SAT", "SUN"};
    return kDays[civil_time(unix_seconds(t)).weekday];
}

}  // namespace

std::optional<Weather> parse_weather(std::string_view json)
{
    const Json root = parse_reply(json);
    if (!root) return std::nullopt;
    const cJSON *current = cJSON_GetObjectItemCaseSensitive(root.get(), "current");
    Weather weather;
    double code = 0;
    if (!read_number(current, "temperature_2m", weather.temperature) ||
        !read_number(current, "weather_code", code)) {
        return std::nullopt;
    }
    weather.code = static_cast<int>(code);
    double humidity = 0;
    if (read_number(current, "relative_humidity_2m", humidity)) weather.humidity = static_cast<int>(std::lround(humidity));
    read_number(current, "wind_speed_10m", weather.wind);

    const cJSON *daily = cJSON_GetObjectItemCaseSensitive(root.get(), "daily");
    const cJSON *dates = array(daily, "time");
    const cJSON *codes = array(daily, "weather_code");
    const cJSON *highs = array(daily, "temperature_2m_max");
    const cJSON *lows = array(daily, "temperature_2m_min");
    if (dates && codes && highs && lows) {
        const int count = std::min({cJSON_GetArraySize(dates), cJSON_GetArraySize(codes),
                                    cJSON_GetArraySize(highs), cJSON_GetArraySize(lows), 7});
        for (int i = 0; i < count; ++i) {
            const cJSON *date = cJSON_GetArrayItem(dates, i);
            const cJSON *day_code = cJSON_GetArrayItem(codes, i);
            const cJSON *high = cJSON_GetArrayItem(highs, i);
            const cJSON *low = cJSON_GetArrayItem(lows, i);
            if (!cJSON_IsString(date) || !cJSON_IsNumber(day_code) || !cJSON_IsNumber(high) ||
                !cJSON_IsNumber(low)) {
                break;
            }
            WeatherDay day;
            day.date = ascii_fold(date->valuestring, 10);
            day.code = day_code->valueint;
            day.high = high->valuedouble;
            day.low = low->valuedouble;
            weather.days.push_back(day);
        }
    }
    return weather;
}

std::optional<std::vector<City>> parse_cities(std::string_view json)
{
    const Json root = parse_reply(json);
    if (!root) return std::nullopt;
    std::vector<City> cities;
    const cJSON *results = array(root.get(), "results");
    const cJSON *item = nullptr;
    cJSON_ArrayForEach(item, results)
    {
        if (static_cast<int>(cities.size()) == kCitiesListed) break;
        City city;
        if (!read_number(item, "latitude", city.latitude) || !read_number(item, "longitude", city.longitude)) {
            continue;
        }
        city.name = read_text(item, "name", 24);
        city.region = read_text(item, "admin1", 24);
        city.country = read_text(item, "country_code", 2);
        if (!city.name.empty()) cities.push_back(city);
    }
    return cities;
}

std::string encode_city(const City &city)
{
    char coordinates[48];
    std::snprintf(coordinates, sizeof coordinates, "%.5f|%.5f", city.latitude, city.longitude);
    return city.name + "|" + city.region + "|" + city.country + "|" + coordinates;
}

std::optional<City> decode_city(std::string_view stored)
{
    std::vector<std::string> fields;
    size_t start = 0;
    while (fields.size() < 6) {
        const size_t bar = stored.find('|', start);
        fields.emplace_back(stored.substr(start, bar == std::string_view::npos ? std::string_view::npos : bar - start));
        if (bar == std::string_view::npos) break;
        start = bar + 1;
    }
    if (fields.size() != 5 || fields[0].empty()) return std::nullopt;
    City city{fields[0], fields[1], fields[2], 0, 0};
    for (int i = 0; i < 2; ++i) {
        const std::string &text = fields[static_cast<size_t>(3 + i)];
        char *end = nullptr;
        const double value = std::strtod(text.c_str(), &end);
        if (text.empty() || end != text.c_str() + text.size() || !std::isfinite(value)) return std::nullopt;
        if (std::fabs(value) > (i == 0 ? 90.0 : 180.0)) return std::nullopt;
        (i == 0 ? city.latitude : city.longitude) = value;
    }
    return city;
}

std::string search_url(std::string_view name)
{
    return "http://geocoding-api.open-meteo.com/v1/search?name=" + encode(name) +
           "&count=" + std::to_string(kCitiesListed) + "&language=en&format=json";
}

std::string forecast_url(const City &city)
{
    return "http://api.open-meteo.com/v1/forecast?latitude=" + coordinate(city.latitude) +
           "&longitude=" + coordinate(city.longitude) +
           "&current=temperature_2m,relative_humidity_2m,weather_code,wind_speed_10m"
           "&daily=weather_code,temperature_2m_max,temperature_2m_min&forecast_days=4&timezone=auto";
}

std::string weather_word(int code)
{
    switch (code) {
    case 0: return "CLEAR";
    case 1: return "MAINLY CLEAR";
    case 2: return "PARTLY CLOUDY";
    case 3: return "OVERCAST";
    case 45: return "FOG";
    case 48: return "RIME FOG";
    case 51: return "LIGHT DRIZZLE";
    case 53: return "DRIZZLE";
    case 55: return "DENSE DRIZZLE";
    case 56:
    case 57: return "FREEZING DRIZZLE";
    case 61: return "LIGHT RAIN";
    case 63: return "RAIN";
    case 65: return "HEAVY RAIN";
    case 66:
    case 67: return "FREEZING RAIN";
    case 71: return "LIGHT SNOW";
    case 73: return "SNOW";
    case 75: return "HEAVY SNOW";
    case 77: return "SNOW GRAINS";
    case 80:
    case 81: return "SHOWERS";
    case 82: return "HEAVY SHOWERS";
    case 85:
    case 86: return "SNOW SHOWERS";
    case 95: return "THUNDERSTORM";
    case 96:
    case 99: return "HAIL STORM";
    case 97: return "HEAVY STORM";
    default: return "?";
    }
}

bool WeatherPoll::due(bool city, int64_t local_ms) const
{
    return city && (!next_ || local_ms >= *next_);
}

void WeatherPoll::on_city_changed()
{
    next_.reset();
    retry_ = kFirstRetry;
}

void WeatherPoll::on_success(int64_t local_ms)
{
    next_ = local_ms + kInterval;
    retry_ = kFirstRetry;
    fetched_ = local_ms;
}

void WeatherPoll::on_failure(int64_t local_ms)
{
    next_ = local_ms + retry_;
    retry_ = std::min(retry_ * 2, kLastRetry);
}

void WeatherPoll::on_refresh(int64_t local_ms)
{
    if (fetched_ && local_ms - *fetched_ < kFirstRetry) return;
    next_ = local_ms;
    retry_ = kFirstRetry;
}

std::string format_temperature(double celsius) { return degrees(celsius) + kDegree + "C"; }

std::vector<std::string> weather_block_lines(const WeatherState &, bool, int64_t) { return {}; }

std::string precipitation_text(const WeatherDay &) { return {}; }

std::vector<std::string> break_line(const std::string &line, const std::string &, size_t) { return {line}; }

std::vector<std::string> weather_lines(const WeatherState &state, bool wifi, int64_t local_ms, int view)
{
    std::vector<std::string> lines;
    if (!wifi) {
        lines.push_back("NO WI-FI: RUN AHERALD --HUD-PROVISION");
    } else if (!state.city) {
        lines.push_back("CHOOSE A CITY IN SETTINGS");
    } else {
        lines.push_back(state.city->name);
        if (!state.weather) {
            lines.push_back(state.problem.empty() ? "NO FORECAST YET" : "FORECAST FAILED: " + state.problem);
        } else if (view == 1) {
            const Weather &w = *state.weather;
            for (size_t i = 0; i < w.days.size(); ++i) {
                const WeatherDay &day = w.days[i];
                lines.push_back(day_name(day.date, i == 0) + " " + weather_word(day.code) + " " + degrees(day.high) +
                                kDegree + "/" + degrees(day.low) + kDegree);
            }
        } else {
            const Weather &w = *state.weather;
            lines.push_back(format_temperature(w.temperature));
            lines.push_back(weather_word(w.code));
            if (!w.days.empty()) {
                lines.push_back(std::string(1, kSun) + " " + degrees(w.days[0].high) + kDegree + " " + kBullet + " " +
                                kMoon + " " + degrees(w.days[0].low) + kDegree);
            }
            if (w.wind >= 0) lines.push_back("WIND " + degrees(w.wind) + " KM/H");
        }
    }
    if (state.indoor) lines.push_back(room(*state.indoor));
    if (wifi && state.city && state.weather) {
        if (view == 0 && local_ms - state.fetched_ms >= kWeatherOldAfterMs) {
            lines.push_back("UPDATED " + format_duration((local_ms - state.fetched_ms) / 1000) + " AGO");
        }
        lines.push_back("OPEN-METEO.COM");
    }
    return lines;
}

void on_search(WeatherState &state, SearchStart start)
{
    switch (start) {
    case SearchStart::NoWifi:
        state.search = SearchStatus::Failed;
        state.search_problem = "NO WI-FI";
        break;
    case SearchStart::Busy:
        // The forecast is being fetched; the worker takes one request at a time.
        state.search = SearchStatus::Failed;
        state.search_problem = "BUSY, TRY AGAIN";
        break;
    case SearchStart::Started:
        state.search = SearchStatus::Searching;
        state.found.clear();
        break;
    }
}

std::optional<City> choose_city(WeatherState &state, int choice)
{
    std::optional<City> chosen;
    if (choice >= 0 && choice < static_cast<int>(state.found.size())) {
        chosen = state.found[static_cast<size_t>(choice)];
        state.city = chosen;
        state.weather.reset();
        state.problem.clear();
    }
    state.search = SearchStatus::Idle;
    state.found.clear();
    return chosen;
}

void clear_city(WeatherState &state)
{
    state.city.reset();
    state.weather.reset();
    state.problem.clear();
}

void on_search_reply(WeatherState &state, bool ok, const std::vector<City> &cities, const std::string &problem)
{
    state.search = ok ? SearchStatus::Found : SearchStatus::Failed;
    state.found = cities;
    state.search_problem = problem;
}

void on_forecast(WeatherState &state, bool ok, const std::optional<Weather> &weather, const std::string &problem,
                 int64_t local_ms)
{
    if (ok) {
        state.weather = weather;
        state.fetched_ms = local_ms;
        state.problem.clear();
    } else {
        state.problem = problem;
    }
}

}  // namespace hud
