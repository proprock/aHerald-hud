#include "weather.h"

namespace hud {

std::optional<Weather> parse_weather(std::string_view) { return std::nullopt; }

std::optional<std::vector<City>> parse_cities(std::string_view) { return std::nullopt; }

std::string search_url(std::string_view) { return {}; }

std::string forecast_url(const City &) { return {}; }

std::string weather_word(int) { return {}; }

bool WeatherPoll::due(bool, int64_t) const { return false; }

void WeatherPoll::on_city_changed() {}

void WeatherPoll::on_success(int64_t) {}

void WeatherPoll::on_failure(int64_t) {}

std::vector<std::string> weather_lines(const WeatherState &, bool, int64_t, int) { return {}; }

std::string format_temperature(double) { return {}; }

}  // namespace hud
