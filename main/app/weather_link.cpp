#include "weather_link.h"

#include <strings.h>

#include <string>

#include "app_event.h"
#include "clock.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "model.h"
#include "wifi_link.h"

namespace app {

namespace {

constexpr int kTimeoutMs = 10'000;
constexpr const char *kTag = "weather";

struct Request {
    bool search = false;
    std::string name;
    hud::City city;
};

SemaphoreHandle_t s_lock = nullptr;
SemaphoreHandle_t s_wake = nullptr;
std::optional<Request> s_request;  // queued or running
std::optional<WeatherReply> s_reply;

// The reply's Date header, read as the headers come (HUD-088): esp_http_client keeps no response
// headers to ask for afterwards.
esp_err_t on_http_event(esp_http_client_event_t *event)
{
    if (event->event_id == HTTP_EVENT_ON_HEADER && event->user_data != nullptr && event->header_key != nullptr &&
        event->header_value != nullptr && strcasecmp(event->header_key, "Date") == 0) {
        *static_cast<std::optional<int64_t> *>(event->user_data) = hud::parse_http_date(event->header_value);
    }
    return ESP_OK;
}

// GET `url`; the body up to kMaxWeatherReply + 1 bytes, or
// why not. `date`, when given, takes the reply's Date header.
bool fetch(const std::string &url, std::string &body, std::string &problem,
           std::optional<int64_t> *date = nullptr)
{
    if (!wifi_link_connected()) {
        problem = "NO WI-FI CONNECTION";
        return false;
    }
    esp_http_client_config_t config = {};
    config.url = url.c_str();
    config.timeout_ms = kTimeoutMs;
    config.disable_auto_redirect = true;
    config.user_agent = "aherald-hud";
    config.event_handler = on_http_event;
    config.user_data = date;
    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (client == nullptr) {
        problem = "NO MEMORY";
        return false;
    }
    bool ok = false;
    const esp_err_t opened = esp_http_client_open(client, 0);
    if (opened != ESP_OK) {
        problem = esp_err_to_name(opened);
    } else {
        esp_http_client_fetch_headers(client);
        const int status = esp_http_client_get_status_code(client);
        body.assign(hud::kMaxWeatherReply + 1, '\0');
        int total = 0;
        while (total < static_cast<int>(body.size())) {
            const int n = esp_http_client_read(client, body.data() + total, body.size() - total);
            if (n <= 0) break;
            total += n;
        }
        body.resize(static_cast<size_t>(total));
        // A 400 carries Open-Meteo's error object, which the parsers refuse.
        ok = status == 200 || status == 400;
        if (!ok) problem = "HTTP " + std::to_string(status);
    }
    esp_http_client_cleanup(client);
    return ok;
}

void task(void *)
{
    while (true) {
        xSemaphoreTake(s_wake, portMAX_DELAY);
        Request request;
        xSemaphoreTake(s_lock, portMAX_DELAY);
        const bool queued = s_request.has_value();
        if (queued) request = *s_request;
        xSemaphoreGive(s_lock);
        if (!queued) continue;

        WeatherReply reply;
        reply.search = request.search;
        std::string body;
        if (fetch(request.search ? hud::search_url(request.name) : hud::forecast_url(request.city), body,
                  reply.problem, request.search ? nullptr : &reply.date_utc)) {
            reply.date_ms = now_ms();
            if (request.search) {
                auto cities = hud::parse_cities(body);
                reply.ok = cities.has_value();
                if (cities) reply.cities = std::move(*cities);
            } else {
                reply.weather = hud::parse_weather(body);
                reply.ok = reply.weather.has_value();
                if (reply.ok) reply.json = body;
                // Today's air quality (HUD-079): its failure leaves the number out, not the forecast.
                std::string air_problem;
                if (reply.ok) {
                    std::optional<int> aqi;
                    if (fetch(hud::air_quality_url(request.city), body, air_problem)) {
                        aqi = hud::parse_air_quality(body);
                        if (!aqi) air_problem = "BAD REPLY";
                    }
                    if (aqi) reply.weather->air = *aqi;
                    else ESP_LOGW(kTag, "air quality left out: %s", air_problem.c_str());
                }
            }
            if (!reply.ok) reply.problem = "BAD REPLY";
        }
        xSemaphoreTake(s_lock, portMAX_DELAY);
        s_reply = std::move(reply);
        s_request.reset();
        xSemaphoreGive(s_lock);
        app_event_post(AppEvent::WeatherReady);
    }
}

bool queue(Request request)
{
    if (s_lock == nullptr) return false;
    xSemaphoreTake(s_lock, portMAX_DELAY);
    const bool free = !s_request.has_value();
    if (free) s_request = std::move(request);
    xSemaphoreGive(s_lock);
    if (free) xSemaphoreGive(s_wake);
    return free;
}

}  // namespace

esp_err_t weather_link_start()
{
    s_lock = xSemaphoreCreateMutex();
    s_wake = xSemaphoreCreateBinary();
    if (s_lock == nullptr || s_wake == nullptr) return ESP_ERR_NO_MEM;
    return xTaskCreate(task, "weather", 8192, nullptr, 3, nullptr) == pdPASS ? ESP_OK : ESP_ERR_NO_MEM;
}

bool weather_link_search(const std::string &name)
{
    Request request;
    request.search = true;
    request.name = name;
    return queue(std::move(request));
}

bool weather_link_forecast(const hud::City &city)
{
    Request request;
    request.city = city;
    return queue(std::move(request));
}

bool weather_link_take(WeatherReply &reply)
{
    if (s_lock == nullptr) return false;
    xSemaphoreTake(s_lock, portMAX_DELAY);
    const bool ready = s_reply.has_value();
    if (ready) {
        reply = std::move(*s_reply);
        s_reply.reset();
    }
    xSemaphoreGive(s_lock);
    return ready;
}

}  // namespace app
