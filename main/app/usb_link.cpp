#include "usb_link.h"

#include <string>

#include "driver/uart.h"
#include "esp_log.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "frame.h"
#include "message.h"
#include "model.h"
#include "settings.h"

namespace app {

namespace {

constexpr char kTag[] = "usb_link";
constexpr uart_port_t kPort = UART_NUM_0;
constexpr int64_t kHelloAfterMs = 60'000;  // Three missed 20-second heartbeats.

void send(const std::string &json)
{
    const std::string frame = hud::make_frame(json);
    uart_write_bytes(kPort, frame.data(), frame.size());
}

void send_hello()
{
    send("{\"hello\":{\"fw\":\"" AHUD_FIRMWARE_VERSION "\",\"proto\":[1],\"w\":800,\"h\":480}}");
}

void provision(const hud::Provision &record)
{
    const std::string problem = hud::check_provision(record);
    if (!problem.empty()) {
        send("{\"provisioned\":false,\"reason\":\"" + problem + "\"}");
        return;
    }
    if (settings_save(record) != ESP_OK) {
        send("{\"provisioned\":false,\"reason\":\"cannot store the settings\"}");
        return;
    }
    send("{\"provisioned\":true}");
    uart_wait_tx_done(kPort, pdMS_TO_TICKS(500));
    // Start again on the new network.
    esp_restart();
}

void task(void *)
{
    hud::LineBuffer lines;
    uint8_t buffer[256];
    int64_t last_frame = now_ms();
    int64_t last_hello = now_ms();
    send_hello();
    while (true) {
        const int n = uart_read_bytes(kPort, buffer, sizeof buffer, pdMS_TO_TICKS(1000));
        if (n > 0) {
            lines.push(buffer, static_cast<size_t>(n), [&](std::string_view line) {
                const auto json = hud::parse_frame(line);
                if (!json) return;
                const hud::Message message = hud::parse_message(*json);
                last_frame = now_ms();
                if (message.kind == hud::Kind::Provision) {
                    provision(message.provision);
                } else {
                    model_apply(message, Source::Usb);
                }
            });
        }
        const int64_t now = now_ms();
        if (now - last_frame > kHelloAfterMs && now - last_hello > kHelloAfterMs) {
            send_hello();
            last_hello = now;
        }
    }
}

}  // namespace

esp_err_t usb_link_start()
{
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
