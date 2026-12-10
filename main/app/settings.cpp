#include "settings.h"

#include "debug_log.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "sleep.h"

namespace app {

namespace {

constexpr char kNamespace[] = "ahud";
constexpr char kPrefsNamespace[] = "ahud_prefs";
constexpr char kTag[] = "settings";
// The saved networks as one blob (HUD-034); the token stays under the key it always had.
constexpr char kNetworksKey[] = "nets";
constexpr char kTokenKey[] = "token";

// The list and the token in memory, written through to NVS on every change.
SemaphoreHandle_t s_lock = nullptr;
hud::Networks s_networks;
std::string s_token;

class Locked {
public:
    Locked() { if (s_lock != nullptr) xSemaphoreTake(s_lock, portMAX_DELAY); }
    ~Locked() { if (s_lock != nullptr) xSemaphoreGive(s_lock); }
    Locked(const Locked &) = delete;
    Locked &operator=(const Locked &) = delete;
};

bool read(nvs_handle_t handle, const char *key, std::string &out)
{
    size_t size = 0;
    if (nvs_get_str(handle, key, nullptr, &size) != ESP_OK || size == 0) return false;
    out.resize(size);
    if (nvs_get_str(handle, key, out.data(), &size) != ESP_OK) return false;
    out.resize(size - 1);  // Drop the stored NUL.
    return true;
}

esp_err_t write_networks(const hud::Networks &networks)
{
    nvs_handle_t handle;
    esp_err_t result = nvs_open(kNamespace, NVS_READWRITE, &handle);
    if (result != ESP_OK) return result;
    const std::string blob = hud::encode_networks(networks);
    result = nvs_set_blob(handle, kNetworksKey, blob.data(), blob.size());
    if (result == ESP_OK) result = nvs_commit(handle);
    nvs_close(handle);
    return result;
}

// The one network of firmware before HUD-034, moved into the list; its keys go once the list is
// stored, and with them the copy the Wi-Fi driver kept of the SSID and password.
void migrate(nvs_handle_t handle)
{
    hud::Provision old;
    if (!read(handle, "ssid", old.ssid) || !read(handle, "psk", old.psk) ||
        !read(handle, "url", old.url) || !read(handle, kTokenKey, old.token) ||
        !hud::check_provision(old).empty()) {
        return;
    }
    s_networks.save(old.ssid, old.psk, old.url);
    if (write_networks(s_networks) != ESP_OK) return;  // kept as it was; tried again next boot
    nvs_handle_t write;
    if (nvs_open(kNamespace, NVS_READWRITE, &write) == ESP_OK) {
        for (const char *key : {"ssid", "psk", "url"}) nvs_erase_key(write, key);
        nvs_commit(write);
        nvs_close(write);
    }
    if (nvs_open("nvs.net80211", NVS_READWRITE, &write) == ESP_OK) {
        nvs_erase_all(write);
        nvs_commit(write);
        nvs_close(write);
    }
    ESP_LOGI(kTag, "moved the saved network into the list");
}

void load_networks()
{
    nvs_handle_t handle;
    if (nvs_open(kNamespace, NVS_READONLY, &handle) != ESP_OK) return;
    size_t size = 0;
    if (nvs_get_blob(handle, kNetworksKey, nullptr, &size) == ESP_OK) {
        std::string blob(size, '\0');
        if (nvs_get_blob(handle, kNetworksKey, blob.data(), &size) == ESP_OK) {
            if (auto networks = hud::decode_networks(blob)) {
                s_networks = std::move(*networks);
            } else {
                ESP_LOGW(kTag, "the saved networks are unreadable; provision again");
                debug_problem("nvs: saved networks unreadable");
            }
        }
    } else {
        migrate(handle);
    }
    std::string token;
    if (read(handle, kTokenKey, token) && token.size() == 64) s_token = token;
    nvs_close(handle);
}

}  // namespace

esp_err_t settings_init()
{
    esp_err_t result = nvs_flash_init();
    if (result == ESP_ERR_NVS_NO_FREE_PAGES || result == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        result = nvs_flash_init();
    }
    if (result != ESP_OK) return result;
    if (s_lock == nullptr) s_lock = xSemaphoreCreateMutex();
    if (s_lock == nullptr) return ESP_ERR_NO_MEM;
    load_networks();
    return ESP_OK;
}

hud::Networks networks_copy()
{
    Locked locked;
    return s_networks;
}

std::string hud_token()
{
    Locked locked;
    return s_token;
}

esp_err_t networks_provision(const hud::Provision &p)
{
    Locked locked;
    hud::Networks networks = s_networks;
    networks.save(p.ssid, p.psk, p.url);
    esp_err_t result = write_networks(networks);
    if (result != ESP_OK) return result;
    s_networks = std::move(networks);
    nvs_handle_t handle;
    result = nvs_open(kNamespace, NVS_READWRITE, &handle);
    if (result != ESP_OK) return result;
    result = nvs_set_str(handle, kTokenKey, p.token.c_str());
    if (result == ESP_OK) result = nvs_commit(handle);
    nvs_close(handle);
    if (result == ESP_OK) s_token = p.token;
    return result;
}

esp_err_t networks_forget(const std::string &ssid, bool &forgotten)
{
    Locked locked;
    hud::Networks networks = s_networks;
    forgotten = networks.forget(ssid);
    if (!forgotten) return ESP_OK;
    const esp_err_t result = write_networks(networks);
    if (result == ESP_OK) s_networks = std::move(networks);
    return result;
}

esp_err_t networks_save_device(const std::string &ssid, const std::string &psk)
{
    Locked locked;
    hud::Networks networks = s_networks;
    networks.save(ssid, psk, std::nullopt);
    const esp_err_t result = write_networks(networks);
    if (result == ESP_OK) s_networks = std::move(networks);
    return result;
}

esp_err_t networks_mark_used(const std::string &ssid)
{
    Locked locked;
    hud::Networks networks = s_networks;
    networks.mark_used(ssid);
    const esp_err_t result = write_networks(networks);
    if (result == ESP_OK) s_networks = std::move(networks);
    return result;
}

hud::Prefs prefs_load()
{
    nvs_handle_t handle;
    if (nvs_open(kPrefsNamespace, NVS_READONLY, &handle) != ESP_OK) return hud::Prefs{};
    uint8_t stored = 0;
    const bool found = nvs_get_u8(handle, "prefs", &stored) == ESP_OK;
    // Landscape's views under the key every version used, portrait's under its own (HUD-024).
    uint32_t views = 0;
    const bool found_views = nvs_get_u32(handle, "views", &views) == ESP_OK;
    uint32_t portrait = 0;
    const bool found_portrait = nvs_get_u32(handle, "views_p", &portrait) == ESP_OK;
    nvs_close(handle);
    hud::Prefs prefs = hud::decode_prefs(found ? std::optional<uint8_t>(stored) : std::nullopt);
    hud::decode_views(prefs, found_views ? std::optional<uint32_t>(views) : std::nullopt,
                      found_portrait ? std::optional<uint32_t>(portrait) : std::nullopt);
    return prefs;
}

esp_err_t prefs_save(const hud::Prefs &prefs)
{
    nvs_handle_t handle;
    esp_err_t result = nvs_open(kPrefsNamespace, NVS_READWRITE, &handle);
    if (result != ESP_OK) return result;
    result = nvs_set_u8(handle, "prefs", hud::encode_prefs(prefs));
    if (result == ESP_OK) result = nvs_set_u32(handle, "views", hud::encode_views(prefs, hud::Stand::Landscape));
    if (result == ESP_OK) result = nvs_set_u32(handle, "views_p", hud::encode_views(prefs, hud::Stand::Portrait));
    if (result == ESP_OK) result = nvs_commit(handle);
    nvs_close(handle);
    return result;
}

std::optional<int> utc_offset_load()
{
    nvs_handle_t handle;
    if (nvs_open(kPrefsNamespace, NVS_READONLY, &handle) != ESP_OK) return std::nullopt;
    int32_t stored = 0;
    const bool found = nvs_get_i32(handle, "utc_offset", &stored) == ESP_OK;
    nvs_close(handle);
    if (!found || !hud::valid_utc_offset(stored)) return std::nullopt;
    return static_cast<int>(stored);
}

esp_err_t utc_offset_save(int minutes)
{
    nvs_handle_t handle;
    esp_err_t result = nvs_open(kPrefsNamespace, NVS_READWRITE, &handle);
    if (result != ESP_OK) return result;
    result = nvs_set_i32(handle, "utc_offset", minutes);
    if (result == ESP_OK) result = nvs_commit(handle);
    nvs_close(handle);
    return result;
}

std::optional<hud::Page> page_load()
{
    nvs_handle_t handle;
    if (nvs_open(kPrefsNamespace, NVS_READONLY, &handle) != ESP_OK) return std::nullopt;
    char stored[16] = {};
    size_t size = sizeof stored;
    const bool found = nvs_get_str(handle, "page", stored, &size) == ESP_OK;
    nvs_close(handle);
    if (!found) return std::nullopt;
    return hud::page_from_code(stored);
}

esp_err_t page_save(hud::Page page)
{
    nvs_handle_t handle;
    esp_err_t result = nvs_open(kPrefsNamespace, NVS_READWRITE, &handle);
    if (result != ESP_OK) return result;
    result = nvs_set_str(handle, "page", hud::page_code(page).c_str());
    if (result == ESP_OK) result = nvs_commit(handle);
    nvs_close(handle);
    return result;
}

hud::AgentChoice agents_load()
{
    nvs_handle_t handle;
    if (nvs_open(kPrefsNamespace, NVS_READONLY, &handle) != ESP_OK) return hud::AgentChoice{};
    char stored[128] = "";
    size_t size = sizeof stored;
    const bool found = nvs_get_str(handle, "agents", stored, &size) == ESP_OK;
    nvs_close(handle);
    return hud::decode_agents(found ? std::optional<std::string_view>(stored) : std::nullopt);
}

esp_err_t agents_save(const hud::AgentChoice &choice)
{
    nvs_handle_t handle;
    esp_err_t result = nvs_open(kPrefsNamespace, NVS_READWRITE, &handle);
    if (result != ESP_OK) return result;
    result = nvs_set_str(handle, "agents", hud::encode_agents(choice).c_str());
    if (result == ESP_OK) result = nvs_commit(handle);
    nvs_close(handle);
    return result;
}

std::optional<hud::City> city_load()
{
    nvs_handle_t handle;
    if (nvs_open(kPrefsNamespace, NVS_READONLY, &handle) != ESP_OK) return std::nullopt;
    char stored[96] = "";
    size_t size = sizeof stored;
    const bool found = nvs_get_str(handle, "city", stored, &size) == ESP_OK;
    nvs_close(handle);
    return found ? hud::decode_city(stored) : std::nullopt;
}

esp_err_t city_save(const hud::City &city)
{
    nvs_handle_t handle;
    esp_err_t result = nvs_open(kPrefsNamespace, NVS_READWRITE, &handle);
    if (result != ESP_OK) return result;
    result = nvs_set_str(handle, "city", hud::encode_city(city).c_str());
    if (result == ESP_OK) result = nvs_commit(handle);
    nvs_close(handle);
    return result;
}

esp_err_t city_erase()
{
    nvs_handle_t handle;
    esp_err_t result = nvs_open(kPrefsNamespace, NVS_READWRITE, &handle);
    if (result != ESP_OK) return result;
    result = nvs_erase_key(handle, "city");
    if (result == ESP_ERR_NVS_NOT_FOUND) result = ESP_OK;
    if (result == ESP_OK) result = nvs_commit(handle);
    nvs_close(handle);
    return result;
}

std::optional<hud::BatteryRun> battery_run_load()
{
    nvs_handle_t handle;
    if (nvs_open(kPrefsNamespace, NVS_READONLY, &handle) != ESP_OK) return std::nullopt;
    std::vector<uint8_t> bytes(24);
    size_t size = bytes.size();
    const bool found = nvs_get_blob(handle, "bat_run", bytes.data(), &size) == ESP_OK;
    nvs_close(handle);
    if (!found) return std::nullopt;
    bytes.resize(size);
    return hud::decode_battery_run(bytes);
}

esp_err_t battery_run_save(const hud::BatteryRun &run)
{
    nvs_handle_t handle;
    esp_err_t result = nvs_open(kPrefsNamespace, NVS_READWRITE, &handle);
    if (result != ESP_OK) return result;
    const std::vector<uint8_t> bytes = hud::encode_battery_run(run);
    result = nvs_set_blob(handle, "bat_run", bytes.data(), bytes.size());
    if (result == ESP_OK) result = nvs_commit(handle);
    nvs_close(handle);
    return result;
}

}  // namespace app
