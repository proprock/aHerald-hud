#include "weather.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>

#include "cJSON.h"
#include "clock.h"
#include "font.h"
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

// Item `i` of `values` when it is a finite number.
bool number_at(const cJSON *values, int i, double &out)
{
    const cJSON *item = values ? cJSON_GetArrayItem(values, i) : nullptr;
    if (!cJSON_IsNumber(item) || !std::isfinite(item->valuedouble)) return false;
    out = item->valuedouble;
    return true;
}

// "07:33" from item `i` of `values` ("2026-12-10T07:33"), or empty.
std::string clock_at(const cJSON *values, int i)
{
    const cJSON *item = values ? cJSON_GetArrayItem(values, i) : nullptr;
    if (!cJSON_IsString(item) || item->valuestring == nullptr) return {};
    const std::string text = ascii_fold(item->valuestring, 20);
    const size_t t = text.find('T');
    if (t == std::string::npos || text.size() < t + 6 || text[t + 3] != ':') return {};
    return text.substr(t + 1, 5);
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
    return std::string(1, kHouse) + " " + text + kDegree + "C " + std::to_string(std::lround(indoor.humidity)) + "%";
}

// Parts joined by `gap`, the empty ones left out.
std::string join(const std::vector<std::string> &parts, const char *gap)
{
    std::string line;
    for (const std::string &part : parts) {
        if (part.empty()) continue;
        if (!line.empty()) line += gap;
        line += part;
    }
    return line;
}

// The day's high (with what it feels like when `feels`) and the night's low.
std::string range(const WeatherDay &day, bool feels)
{
    std::string text = std::string(1, kSun) + " " + degrees(day.high) + kDegree;
    if (feels && day.feels_high) text += " (" + degrees(*day.feels_high) + kDegree + ")";
    return text + " " + kBullet + " " + kMoon + " " + degrees(day.low) + kDegree;
}

// Today's air quality after a leaf (HUD-079), or empty.
std::string air(const Weather &w) { return w.air >= 0 ? std::string(1, kLeaf) + " " + std::to_string(w.air) : ""; }

std::string wind(const Weather &w)
{
    return w.wind >= 0 ? std::string(1, kWind) + " " + degrees(w.wind) + " KM/H" : std::string();
}

std::string visibility(double metres)
{
    if (metres < 0) return {};
    if (metres < 1000) return std::string(1, kEye) + " " + std::to_string(std::lround(metres / 100) * 100) + " M";
    return std::string(1, kEye) + " " + std::to_string(std::lround(metres / 1000)) + " KM";
}

// Sunrise, sunset and the day's length ("7:49", the owner, 2026-12-10).
std::string sun_parts(const WeatherDay &day)
{
    std::vector<std::string> parts;
    if (!day.sunrise.empty()) parts.push_back(std::string(1, kSunrise) + " " + day.sunrise);
    if (!day.sunset.empty()) parts.push_back(std::string(1, kSunset) + " " + day.sunset);
    if (day.daylight >= 0) {
        const int minutes = day.daylight / 60;
        char text[16];
        std::snprintf(text, sizeof text, "%d:%02d", minutes / 60, minutes % 60);
        parts.push_back(std::string(1, kDaylight) + " " + text);
    }
    return join(parts, kPartGap);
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
    read_number(current, "pressure_msl", weather.pressure);
    read_number(current, "visibility", weather.visibility);
    // The city's offset (timezone=auto), for the clock in the weather station mode (HUD-088).
    double offset = 0;
    if (read_number(root.get(), "utc_offset_seconds", offset) && valid_utc_offset(std::lround(offset) / 60))
        weather.utc_offset = static_cast<int>(std::lround(offset) / 60);

    const cJSON *daily = cJSON_GetObjectItemCaseSensitive(root.get(), "daily");
    const cJSON *dates = array(daily, "time");
    const cJSON *codes = array(daily, "weather_code");
    const cJSON *highs = array(daily, "temperature_2m_max");
    const cJSON *lows = array(daily, "temperature_2m_min");
    const cJSON *feels = array(daily, "apparent_temperature_max");
    const cJSON *sunrises = array(daily, "sunrise");
    const cJSON *sunsets = array(daily, "sunset");
    const cJSON *daylights = array(daily, "daylight_duration");
    const cJSON *uvs = array(daily, "uv_index_max");
    const cJSON *sums = array(daily, "precipitation_sum");
    const cJSON *snows = array(daily, "snowfall_sum");
    const cJSON *chances = array(daily, "precipitation_probability_max");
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
            double value = 0;
            if (number_at(feels, i, value)) day.feels_high = value;
            day.sunrise = clock_at(sunrises, i);
            day.sunset = clock_at(sunsets, i);
            if (number_at(daylights, i, value) && value >= 0) day.daylight = static_cast<int>(value);
            if (number_at(uvs, i, value) && value >= 0) day.uv = value;
            if (number_at(sums, i, value) && value >= 0) day.precipitation = value;
            if (number_at(snows, i, value) && value >= 0) day.snowfall = value;
            if (number_at(chances, i, value) && value >= 0) day.chance = static_cast<int>(std::lround(value));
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
           "&current=temperature_2m,relative_humidity_2m,weather_code,wind_speed_10m,pressure_msl,visibility"
           "&daily=weather_code,temperature_2m_max,temperature_2m_min,apparent_temperature_max,sunrise,sunset,"
           "daylight_duration,uv_index_max,precipitation_sum,snowfall_sum,precipitation_probability_max"
           "&forecast_days=7&timezone=auto";
}

