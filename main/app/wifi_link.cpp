#include "wifi_link.h"

#include <cstdio>
#include <cstring>
#include <string>

#include "esp_event.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/task.h"
#include "links.h"
#include "message.h"
#include "model.h"
#include "settings.h"
#include "sticky_charger.h"

namespace app {

namespace {

constexpr char kTag[] = "wifi_link";
constexpr EventBits_t kConnected = BIT0;
constexpr int kTimeoutMs = 5000;
EventGroupHandle_t s_events = nullptr;
esp_timer_handle_t s_reconnect = nullptr;
// Attempts to join that failed in a row; touched only from the default event loop's task.
int s_failures = 0;
hud::Provision s_settings;
char s_problem[64] = "";

void reconnect(void *)
{
    esp_wifi_connect();
}

void on_event(void *, esp_event_base_t base, int32_t id, void *)
{
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        xEventGroupClearBits(s_events, kConnected);
        // Not at once: a missing access point is asked less and less often (HUD-002).
        const int64_t delay = hud::reconnect_delay_ms(s_failures);
        s_failures = s_failures < 1000 ? s_failures + 1 : s_failures;
        esp_timer_stop(s_reconnect);
        esp_timer_start_once(s_reconnect, static_cast<uint64_t>(delay) * 1000);
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        s_failures = 0;
        xEventGroupSetBits(s_events, kConnected);
    }
}

// Everything wifi_link_start() created, released in reverse order when a later stage fails, so the
// device keeps running on USB alone.
struct Started {
    esp_netif_t *netif = nullptr;
    bool wifi = false;
    bool wifi_handler = false;
    bool ip_handler = false;
    bool running = false;

