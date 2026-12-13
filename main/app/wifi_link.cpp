#include "wifi_link.h"

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <string>
#include <optional>
#include <vector>

#include "app_event.h"
#include "debug_log.h"
#include "esp_event.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "links.h"
#include "message.h"
#include "model.h"
#include "networks.h"
#include "settings.h"
#include "sleep.h"
#include "sticky_charger.h"

namespace app {

namespace {

constexpr char kTag[] = "wifi_link";
constexpr EventBits_t kConnected = BIT0;
constexpr EventBits_t kDropped = BIT1;  // the link went down, or a join failed
constexpr EventBits_t kRequest = BIT2;  // the Wi-Fi screen asked for a scan or a join (HUD-035)
constexpr EventBits_t kRefresh = BIT3;  // a swipe down asked for fresh data now (HUD-056)
// The DEBUG screen changed a switch (HUD-065), or the weather station mode wants the radio on or
// off (HUD-087).
constexpr EventBits_t kSwitch = BIT4;
constexpr int kTimeoutMs = 5000;
constexpr int kJoinMs = 15'000;
constexpr uint16_t kMaxHeard = 32;
EventGroupHandle_t s_events = nullptr;
SemaphoreHandle_t s_lock = nullptr;
// The network joined, for a forget from the USB task; its address and the token, for the polls.
std::string s_joined;
std::string s_url;
std::string s_token;
char s_problem[64] = "";
std::atomic<int64_t> s_poll_ms{-1};
std::atomic<int> s_failed_rounds{0};  // the task's count, for the sleep rule (HUD-044)  // local time of the last poll aHerald answered (HUD-046)
bool s_started = false;
#if AHUD_SWITCHES
// The DEBUG screen's switches (HUD-065), set by the display task, read by the Wi-Fi task.
std::atomic<bool> s_polls{true};
std::atomic<int> s_save{static_cast<int>(hud::WifiSave::Auto)};
#endif
// The DEBUG screen's WI-FI switch (HUD-065; always on in a release build), and the weather
// station mode (HUD-087): set by the display task, read by the Wi-Fi task.
std::atomic<bool> s_radio{true};
std::atomic<bool> s_station{false};
std::atomic<bool> s_station_radio{true};
bool s_radio_running = true;  // the Wi-Fi task's own view: started or stopped by the task
// The power save last set; none after the radio starts again, which resets it.
std::optional<hud::WifiSleep> s_sleep_set;

// The Wi-Fi screen's request and its answer, guarded by s_lock (HUD-035).
enum class Ask { None, Scan, Join };
Ask s_ask = Ask::None;
std::string s_ask_ssid;
std::optional<std::string> s_ask_psk;  // typed; none: the saved one, or an open network
bool s_answered = false;
#if AHUD_DEBUG_LOG
// When the link was lost or first sought, for the debug log's "after N s"; -1 while joined.
int64_t s_searching_since = -1;
// The last loss of a joined network, from the event task: its reason (0: none waits) and signal.
std::atomic<int> s_lost_reason{0};
std::atomic<int> s_lost_rssi{0};
#endif
WifiReply s_answer;

void on_event(void *, esp_event_base_t base, int32_t id, void *data)
{
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        // For the debug log, which the Wi-Fi task writes: the radio's reason code, never the
        // network's name (HUD-059). The event task's stack is small.
#if AHUD_DEBUG_LOG
        const auto *gone = static_cast<const wifi_event_sta_disconnected_t *>(data);
        if ((xEventGroupGetBits(s_events) & kConnected) != 0 && gone != nullptr) {
            s_lost_reason.store(gone->reason);
            s_lost_rssi.store(gone->rssi);
        }
#else
        (void)data;
#endif
        xEventGroupClearBits(s_events, kConnected);
        xEventGroupSetBits(s_events, kDropped);
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        xEventGroupSetBits(s_events, kConnected);
    }
}

void set_joined(const std::string &ssid)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
    s_joined = ssid;
    xSemaphoreGive(s_lock);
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
        if (s_lock != nullptr) {
            vSemaphoreDelete(s_lock);
            s_lock = nullptr;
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
    debug_problem(std::string("wifi ") + s_problem);
    started.release();
    return result;
}

// How the radio sleeps between beacons: every one on the cable, by the listen interval on battery
// (HUD-043), or as the DEBUG screen's WI-FI SAVE forces it (HUD-065); set only when it changes.
void set_sleep(bool external)
{
#if AHUD_SWITCHES
    const hud::WifiSleep sleep = hud::wifi_sleep(external, static_cast<hud::WifiSave>(s_save.load()));
#else
    const hud::WifiSleep sleep = hud::wifi_sleep(external);
#endif
    if (s_sleep_set == sleep) return;
    const esp_err_t result = esp_wifi_set_ps(sleep == hud::WifiSleep::EveryBeacon ? WIFI_PS_MIN_MODEM
                                             : sleep == hud::WifiSleep::Awake     ? WIFI_PS_NONE
                                                                                  : WIFI_PS_MAX_MODEM);
    if (result != ESP_OK) {
        debug_problem("wifi power save", result);
        return;
    }
    s_sleep_set = sleep;
    AHUD_EVENT(std::string("wifi save: ") + (sleep == hud::WifiSleep::EveryBeacon ? "every beacon"
                                             : sleep == hud::WifiSleep::Awake     ? "none"
                                                                                  : "listen interval"));
}

// The DEBUG screen's WI-FI switch (HUD-065) and the weather station mode between forecasts
// (HUD-087): stops the radio while it is not wanted, waiting for the next change, and starts it
// again; true while it is off and the task has nothing else to do.
bool radio_switched_off()
{
    const bool wanted = s_radio.load() && (!s_station.load() || s_station_radio.load());
    if (wanted) {
        if (s_radio_running) return false;
        const esp_err_t result = esp_wifi_start();
        if (result != ESP_OK) {
            debug_problem("wifi switch on", result);
            xEventGroupWaitBits(s_events, kSwitch, pdTRUE, pdFALSE, pdMS_TO_TICKS(10'000));
            return true;
        }
        s_radio_running = true;
        s_sleep_set.reset();
        esp_wifi_set_ps(WIFI_PS_MIN_MODEM);
        AHUD_EVENT("wifi: radio on");
        return false;
    }
    if (s_radio_running) {
        esp_wifi_disconnect();
        const esp_err_t result = esp_wifi_stop();
        if (result != ESP_OK) debug_problem("wifi switch off", result);
        s_radio_running = false;
        s_sleep_set.reset();
        xEventGroupClearBits(s_events, kConnected);
        set_joined("");
        AHUD_EVENT("wifi: radio off");
    }
    xEventGroupWaitBits(s_events, kSwitch, pdTRUE, pdFALSE, portMAX_DELAY);
    return true;
}

// One poll; the body is bounded by the snapshot cap. True when aHerald answered with data or a
// confirmation.
bool poll_once()
{
    std::string url = s_url;
    while (!url.empty() && url.back() == '/') url.pop_back();
    const uint64_t rev = model_poll_rev();
    url += "/v1/hud?rev=" + std::to_string(rev);
    esp_http_client_config_t config = {};
    config.url = url.c_str();
    config.timeout_ms = kTimeoutMs;
    config.disable_auto_redirect = true;
    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (client == nullptr) return false;
    bool answered = false;
    const std::string authorization = "Bearer " + s_token;
    esp_http_client_set_header(client, "Authorization", authorization.c_str());
    const esp_err_t opened = esp_http_client_open(client, 0);
    [[maybe_unused]] const int64_t asked = now_ms();
    if (opened != ESP_OK) debug_problem("poll open", opened);
    if (opened == ESP_OK) {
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
            s_poll_ms = now_ms();
            answered = true;
        } else if (status == 204) {
            model_confirm(Source::WiFi, rev);
            s_poll_ms = now_ms();
            answered = true;
        } else if (status == 401) {
            model_refused(Source::WiFi);
            debug_problem("poll: HTTP 401");
        } else {
            ESP_LOGW(kTag, "poll answered HTTP %d", status);
            debug_problem("poll: HTTP " + std::to_string(status));
        }
    }
    // Each poll into the debug log (HUD-059): its HTTP status and time, never the URL.
    AHUD_EVENT("poll: " + (opened == ESP_OK ? std::to_string(esp_http_client_get_status_code(client)) : "no answer") +
                " in " + std::to_string(now_ms() - asked) + " ms");
    esp_http_client_cleanup(client);
    return answered;
}

// What a scan heard; nothing when it failed.
std::vector<hud::Heard> scan()
{
    std::vector<hud::Heard> heard;
    if (esp_wifi_scan_start(nullptr, true) != ESP_OK) {
        ESP_LOGW(kTag, "scan failed");
        debug_problem("wifi scan: failed");
        return heard;
    }
    uint16_t count = kMaxHeard;
    std::vector<wifi_ap_record_t> records(count);
    if (esp_wifi_scan_get_ap_records(&count, records.data()) != ESP_OK) count = 0;
    esp_wifi_clear_ap_list();
    AHUD_EVENT("wifi scan: " + std::to_string(count) + " heard");
    for (uint16_t i = 0; i < count; ++i) {
        heard.push_back({reinterpret_cast<const char *>(records[i].ssid), records[i].rssi,
                         records[i].authmode == WIFI_AUTH_OPEN});
    }
    return heard;
}

// Joins one network; true once it holds an address.
bool join(const hud::Network &network)
{
    wifi_config_t config = {};
    std::strncpy(reinterpret_cast<char *>(config.sta.ssid), network.ssid.c_str(),
                 sizeof config.sta.ssid);
    std::strncpy(reinterpret_cast<char *>(config.sta.password), network.psk.c_str(),
                 sizeof config.sta.password);
    config.sta.threshold.authmode = network.psk.empty() ? WIFI_AUTH_OPEN : WIFI_AUTH_WPA2_PSK;
    // Used only while the radio sleeps by the listen interval, on battery (HUD-043).
    config.sta.listen_interval = hud::kListenBeacons;
    if (esp_wifi_set_config(WIFI_IF_STA, &config) != ESP_OK) return false;
    xEventGroupClearBits(s_events, kConnected | kDropped);
    if (esp_wifi_connect() != ESP_OK) return false;
    const EventBits_t bits = xEventGroupWaitBits(s_events, kConnected | kDropped, pdFALSE, pdFALSE,
                                                 pdMS_TO_TICKS(kJoinMs));
    if ((bits & kConnected) != 0) return true;
    // Let the attempt's own "disconnected" come now, so it does not end the next attempt early.
    if (esp_wifi_disconnect() == ESP_OK && (bits & kDropped) == 0) {
        xEventGroupWaitBits(s_events, kDropped, pdFALSE, pdFALSE, pdMS_TO_TICKS(1000));
    }
    return false;
}

// Scans and joins the strongest saved network heard, then the next; false when none took.
bool join_one()
{
    const hud::Networks networks = networks_copy();
    if (networks.list.empty()) return false;
    for (const hud::Network &network : hud::choose(networks, scan())) {
        [[maybe_unused]] const int64_t trying = now_ms();
        if (!join(network)) {
            AHUD_EVENT("wifi join failed after " + std::to_string((now_ms() - trying) / 1000) + " s");
            continue;
        }
#if AHUD_DEBUG_LOG
        const std::optional<int> rssi = wifi_link_rssi();
        AHUD_EVENT("wifi joined: " + (rssi ? std::to_string(*rssi) + " dBm" : std::string("? dBm")) +
                   (s_searching_since >= 0
                        ? " after " + std::to_string((now_ms() - s_searching_since) / 1000) + " s"
                        : std::string()));
        s_searching_since = -1;
#endif
        s_url = network.url;
        set_joined(network.ssid);
        networks_mark_used(network.ssid);
        return true;
    }
    return false;
}

void answer(const WifiReply &reply)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
    s_answer = reply;
    s_answered = true;
    xSemaphoreGive(s_lock);
    app_event_post(AppEvent::WifiReady);
}

// A scan or a join the Wi-Fi screen asked for. A network joined with a password typed, or an open
// one not saved yet, is saved once it joins, with the address used last (HUD-035).
void serve_request()
{
    if ((xEventGroupGetBits(s_events) & kRequest) == 0) return;
    xEventGroupClearBits(s_events, kRequest);
    xSemaphoreTake(s_lock, portMAX_DELAY);
    const Ask ask = s_ask;
    const std::string ssid = s_ask_ssid;
    std::optional<std::string> psk = std::move(s_ask_psk);
    s_ask = Ask::None;
    s_ask_psk.reset();
    xSemaphoreGive(s_lock);
    WifiReply reply;
    if (ask == Ask::Scan) {
        reply.scan = true;
        reply.heard = scan();
        answer(reply);
        return;
    }
    if (ask != Ask::Join) return;
    const hud::Networks networks = networks_copy();
    const hud::Network *saved = networks.find(ssid);
    hud::Network target{ssid, psk ? *psk : saved != nullptr ? saved->psk : std::string(), "", 0};
    if ((xEventGroupGetBits(s_events) & kConnected) != 0 && esp_wifi_disconnect() == ESP_OK) {
        xEventGroupWaitBits(s_events, kDropped, pdFALSE, pdFALSE, pdMS_TO_TICKS(2000));
    }
    set_joined("");
    reply.joined = join(target);
    if (reply.joined) {
        if (psk || saved == nullptr) {
            networks_save_device(ssid, target.psk);
        } else {
            networks_mark_used(ssid);
        }
        const hud::Networks now = networks_copy();
        const hud::Network *kept = now.find(ssid);
        s_url = kept != nullptr ? kept->url : std::string();
        set_joined(ssid);
    }
    target.psk.assign(target.psk.size(), '\0');
    answer(reply);
}

void task(void *)
{
    // Rounds of scanning that found nothing to join, in a row: asked less and less often (HUD-002).
    int failures = 0;
    // Polls in a row that aHerald did not answer: on battery they come less often (HUD-043).
    hud::PollBackoff polls;
    while (true) {
        xEventGroupClearBits(s_events, kSwitch);
        if (radio_switched_off()) continue;
        serve_request();
        if ((xEventGroupClearBits(s_events, kRefresh) & kRefresh) != 0) {
            // A swipe down: join or poll now, and from then on as if nothing had failed.
            polls.on_refresh();
            failures = 0;
        }
#if AHUD_DEBUG_LOG
        if (const int reason = s_lost_reason.exchange(0); reason != 0) {
            AHUD_EVENT("wifi lost: reason " + std::to_string(reason) + ", " + std::to_string(s_lost_rssi.load()) +
                       " dBm");
        }
#endif
        if ((xEventGroupGetBits(s_events) & kConnected) == 0) {
            set_joined("");
#if AHUD_DEBUG_LOG
            if (s_searching_since < 0) s_searching_since = now_ms();
#endif
            if (networks_copy().list.empty()) {
                // Started for the Wi-Fi screen with nothing saved: only its requests wake it.
                xEventGroupWaitBits(s_events, kRequest | kSwitch, pdFALSE, pdFALSE, portMAX_DELAY);
                continue;
            }
            if (!join_one()) {
                const int64_t delay = hud::reconnect_delay_ms(failures);
                failures = failures < 1000 ? failures + 1 : failures;
                s_failed_rounds.store(failures);
                xEventGroupWaitBits(s_events, kRequest | kRefresh | kSwitch, pdFALSE, pdFALSE,
                                    pdMS_TO_TICKS(delay));
                continue;
            }
        }
        // Joined, here or from the Wi-Fi screen: the next loss starts counting again.
        failures = 0;
        s_failed_rounds.store(0);
        // The weather station mode asks aHerald nothing (HUD-087).
#if AHUD_SWITCHES
        const bool polls_on = s_polls.load() && !s_station.load();
#else
        const bool polls_on = !s_station.load();
#endif
        if (polls_on && model_usb_fresh_left_ms() == 0 && !model_polling_stopped() && !s_url.empty() &&
            !s_token.empty()) {
            // A network joined from the device before aHerald was provisioned over USB: no poll.
            const bool answered = poll_once();
            polls.on_poll(answered);
            power_count_poll(answered);  // the power log's count (HUD-059)
        }
        bool external = true;
        sticky_charger_read(external);
        set_sleep(external);
        // While USB is fresh, wake when it stops being so: after the cable is pulled, the first poll
        // then confirms the data before it goes stale (AH-342). A dropped link wakes it at once.
        const int64_t wait =
            hud::next_poll_in_ms(model_usb_fresh_left_ms(), polls.interval_ms(external));
        xEventGroupWaitBits(s_events, kDropped | kRequest | kRefresh | kSwitch, pdFALSE, pdFALSE,
                            pdMS_TO_TICKS(wait));
        xEventGroupClearBits(s_events, kDropped);
    }
}

// Starts the radio and the task once; false when a stage failed (wifi_link_problem() says which).
esp_err_t start_radio()
{
    if (s_started) return ESP_OK;
    s_token = hud_token();
    Started started;
    s_events = xEventGroupCreate();
    if (s_events == nullptr) return failed(started, "event group", ESP_ERR_NO_MEM);
    s_lock = xSemaphoreCreateMutex();
    if (s_lock == nullptr) return failed(started, "lock", ESP_ERR_NO_MEM);
    esp_err_t result = esp_netif_init();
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
    // The networks live in our own list; the driver keeps no copy of a password in flash (HUD-034).
    result = esp_wifi_set_storage(WIFI_STORAGE_RAM);
    if (result != ESP_OK) return failed(started, "esp_wifi_set_storage", result);
    result = esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_event, nullptr);
    if (result != ESP_OK) return failed(started, "Wi-Fi events", result);
    started.wifi_handler = true;
    result = esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_event, nullptr);
    if (result != ESP_OK) return failed(started, "IP events", result);
    started.ip_handler = true;
    result = esp_wifi_set_mode(WIFI_MODE_STA);
    if (result != ESP_OK) return failed(started, "esp_wifi_set_mode", result);
    result = esp_wifi_start();
    if (result != ESP_OK) return failed(started, "esp_wifi_start", result);
    started.running = true;
    // The radio sleeps between beacons; the poll interval sets how often it wakes for real. The
    // task sets how long it sleeps, by the power (HUD-043).
    esp_wifi_set_ps(WIFI_PS_MIN_MODEM);
    if (xTaskCreate(task, "wifi_link", 8192, nullptr, 4, nullptr) != pdPASS) {
        return failed(started, "poll task", ESP_ERR_NO_MEM);
    }
    s_started = true;
    s_problem[0] = '\0';
    return ESP_OK;
}