std::string air_quality_url(const City &city)
{
    return "http://air-quality-api.open-meteo.com/v1/air-quality?latitude=" + coordinate(city.latitude) +
           "&longitude=" + coordinate(city.longitude) + "&current=european_aqi&timezone=auto";
}

std::optional<int> parse_air_quality(std::string_view json)
{
    const Json root = parse_reply(json);
    if (!root) return std::nullopt;
    double aqi = 0;
    if (!read_number(cJSON_GetObjectItemCaseSensitive(root.get(), "current"), "european_aqi", aqi) || aqi < 0) {
        return std::nullopt;
    }
    return static_cast<int>(std::lround(aqi));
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

void WeatherPoll::on_success(int64_t local_ms, bool station)
{
    next_ = local_ms + (station ? kStationInterval : kInterval);
    retry_ = kFirstRetry;
    failures_ = 0;
    fetched_ = local_ms;
}

void WeatherPoll::on_failure(int64_t local_ms, bool station)
{
    if (station) retry_ = std::max(retry_, kStationRetry);
    failures_ = failures_ < 1000 ? failures_ + 1 : failures_;
    next_ = local_ms + retry_;
    retry_ = std::min(retry_ * 2, kLastRetry);
}

std::optional<int64_t> WeatherPoll::due_in(int64_t local_ms) const
{
    if (!next_) return std::nullopt;
    return *next_ - local_ms;
}

void WeatherPoll::restore_failures(int failures)
{
    failures_ = std::max(failures, 0);
    // None: the usual retries stand.
    if (failures_ == 0) return;
    // The retry the next failure in the mode takes: kStationRetry doubled once for each.
    retry_ = kStationRetry;
    for (int i = 0; i < failures_ && retry_ < kLastRetry; ++i) retry_ = std::min(retry_ * 2, kLastRetry);
}

void WeatherPoll::on_refresh(int64_t local_ms)
{
    if (fetched_ && local_ms - *fetched_ < kFirstRetry) return;
    next_ = local_ms;
    retry_ = kFirstRetry;
}

std::string format_temperature(double celsius) { return degrees(celsius) + kDegree + "C"; }

std::vector<std::string> weather_block_lines(const WeatherState &state, bool wifi, int64_t local_ms)
{
    if (!wifi || !state.city || !state.weather) return {};
    const Weather &w = *state.weather;
    std::vector<std::string> lines{format_temperature(w.temperature)};
    lines.push_back(join({weather_word(w.code), w.days.empty() ? "" : precipitation_text(w.days[0])}, kTitleGap));
    const std::string today = w.days.empty() ? "" : range(w.days[0], false);
    const std::string range_wind = join({today, wind(w)}, kPartGap);
    if (!range_wind.empty()) lines.push_back(range_wind);
    const std::string last = join({air(w), state.indoor ? room(*state.indoor) : ""}, kPartGap);
    if (!last.empty()) lines.push_back(last);
    if (local_ms - state.fetched_ms >= kWeatherOldAfterMs) {
        lines.push_back("UPDATED " + format_duration((local_ms - state.fetched_ms) / 1000) + " AGO");
    }
    return lines;
}

std::vector<ForecastRow> forecast_rows(const Weather &weather)
{
    std::vector<ForecastRow> rows;
    for (size_t i = 0; i < weather.days.size(); ++i) {
        const WeatherDay &day = weather.days[i];
        rows.push_back(ForecastRow{day_name(day.date, i == 0), day.code, weather_word(day.code),
                                   degrees(day.high) + kDegree + "/" + degrees(day.low) + kDegree,
                                   precipitation_text(day)});
    }
    return rows;
}

ForecastFit forecast_fit(const std::vector<ForecastRow> &rows, int width)
{
    size_t day = 0, word = 0, range = 0, rain = 0;
    for (const ForecastRow &row : rows) {
        day = std::max(day, row.day.size());
        word = std::max(word, row.word.size());
        range = std::max(range, row.range.size());
        rain = std::max(rain, row.rain.size());
    }
    // The characters the table takes: its columns, the symbol's, one between each.
    const auto chars = [&](bool words) {
        size_t total = 0;
        int columns = 0;
        for (const size_t column : {day, size_t{kForecastSymbolChars}, words ? word : size_t{0}, range, rain}) {
            if (column == 0) continue;
            total += column;
            ++columns;
        }
        return static_cast<int>(total) + std::max(0, columns - 1);
    };
    for (const int scale : {3, 2}) {
        const int cell = (kFontWidth + kFontSpacing) * scale;
        if (chars(true) * cell <= width) return {scale, true};
        if (chars(false) * cell <= width) return {scale, false};
    }
    return {1, false};
}

std::string precipitation_text(const WeatherDay &day)
{
    if (day.precipitation < 0.05) return {};
    // Snow's water is about 0.7 mm a centimetre, as Open-Meteo counts it; the rest fell as rain.
    const double snow = std::max(0.0, day.snowfall) * 0.7;
    const bool flake = day.snowfall >= 0.05;
    const bool drop = !flake || day.precipitation - snow >= 0.1;
    std::string text;
    if (drop) text += kDrop;
    if (flake) text += kFlake;
    char sum[16];
    const double tenths = std::round(day.precipitation * 10) / 10;
    if (tenths >= 10 || tenths == std::floor(tenths)) std::snprintf(sum, sizeof sum, "%ldMM", std::lround(tenths));
    else std::snprintf(sum, sizeof sum, "%.1fMM", tenths);
    text += std::string(" ") + sum;
    if (day.chance >= 0) text += " " + std::to_string(day.chance) + "%";
    return text;
}

namespace {

// `text` cut at each `gap`.
std::vector<std::string> split(const std::string &text, const std::string &gap)
{
    std::vector<std::string> pieces;
    size_t start = 0;
    while (true) {
        const size_t end = text.find(gap, start);
        pieces.push_back(text.substr(start, end == std::string::npos ? std::string::npos : end - start));
        if (end == std::string::npos) return pieces;
        start = end + gap.size();
    }
}

// `line` broken between its parts only.
std::vector<std::string> break_parts(const std::string &line, const std::string &gap, size_t max_chars)
{
    std::vector<std::string> rows;
    if (line.empty()) return rows;
    std::string row;
    size_t start = 0;
    while (start <= line.size()) {
        size_t end = gap.empty() ? std::string::npos : line.find(gap, start);
        if (end == std::string::npos) end = line.size();
        const std::string part = line.substr(start, end - start);
        if (row.empty()) row = part;
        else if (row.size() + gap.size() + part.size() <= max_chars) row += gap + part;
        else {
            rows.push_back(row);
            row = part;
        }
        start = end + gap.size();
        if (end == line.size()) break;
    }
    rows.push_back(row);
    return rows;
}

}  // namespace

std::vector<std::string> break_line(const std::string &line, const std::string &gap, size_t max_chars)
{
    if (line.empty()) return {};
    if (line.find(kGroupGap) == std::string::npos) return break_parts(line, gap, max_chars);
    const std::vector<std::string> groups = split(line, kGroupGap);
    std::string whole;
    for (const std::string &group : groups) whole += (whole.empty() ? "" : gap) + group;
    if (whole.size() <= max_chars) return {whole};
    std::vector<std::string> rows;
    std::string row;
    for (const std::string &group : groups) {
        if (!row.empty() && row.size() + gap.size() + group.size() <= max_chars) {
            row += gap + group;
            continue;
        }
        if (!row.empty()) rows.push_back(row);
        row.clear();
        if (group.size() <= max_chars) {
            row = group;
        } else {
            for (const std::string &part_row : break_parts(group, gap, max_chars)) rows.push_back(part_row);
        }
    }
    if (!row.empty()) rows.push_back(row);
    return rows;
}

std::vector<std::string> weather_lines(const WeatherState &state, bool wifi, int64_t local_ms, int view)
{
    std::vector<std::string> lines;
    if (!wifi) {
        lines.push_back("NO WI-FI: RUN AHERALD --HUD-PROVISION");
    } else if (!state.city) {
        lines.push_back("CHOOSE A CITY IN SETTINGS");
    } else if (state.weather && view == 0) {
        // The now view (HUD-077).
        const Weather &w = *state.weather;
        const WeatherDay *today = w.days.empty() ? nullptr : &w.days[0];
        lines.push_back(join({state.city->name, weather_word(w.code), today ? precipitation_text(*today) : ""},
                             kTitleGap));
        lines.push_back(format_temperature(w.temperature));
        const std::string range_wind = join({today ? range(*today, true) : "", wind(w)}, kPartGap);
        if (!range_wind.empty()) lines.push_back(range_wind);
        const std::string details = join(
            {join({w.pressure >= 0 ? std::string(1, kPressure) + " " + degrees(w.pressure) + " HPA" : "",
                   visibility(w.visibility)},
                  kPartGap),
             join({today && today->uv >= 0 ? std::string(1, kUv) + " " + degrees(today->uv) : "", air(w)},
                  kPartGap)},
            kGroupGap);
        if (!details.empty()) lines.push_back(details);
        const std::string last = join({today ? sun_parts(*today) : "", state.indoor ? room(*state.indoor) : ""},
                                      kGroupGap);
        if (!last.empty()) lines.push_back(last);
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
        }
        const std::string last = join({state.weather && view == 1 ? air(*state.weather) : "",
                                       state.indoor ? room(*state.indoor) : ""},
                                      kPartGap);
        if (!last.empty()) lines.push_back(last);
    }
    if (state.indoor && (!wifi || !state.city)) lines.push_back(room(*state.indoor));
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
