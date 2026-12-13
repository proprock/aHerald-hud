#pragma once

// Open-Meteo over plain HTTP (HUD-014; public data, so no TLS): a city search when one is typed and the forecast for the chosen
// city when WeatherPoll says so. Nothing is asked until a city is chosen or searched; the main loop
// decides when. One request at a time, on a worker of its own, bounded in size and time.

#include <optional>
#include <string>
#include <vector>

#include "esp_err.h"
#include "weather.h"

namespace app {

esp_err_t weather_link_start();
// Queues a request; false while another one is queued or running.
bool weather_link_search(const std::string &name);
bool weather_link_forecast(const hud::City &city);

struct WeatherReply {
    bool search = false;  // a search's cities, else a forecast
    bool ok = false;
    std::vector<hud::City> cities;
    std::optional<hud::Weather> weather;
    std::string problem;  // why it failed, short, for the screen
    // The forecast reply's Date header as UTC seconds, and the local time it came (HUD-088).
    std::optional<int64_t> date_utc;
    int64_t date_ms = 0;
    std::string json;  // the forecast reply as it came, kept through the deep sleep (HUD-089)
};

// The finished request, announced by AppEvent::WeatherReady; false when there is none.
bool weather_link_take(WeatherReply &reply);

}  // namespace app