    void release()
    {
        if (running) esp_wifi_stop();
        if (ip_handler) esp_event_handler_unregister(IP_EVENT, IP_EVENT_STA_GOT_IP, on_event);
        if (wifi_handler) esp_event_handler_unregister(WIFI_EVENT, ESP_EVENT_ANY_ID, on_event);
        if (wifi) esp_wifi_deinit();
        if (netif != nullptr) esp_netif_destroy_default_wifi(netif);
        if (s_reconnect != nullptr) {
            esp_timer_stop(s_reconnect);
            esp_timer_delete(s_reconnect);
            s_reconnect = nullptr;
        }
        if (s_events != nullptr) {
            vEventGroupDelete(s_events);
            s_events = nullptr;
        }
    }
};

// Records which stage failed and why, for the log and the diagnostics.
esp_err_t failed(Started &started, const char *stage, esp_err_t result)
{
    std::snprintf(s_problem, sizeof s_problem, "%s: %s", stage, esp_err_to_name(result));
    ESP_LOGW(kTag, "Wi-Fi off, %s", s_problem);
    started.release();
    return result;
}

// One poll; the body is bounded by the snapshot cap.
void poll_once()
{
    std::string url = s_settings.url;
    while (!url.empty() && url.back() == '/') url.pop_back();
    const uint64_t rev = model_poll_rev();
    url += "/v1/hud?rev=" + std::to_string(rev);
    esp_http_client_config_t config = {};
    config.url = url.c_str();
    config.timeout_ms = kTimeoutMs;
    config.disable_auto_redirect = true;
    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (client == nullptr) return;
    const std::string authorization = "Bearer " + s_settings.token;
    esp_http_client_set_header(client, "Authorization", authorization.c_str());
    if (esp_http_client_open(client, 0) == ESP_OK) {
        esp_http_client_fetch_headers(client);
        const int status = esp_http_client_get_status_code(client);
        if (status == 200) {
            std::string body(hud::kMaxSnapshotBytes + 1, '\0');
            int total = 0;
            while (total < static_cast<int>(body.size())) {
                const int n = esp_http_client_read(client, body.data() + total, body.size() - total);
                if (n <= 0) break;
                total += n;
            }
            body.resize(static_cast<size_t>(total));
            model_apply(hud::parse_message(body), Source::WiFi);
        } else if (status == 204) {
            model_confirm(Source::WiFi, rev);
        } else if (status == 401) {
            model_refused(Source::WiFi);
        } else {
            ESP_LOGW(kTag, "poll answered HTTP %d", status);
        }
    }
    esp_http_client_cleanup(client);
}

void task(void *)
{
    while (true) {
        const bool connected =
            xEventGroupWaitBits(s_events, kConnected, pdFALSE, pdTRUE, pdMS_TO_TICKS(10'000)) &
            kConnected;
        if (connected && model_usb_fresh_left_ms() == 0 && !model_polling_stopped()) poll_once();
        bool external = true;
        sticky_charger_read(external);
        // While USB is fresh, wake when it stops being so: after the cable is pulled, the first poll
        // then confirms the data before it goes stale (AH-342).
        const int64_t wait =
            hud::next_poll_in_ms(model_usb_fresh_left_ms(), external ? 15'000 : 60'000);
        vTaskDelay(pdMS_TO_TICKS(wait));
    }
}

}  // namespace

esp_err_t wifi_link_start()
{
    if (!settings_load(s_settings)) {
        ESP_LOGI(kTag, "not provisioned: USB only");
        return ESP_OK;
    }
    Started started;
    s_events = xEventGroupCreate();
    if (s_events == nullptr) return failed(started, "event group", ESP_ERR_NO_MEM);
    esp_timer_create_args_t timer = {};
    timer.callback = reconnect;
    timer.name = "wifi_reconnect";
    esp_err_t result = esp_timer_create(&timer, &s_reconnect);
    if (result != ESP_OK) return failed(started, "reconnect timer", result);
    result = esp_netif_init();
    if (result != ESP_OK) return failed(started, "esp_netif_init", result);
    result = esp_event_loop_create_default();
    // Someone else may have created it already; that one serves as well.
    if (result != ESP_OK && result != ESP_ERR_INVALID_STATE) {
        return failed(started, "event loop", result);
    }
    started.netif = esp_netif_create_default_wifi_sta();
    if (started.netif == nullptr) return failed(started, "netif", ESP_FAIL);
    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    result = esp_wifi_init(&init);
    if (result != ESP_OK) return failed(started, "esp_wifi_init", result);
    started.wifi = true;
    result = esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_event, nullptr);
    if (result != ESP_OK) return failed(started, "Wi-Fi events", result);
    started.wifi_handler = true;
    result = esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_event, nullptr);
    if (result != ESP_OK) return failed(started, "IP events", result);
    started.ip_handler = true;
    wifi_config_t config = {};
    std::strncpy(reinterpret_cast<char *>(config.sta.ssid), s_settings.ssid.c_str(),
                 sizeof config.sta.ssid);
    std::strncpy(reinterpret_cast<char *>(config.sta.password), s_settings.psk.c_str(),
                 sizeof config.sta.password);
    config.sta.threshold.authmode = s_settings.psk.empty() ? WIFI_AUTH_OPEN : WIFI_AUTH_WPA2_PSK;
    result = esp_wifi_set_mode(WIFI_MODE_STA);
    if (result != ESP_OK) return failed(started, "esp_wifi_set_mode", result);
    result = esp_wifi_set_config(WIFI_IF_STA, &config);
    if (result != ESP_OK) return failed(started, "esp_wifi_set_config", result);
    result = esp_wifi_start();
    if (result != ESP_OK) return failed(started, "esp_wifi_start", result);
    started.running = true;
    // The radio sleeps between beacons; the poll interval sets how often it wakes for real.
    esp_wifi_set_ps(WIFI_PS_MIN_MODEM);
    if (xTaskCreate(task, "wifi_link", 8192, nullptr, 4, nullptr) != pdPASS) {
        return failed(started, "poll task", ESP_ERR_NO_MEM);
    }
    return ESP_OK;
}

const char *wifi_link_problem() { return s_problem; }

bool wifi_link_connected()
{
    return s_events != nullptr && (xEventGroupGetBits(s_events) & kConnected) != 0;
}

}  // namespace app
