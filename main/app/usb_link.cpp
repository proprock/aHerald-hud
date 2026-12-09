#include "usb_link.h"

#include <atomic>
#include <string>

#include "build_info.h"
#include "crc32.h"
#include "debug_log.h"
#include "driver/uart.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_system.h"
#include "app_event.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "frame.h"
#include "links.h"
#include "message.h"
#include "model.h"
#include "screen.h"
#include "settings.h"
#include "shot.h"
#include "wifi_link.h"

namespace app {

namespace {

constexpr char kTag[] = "usb_link";
constexpr uart_port_t kPort = UART_NUM_0;

void send_line(const std::string &line)
{
    uart_write_bytes(kPort, line.data(), line.size());
}

// The request to show a page that the display loop has not taken yet (HUD-019); a newer one
// replaces it.
SemaphoreHandle_t s_show_lock = nullptr;
bool s_show_waiting = false;
hud::ShowRequest s_show;

void post_show(const hud::ShowRequest &request)
{
    if (s_show_lock == nullptr) return;
    xSemaphoreTake(s_show_lock, portMAX_DELAY);
    s_show = request;
    s_show_waiting = true;
    xSemaphoreGive(s_show_lock);
    // Through the queue, like a button, so it never races a panel refresh.
    app_event_post(AppEvent::Show);
}

// The request for the diagnostics the display loop has not answered yet (HUD-059); a newer one
// replaces it.
std::atomic<uint32_t> s_diag{0};

void send(const std::string &json) { send_line(hud::make_frame(json)); }

void send_hello() { send(hud::hello_record(AHUD_FIRMWARE_VERSION, AHUD_DEBUG_LOG != 0)); }

// A screenshot on its way to the host (HUD-018): the frame compressed into a buffer kept in PSRAM,
// sent one chunk a turn of the task so frames from the host are read between chunks.
class Shot {
public:
    bool sending() const { return next_ < reply_.chunks(); }

    // Answers request `id`: a refusal at once, or the first chunk on the next turn.
    void start(uint32_t id)
    {
        if (sending()) {
            send_line(hud::shot_refusal(id, "busy"));
            return;
        }
        bool ready = false;
        const bool shown = screen_read([&](const uint8_t *data, int width, int height) {
            const size_t size = static_cast<size_t>((width + 3) / 4) * static_cast<size_t>(height);
            if (!reserve(hud::rle1_bound(size))) return;
            reply_ = hud::ShotReply{id, width, height, hud::crc32(data, size), buffer_,
                                    hud::rle1_encode(data, size, buffer_)};
            next_ = 0;
            ready = true;
        });
        if (!shown) {
            send_line(hud::shot_refusal(id, "no_frame"));
        } else if (!ready) {
            // No memory for the compressed frame now: the host may ask again.
            send_line(hud::shot_refusal(id, "busy"));
        }
    }

    // Sends the next chunk, if any.
    void send_next()
    {
        if (sending()) send_line(hud::shot_chunk(reply_, next_++));
    }

private:
    bool reserve(size_t size)
    {
        if (size <= capacity_) return true;
        heap_caps_free(buffer_);
        buffer_ = static_cast<uint8_t *>(heap_caps_malloc(size, MALLOC_CAP_SPIRAM));
        capacity_ = buffer_ != nullptr ? size : 0;
        return buffer_ != nullptr;
    }