// Hands a request to the task, starting the radio first when it is off.
bool ask(Ask what, const std::string &ssid, std::optional<std::string> psk)
{
    if (start_radio() != ESP_OK) return false;
    xSemaphoreTake(s_lock, portMAX_DELAY);
    s_ask = what;
    s_ask_ssid = ssid;
    s_ask_psk = std::move(psk);
    xSemaphoreGive(s_lock);
    xEventGroupSetBits(s_events, kRequest);
    return true;
}

}  // namespace

#if AHUD_SWITCHES
void wifi_link_switches(bool polls, bool radio, hud::WifiSave save)
{
    s_polls.store(polls);
    s_radio.store(radio);
    s_save.store(static_cast<int>(save));
    if (s_started) xEventGroupSetBits(s_events, kSwitch);
}
#endif

void wifi_link_station(bool station, bool radio)
{
    // Both stored, whichever changed.
    const bool station_changed = s_station.exchange(station) != station;
    const bool radio_changed = s_station_radio.exchange(radio) != radio;
    if ((station_changed || radio_changed) && s_started) xEventGroupSetBits(s_events, kSwitch);
}

void wifi_link_refresh()
{
    if (s_started) xEventGroupSetBits(s_events, kRefresh);
}

esp_err_t wifi_link_start()
{
    if (networks_copy().list.empty()) {
        ESP_LOGI(kTag, "no network saved: USB only");
        return ESP_OK;
    }
    return start_radio();
}

