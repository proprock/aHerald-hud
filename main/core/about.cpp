#include "about.h"

#include <algorithm>
#include <cmath>

#include "text.h"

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
    if (!info.run.empty()) lines.push_back(info.run);
    return lines;
}

}  // namespace hud

namespace hud {

bool battery_run_update(std::optional<BatteryRun> &run, bool external, std::optional<int64_t> utc,
                        std::optional<int> mah)
{
    if (!utc || !mah) return false;
    const bool open = run && !run->end_utc;
    if (!external && !open) {
        run = BatteryRun{*utc, *mah, std::nullopt, std::nullopt};
        return true;
    }
    if (external && open) {
        run->end_utc = *utc;
        run->end_mah = *mah;
        return true;
    }
    return false;
}

std::string battery_run_line(const std::optional<BatteryRun> &run, int64_t now_utc,
                             std::optional<int> now_mah)
{
    if (!run) return {};
    const bool ended = run->end_utc.has_value();
    const int64_t seconds = std::max<int64_t>(0, (ended ? *run->end_utc : now_utc) - run->start_utc);
    const std::optional<int> mah = ended ? run->end_mah : now_mah;
    std::string line = std::string(ended ? "LAST " : "NOW ") + upper(format_duration(seconds));
    if (!mah) return line;
    const int used = *mah - run->start_mah;
    line += " " + std::to_string(used) + "MAH";
    if (seconds >= 60) {
        const double average = used * 3600.0 / static_cast<double>(seconds);
        line += " " + std::to_string(static_cast<int>(std::lround(average))) + "MA";
    }
    return line;
}

namespace {

std::string joined(std::vector<std::string>::const_iterator first,
                   std::vector<std::string>::const_iterator last)
{
    std::string line;
    for (auto it = first; it != last; ++it) {
        if (!line.empty()) line += std::string(" ") + kBullet + " ";
        line += *it;
    }
    return line;
}

}  // namespace

std::vector<std::string> about_page_lines(const FirmwareInfo &info, const std::vector<std::string> &links,
                                          bool wide)
{
    std::vector<std::string> lines = about_lines(info);
    if (wide) {
        const size_t battery = (info.current_ma ? 1 : 0) + (info.run.empty() ? 0 : 1);
        if (battery > 1) {
            const std::string one = joined(lines.end() - static_cast<long>(battery), lines.end());
            lines.resize(lines.size() - battery);
            lines.push_back(one);
        }
        if (!links.empty()) lines.push_back(joined(links.begin(), links.end()));
    } else {
        lines.insert(lines.end(), links.begin(), links.end());
    }
    return lines;
}

namespace {

constexpr size_t kRunBytes = 24;

void put(std::vector<uint8_t> &bytes, uint64_t value, int count)
{
    for (int i = 0; i < count; ++i) bytes.push_back(static_cast<uint8_t>(value >> (8 * i)));
}

uint64_t get(const std::vector<uint8_t> &bytes, size_t at, int count)
{
    uint64_t value = 0;
    for (int i = 0; i < count; ++i) value |= uint64_t{bytes[at + i]} << (8 * i);
    return value;
}

}  // namespace

// start_utc (8), start_mah (4), end_utc (8, 0 for none), end_mah (4, its sign bit set for none).
std::vector<uint8_t> encode_battery_run(const BatteryRun &run)
{
    std::vector<uint8_t> bytes;
    put(bytes, static_cast<uint64_t>(run.start_utc), 8);
    put(bytes, static_cast<uint32_t>(run.start_mah), 4);
    put(bytes, static_cast<uint64_t>(run.end_utc.value_or(0)), 8);
    put(bytes, run.end_mah ? static_cast<uint32_t>(*run.end_mah) : 0x80000000u, 4);
    return bytes;
}

std::optional<BatteryRun> decode_battery_run(const std::vector<uint8_t> &bytes)
{
    if (bytes.size() != kRunBytes) return std::nullopt;
    BatteryRun run;
    run.start_utc = static_cast<int64_t>(get(bytes, 0, 8));
    run.start_mah = static_cast<int32_t>(get(bytes, 8, 4));
    const auto end_utc = static_cast<int64_t>(get(bytes, 12, 8));
    const auto end_mah = static_cast<uint32_t>(get(bytes, 20, 4));
    if (end_utc != 0 && end_mah != 0x80000000u) {
        run.end_utc = end_utc;
        run.end_mah = static_cast<int32_t>(end_mah);
    }
    return run;
}

}  // namespace hud