    uint8_t *buffer_ = nullptr;
    size_t capacity_ = 0;
    hud::ShotReply reply_;
    size_t next_ = 0;
};

void provision(const hud::Provision &record)
{
    const std::string problem = hud::check_provision(record);
    if (!problem.empty()) {
        send("{\"provisioned\":false,\"reason\":\"" + problem + "\"}");
        return;
    }
    // Added to the saved networks, or replacing the one with its SSID (HUD-034).
    if (networks_provision(record) != ESP_OK) {
        send("{\"provisioned\":false,\"reason\":\"cannot store the settings\"}");
        return;
    }
    send("{\"provisioned\":true}");
    uart_wait_tx_done(kPort, pdMS_TO_TICKS(500));
    // Start again with the new network among the saved ones.
    esp_restart();
}

// Forgets a saved network (HUD-034); the device leaves it when it is the one joined.
void forget(const std::string &ssid)
{
    bool forgotten = false;
    if (networks_forget(ssid, forgotten) != ESP_OK) {
        send("{\"forgotten\":false,\"reason\":\"cannot store the settings\"}");
        return;
    }
    send(hud::forgotten_record(forgotten));
    if (forgotten) wifi_link_forgotten(ssid);
}

void task(void *)
{
    hud::LineBuffer lines;
    uint8_t buffer[256];
    int64_t last_frame = now_ms();
    int64_t last_hello = now_ms();
    Shot shot;
    send_hello();
    while (true) {
        bool heartbeat = false;
        // Take everything that has come; while a screenshot goes out, without waiting for more.
        TickType_t wait = shot.sending() ? 0 : pdMS_TO_TICKS(1000);
        int n = 0;
        while ((n = uart_read_bytes(kPort, buffer, sizeof buffer, wait)) > 0) {
            lines.push(buffer, static_cast<size_t>(n), [&](std::string_view line) {
                const auto json = hud::parse_frame(line);
                if (!json) return;
                const hud::Message message = hud::parse_message(*json);
                last_frame = now_ms();
                if (message.kind == hud::Kind::Heartbeat) heartbeat = true;
                if (message.kind == hud::Kind::Provision) {
                    provision(message.provision);
                } else if (message.kind == hud::Kind::Networks) {
                    // Only here, on the cable; never a password.
                    send(hud::networks_record(networks_copy()));
                } else if (message.kind == hud::Kind::Forget) {
                    forget(message.forget_ssid);
                } else if (message.kind == hud::Kind::Show) {
                    // Only here, on the cable, like the screenshot.
                    post_show(message.show);
                } else if (message.kind == hud::Kind::Diag) {
                    // Only here, on the cable: the display loop gathers and sends the answer.
                    s_diag.store(message.diag_id);
                    app_event_post(AppEvent::Diag);
                } else if (message.kind == hud::Kind::Log) {
                    // Only here, on the cable: a page of the debug log, read in this task. A build
                    // without it does not offer "log" and leaves the request unanswered.
#if AHUD_DEBUG_LOG
                    for (const std::string &record : hud::log_records(message.diag_id, debug_events(message.log_from)))
                        send(record);
#endif
                } else if (message.kind == hud::Kind::Shot) {
                    // Only here, on the cable: the Wi-Fi link never answers one.
                    shot.start(message.shot_id);
                } else {
                    model_apply(message, Source::Usb);
                }
            });
            if (n < static_cast<int>(sizeof buffer)) break;
            wait = 0;
        }
        shot.send_next();
        const int64_t now = now_ms();
        // Again after silence, or on a heartbeat while the data did not come over the cable (HUD-073).
        if (hud::hello_due(now, last_frame, last_hello, heartbeat, model_usb_data())) {
            send_hello();
            last_hello = now;
        }
    }
}

}  // namespace

bool usb_link_take_show(hud::ShowRequest &request)
{
    if (s_show_lock == nullptr) return false;
    xSemaphoreTake(s_show_lock, portMAX_DELAY);
    const bool waiting = s_show_waiting;
    if (waiting) request = s_show;
    s_show_waiting = false;
    xSemaphoreGive(s_show_lock);
    return waiting;
}

uint32_t usb_link_take_diag() { return s_diag.exchange(0); }

void usb_link_send(const std::string &line) { send_line(line); }

esp_err_t usb_link_start()
{
    // Without the lock the device works as before and ignores requests to show a page.
    if (s_show_lock == nullptr) s_show_lock = xSemaphoreCreateMutex();
    uart_config_t config = {};
    config.baud_rate = 115200;
    config.data_bits = UART_DATA_8_BITS;
    config.parity = UART_PARITY_DISABLE;
    config.stop_bits = UART_STOP_BITS_1;
    config.flow_ctrl = UART_HW_FLOWCTRL_DISABLE;
    // The crystal, not APB: power management lowers APB when idle, which garbles reception.
    config.source_clk = UART_SCLK_XTAL;
    esp_err_t result = uart_driver_install(kPort, 4096, 1024, 0, nullptr, 0);
    if (result == ESP_OK) result = uart_param_config(kPort, &config);
    if (result != ESP_OK) return result;
    ESP_LOGI(kTag, "listening on UART0");
    return xTaskCreate(task, "usb_link", 6144, nullptr, 5, nullptr) == pdPASS ? ESP_OK
                                                                              : ESP_ERR_NO_MEM;
}

}  // namespace app
