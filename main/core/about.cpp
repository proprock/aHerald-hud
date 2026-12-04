#include "about.h"

namespace hud {

namespace {

constexpr uint32_t kKiB = 1024;
constexpr uint32_t kMiB = 1024 * 1024;

}  // namespace

std::string format_size(uint32_t bytes)
{
    if (bytes < kKiB) return std::to_string(bytes) + "B";
    const uint64_t kib = (uint64_t{bytes} + kKiB / 2) / kKiB;
    if (kib < kKiB) return std::to_string(kib) + "K";
    const uint64_t tenths = (uint64_t{bytes} * 10 + kMiB / 2) / kMiB;
    if (tenths % 10 == 0) return std::to_string(tenths / 10) + "M";
    return std::to_string(tenths / 10) + "." + std::to_string(tenths % 10) + "M";
}

std::string about_hint(const FirmwareInfo &info)
{
    return info.version;
}

std::vector<std::string> about_lines(const FirmwareInfo &info)
{
    std::vector<std::string> lines{"VERSION " + (info.version.empty() ? std::string("?") : info.version)};
    if (!info.date.empty()) lines.push_back(info.date + " UTC");
    if (info.app_partition > 0 && info.app_size <= info.app_partition) {
        lines.push_back("APP " + format_size(info.app_size) + " OF " + format_size(info.app_partition));
        lines.push_back(format_size(info.app_partition - info.app_size) + " FREE");
    } else {
        lines.push_back("APP SIZE UNKNOWN");
    }
    if (info.nvs_total > 0) {
        const uint64_t percent = (uint64_t{info.nvs_used} * 100 + info.nvs_total / 2) / info.nvs_total;
        lines.push_back("NVS " + std::to_string(percent) + "% USED");
    } else {
        lines.push_back("NVS UNKNOWN");
    }
    if (info.current_ma) {
        const int ma = *info.current_ma;
        lines.push_back("BATTERY " + std::string(ma > 0 ? "+" : "") + std::to_string(ma) + " MA");
    }
    return lines;
}

}  // namespace hud

namespace hud {

bool battery_run_update(std::optional<BatteryRun> &, bool, std::optional<int64_t>, std::optional<int>)
{
    return false;
}

std::string battery_run_line(const std::optional<BatteryRun> &, int64_t, std::optional<int>)
{
    return {};
}

std::vector<uint8_t> encode_battery_run(const BatteryRun &)
{
    return {};
}

std::optional<BatteryRun> decode_battery_run(const std::vector<uint8_t> &)
{
    return std::nullopt;
}

}  // namespace hud
