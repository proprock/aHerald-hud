#include "wifi_link.h"

#include <cstring>
#include <string>

#include "esp_event.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_netif.h"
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
hud::Provision s_settings;

void on_event(void *, esp_event_base_t base, int32_t id, void *)
{
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        xEventGroupClearBits(s_events, kConnected);
        esp_wifi_connect();
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        xEventGroupSetBits(s_events, kConnected);
    }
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
    s_events = xEventGroupCreate();
    if (s_events == nullptr) return ESP_ERR_NO_MEM;
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();
    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&init));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_event, nullptr));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_event, nullptr));
    wifi_config_t config = {};
    std::strncpy(reinterpret_cast<char *>(config.sta.ssid), s_settings.ssid.c_str(),
                 sizeof config.sta.ssid);
    std::strncpy(reinterpret_cast<char *>(config.sta.password), s_settings.psk.c_str(),
                 sizeof config.sta.password);
    config.sta.threshold.authmode = s_settings.psk.empty() ? WIFI_AUTH_OPEN : WIFI_AUTH_WPA2_PSK;
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &config));
    ESP_ERROR_CHECK(esp_wifi_start());
    // The radio sleeps between beacons; the poll interval sets how often it wakes for real.
    esp_wifi_set_ps(WIFI_PS_MIN_MODEM);
    return xTaskCreate(task, "wifi_link", 8192, nullptr, 4, nullptr) == pdPASS ? ESP_OK
                                                                               : ESP_ERR_NO_MEM;
}

}  // namespace app