bool wifi_link_scan() { return ask(Ask::Scan, "", std::nullopt); }

bool wifi_link_join(const std::string &ssid, std::optional<std::string> psk)
{
    return ask(Ask::Join, ssid, std::move(psk));
}

bool wifi_link_take(WifiReply &reply)
{
    if (s_lock == nullptr) return false;
    xSemaphoreTake(s_lock, portMAX_DELAY);
    const bool answered = s_answered;
    if (answered) reply = std::move(s_answer);
    s_answered = false;
    xSemaphoreGive(s_lock);
    return answered;
}

std::string wifi_link_joined()
{
    if (s_lock == nullptr) return "";
    xSemaphoreTake(s_lock, portMAX_DELAY);
    std::string joined = s_joined;
    xSemaphoreGive(s_lock);
    return joined;
}

void wifi_link_forgotten(const std::string &ssid)
{
    if (s_lock == nullptr) return;
    xSemaphoreTake(s_lock, portMAX_DELAY);
    const bool joined = s_joined == ssid;
    xSemaphoreGive(s_lock);
    // The task finds the link dropped and joins another saved network, if one is heard.
    if (joined) esp_wifi_disconnect();
}

const char *wifi_link_problem() { return s_problem; }

bool wifi_link_connected()
{
    return s_events != nullptr && (xEventGroupGetBits(s_events) & kConnected) != 0;
}

bool wifi_link_out_of_reach()
{
    return s_events != nullptr && !wifi_link_connected() && hud::out_of_reach(s_failed_rounds.load());
}

std::optional<int> wifi_link_rssi()
{
    if (!wifi_link_connected()) return std::nullopt;
    wifi_ap_record_t ap = {};
    if (esp_wifi_sta_get_ap_info(&ap) != ESP_OK) return std::nullopt;
    return ap.rssi;
}

std::optional<int64_t> wifi_link_last_poll_ms()
{
    const int64_t ms = s_poll_ms.load();
    if (ms < 0) return std::nullopt;
    return ms;
}

}  // namespace app
