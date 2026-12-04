#pragma once

// The About page (HUD-023): which firmware this is and how full its flash is. Pure; the device glue
// fills FirmwareInfo at boot.

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace hud {

struct FirmwareInfo {
    std::string version;         // "0.2.0"
    std::string date;            // the commit's, "2026-12-04 09:32" in UTC; empty when unknown
    uint32_t app_size = 0;       // the running image's bytes; 0 when unknown
    uint32_t app_partition = 0;  // its partition's bytes; 0 when unknown
    uint32_t nvs_used = 0;       // NVS entries in use, of nvs_total; nvs_total 0 when unknown
    uint32_t nvs_total = 0;
    // The battery's average current from the fuel gauge, mA: negative drawn, positive charging;
    // empty when there is no reading (HUD-043). Not firmware, but About is where it is shown.
    std::optional<int> current_ma;
};

// Bytes in binary units: "512B", "277K" (rounded), "1.2M" (to a tenth, "2M" when whole).
std::string format_size(uint32_t bytes);

// The hint on Home's About tile: "VERSION 0.2.0"; empty without a version.
std::string about_hint(const FirmwareInfo &info);

// The About page's lines under its title: the version, the date, the app partition, its free room,
// how full NVS is and the battery's current.
std::vector<std::string> about_lines(const FirmwareInfo &info);

}  // namespace hud
