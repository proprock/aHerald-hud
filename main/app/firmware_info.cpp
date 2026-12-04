#include "firmware_info.h"
#include "build_info.h"

#include "esp_image_format.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "nvs.h"

namespace app {

namespace {

constexpr const char *kTag = "about";

}  // namespace

hud::FirmwareInfo firmware_info()
{
    hud::FirmwareInfo info;
    info.version = AHUD_FIRMWARE_VERSION;
    info.date = AHUD_COMMIT_DATE;
    if (const esp_partition_t *running = esp_ota_get_running_partition()) {
        info.app_partition = running->size;
        const esp_partition_pos_t position{running->address, running->size};
        esp_image_metadata_t image{};
        const esp_err_t read = esp_image_get_metadata(&position, &image);
        if (read == ESP_OK) {
            info.app_size = image.image_len;
        } else {
            ESP_LOGW(kTag, "app image length unknown, esp_image_get_metadata: %s", esp_err_to_name(read));
        }
    }
    firmware_nvs(info);
    return info;
}

void firmware_nvs(hud::FirmwareInfo &info)
{
    nvs_stats_t stats{};
    const esp_err_t read = nvs_get_stats(nullptr, &stats);
    if (read != ESP_OK) {
        ESP_LOGW(kTag, "NVS use unknown, nvs_get_stats: %s", esp_err_to_name(read));
        return;
    }
    info.nvs_used = static_cast<uint32_t>(stats.used_entries);
    info.nvs_total = static_cast<uint32_t>(stats.total_entries);
}

}  // namespace app
