#include "settings.h"

#include "nvs.h"
#include "nvs_flash.h"

namespace app {

namespace {

constexpr char kNamespace[] = "ahud";
constexpr char kPrefsNamespace[] = "ahud_prefs";

bool read(nvs_handle_t handle, const char *key, std::string &out)
{
    size_t size = 0;
    if (nvs_get_str(handle, key, nullptr, &size) != ESP_OK || size == 0) return false;
    out.resize(size);
    if (nvs_get_str(handle, key, out.data(), &size) != ESP_OK) return false;
    out.resize(size - 1);  // Drop the stored NUL.
    return true;
}

}  // namespace

esp_err_t settings_init()
{
    esp_err_t result = nvs_flash_init();
    if (result == ESP_ERR_NVS_NO_FREE_PAGES || result == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        result = nvs_flash_init();
    }
    return result;
}

bool settings_load(hud::Provision &p)
{
    nvs_handle_t handle;
    if (nvs_open(kNamespace, NVS_READONLY, &handle) != ESP_OK) return false;
    const bool ok = read(handle, "ssid", p.ssid) && read(handle, "psk", p.psk) &&
                    read(handle, "url", p.url) && read(handle, "token", p.token);
    nvs_close(handle);
    return ok && hud::check_provision(p).empty();
}

esp_err_t settings_save(const hud::Provision &p)
{
    nvs_handle_t handle;
    esp_err_t result = nvs_open(kNamespace, NVS_READWRITE, &handle);
    if (result != ESP_OK) return result;
    const char *keys[] = {"ssid", "psk", "url", "token"};
    const std::string *values[] = {&p.ssid, &p.psk, &p.url, &p.token};
    for (int i = 0; i < 4 && result == ESP_OK; ++i) {
        result = nvs_set_str(handle, keys[i], values[i]->c_str());
    }
    if (result == ESP_OK) result = nvs_commit(handle);
    nvs_close(handle);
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

}  // namespace app
