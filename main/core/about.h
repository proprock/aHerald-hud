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
    std::string run;  // battery_run_line() for the last run on battery; empty for none (HUD-043)
};

// A run on battery (HUD-043): from the cable going to its coming back, by the RTC's UTC seconds and
// the fuel gauge's remaining charge (mAh); the end is empty while it goes on.
struct BatteryRun {
    int64_t start_utc = 0;
    int start_mah = 0;
    std::optional<int64_t> end_utc;
    std::optional<int> end_mah;
};

// Starts a run when the device is seen on battery without an open one, ends the open one when it is
// seen on the cable; needs both readings. True when `run` changed (to be saved).
bool battery_run_update(std::optional<BatteryRun> &run, bool external, std::optional<int64_t> utc,
                        std::optional<int> mah);
// "NOW 2H10M -54MAH -25MA" while it goes on (measured to now), "LAST ..." once it ended: how long,
// the charge used and the average current; the charge only with a reading, the average from a
// minute on; empty without a run. Short enough for the larger font in portrait.
std::string battery_run_line(const std::optional<BatteryRun> &run, int64_t now_utc,
                             std::optional<int> now_mah);
// The About page's lines (HUD-048): about_lines(), then `links` (link_lines()). Standing wide, the
// battery's lines become one, and the links one, their parts joined by " · " (kBullet) as on the
// Weather page; standing tall each keeps its own line.
std::vector<std::string> about_page_lines(const FirmwareInfo &info, const std::vector<std::string> &links,
                                          bool wide);

// For NVS: 24 bytes, little-endian; anything else decodes as no run.
std::vector<uint8_t> encode_battery_run(const BatteryRun &run);
std::optional<BatteryRun> decode_battery_run(const std::vector<uint8_t> &bytes);

// Bytes in binary units: "512B", "277K" (rounded), "1.2M" (to a tenth, "2M" when whole).
std::string format_size(uint32_t bytes);

// The hint on Home's About tile: "VERSION 0.2.0"; empty without a version.
std::string about_hint(const FirmwareInfo &info);

// The About page's lines under its title: the version, the date, the app partition, its free room,
// how full NVS is and the battery's current.
std::vector<std::string> about_lines(const FirmwareInfo &info);

}  // namespace hud
