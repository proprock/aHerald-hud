#pragma once

// Diagnostics over USB (HUD-059, aHerald's AH-367): the power log of five-minute rows and the
// problem log, both kept in plain stores the device places in RTC memory so they outlive deep sleep
// and restarts other than a power loss, and the `diag` answer that sends them with the system's,
// the battery's and the link's state. Never the Wi-Fi password, the HUD token, aHerald's URL or
// snapshot content: the glue names what reaches them. Pure.

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "debug.h"

namespace hud {

// --- the power log -----------------------------------------------------------------------------

// One period of about kPowerPeriodMs, closed at `t`.
// Plain data with no default member initialisers: a constructor would clear the stores in RTC
// memory at every start (HUD-059). Make one with PowerRow{}.
struct PowerRow {
    uint32_t t;         // Unix seconds at its end; 0 while the clock is unknown
    uint16_t up_min;    // minutes since that boot
    int16_t ma;         // the gauge's average current, negative while it discharges; 0 unknown
    uint16_t mah;       // the gauge's remaining capacity; 0 unknown
    uint16_t mv;        // the battery's voltage; 0 unknown
    uint16_t wakes;     // times the display loop woke
    uint8_t flags;      // kRow* below
    uint8_t pct;        // the charge, %
    uint8_t still;      // % of the period lying still
    uint8_t held;       // % of the period with the CPU held awake (refresh, beep)
    uint8_t full;       // panel refreshes, full and partial, up to 255 each
    uint8_t partial;
    uint8_t polls;      // polls aHerald answered, and those it did not
    uint8_t failed;
    uint8_t touch;      // touch interrupts, up to 255
    int8_t rssi;        // dBm at its end while joined; 0 not joined
};

constexpr uint8_t kRowCable = 1;     // on the cable at its end
constexpr uint8_t kRowCharging = 2;  // eco charge let it charge
constexpr uint8_t kRowJoined = 4;    // Wi-Fi joined at its end
constexpr uint8_t kRowStart = 8;     // the first row after a start
constexpr uint8_t kRowSleep = 16;    // the last row before deep sleep

constexpr size_t kPowerRows = 288;  // 24 hours of five-minute rows
constexpr size_t kPowerParts = 8;
constexpr int64_t kPowerPeriodMs = 5 * 60 * 1000;

// The power log's store; plain data so it can live in RTC memory, checked by its CRC.
struct PowerStore {
    uint32_t magic;
    uint16_t next;
    uint16_t count;
    PowerRow rows[kPowerRows];
    uint32_t part_crc[kPowerParts];  // of each kPowerRows / kPowerParts rows, to place damage
    uint32_t crc;
};

// The rows kept in a store, the latest kPowerRows. Opening a store that does not hold a log (after
// a power loss, or damaged) clears it.
class PowerLog {
public:
    explicit PowerLog(PowerStore &store);
    void add(const PowerRow &row);
    std::vector<PowerRow> oldest_first() const;
    // Why opening the store cleared it: "magic" (it held nothing of ours), "crc 0,5" (damaged in
    // those parts of 36 rows, part N holding rows 36N to 36N+35) or "crc header", "bounds", or ""
    // when it kept its rows.
    const std::string &cleared() const { return cleared_; }

private:
    PowerStore &store_;
    std::string cleared_;
};

// The totals since boot the glue counts, of which each row takes its period's share.
struct PowerTotals {
    int64_t held_ms = 0;
    uint32_t polls = 0;
    uint32_t failed = 0;
    uint32_t touch = 0;
    uint32_t full = 0;
    uint32_t partial = 0;
};

// What the glue reads when a period closes.
struct PowerReading {
    std::optional<int64_t> utc;  // seconds
    std::optional<int> ma;
    std::optional<int> mah;
    std::optional<int> mv;
    int percent = -1;
    bool external = false;
    bool charging = false;
    std::optional<int> rssi;  // while joined
    PowerTotals totals;
};

// One period being measured: the display loop's wakes and how long the device lay still.
class PowerMeter {
public:
    explicit PowerMeter(int64_t local_ms);
    // A wake of the display loop; `still` holds from now until the next pass.
    void pass(int64_t local_ms, bool still);
    // Whether the period is over.
    bool due(int64_t local_ms) const;
    // Closes the period at `local_ms` into a row and starts the next; `sleeping` marks the last
    // row before deep sleep.
    PowerRow take(int64_t local_ms, const PowerReading &reading, bool sleeping = false);

private:
    int64_t start_ms_;
    int64_t last_ms_;
    bool still_ = false;
    int64_t still_ms_ = 0;
    uint32_t wakes_ = 0;
    bool first_ = true;
    PowerTotals before_;
};

// --- the gauge's current on battery, for the debug log (HUD-064) ------------------------------

// A draw from this many mA on battery starts a spike; it ends below kCurrentBackMa.
constexpr int kCurrentHighMa = 150;
constexpr int kCurrentBackMa = 120;
// While a spike lasts, a reading is logged at most this often.
constexpr int64_t kCurrentRepeatMs = 50'000;

// Watches the gauge's average current, read about once a minute, for draws the power log's
// five-minute rows only show as an average: the start of a spike, its readings while it lasts and
// its end with how long it took, its peak and the charge it used.
class CurrentWatch {
public:
    // A reading at `local_ms`; the event to log, or an empty string.
    std::string update(int64_t local_ms, bool external, std::optional<int> ma, std::optional<int> mah);

private:
    bool high_ = false;
    int64_t since_ms_ = 0;
    int64_t logged_ms_ = 0;
    int peak_ = 0;
    std::optional<int> start_mah_;
};

// --- a pattern over RTC memory across deep sleep (HUD-059) ------------------------------------

// Fills `size` bytes with 16-bit words counting up from 1, little-endian: 01 00 02 00 03 00 ...
void fill_pattern(uint8_t *bytes, size_t size);

// What changed in a pattern: the words that differ, and their runs as byte offsets.
struct PatternDamage {
    size_t bad_words = 0;
    struct Run {
        size_t first = 0;  // byte offset of the run's first word
        size_t last = 0;   // and of its last byte
        uint16_t found = 0;  // the first word found in it
    };
    std::vector<Run> runs;
};
PatternDamage pattern_damage(const uint8_t *bytes, size_t size);

// --- the problem log ---------------------------------------------------------------------------

constexpr size_t kStoredProblems = 20;
constexpr size_t kProblemChars = 38;  // a problem's text is cut to this

struct StoredProblem {
    uint32_t t;     // Unix seconds; 0 while the clock was unknown
    uint32_t up_s;  // seconds since its boot
    uint8_t boot;   // which boot it came in, counted round
    char what[kProblemChars + 1];
};

// The problem log's store, as PowerStore.
struct ProblemStore {
    uint32_t magic;
    uint32_t total;
    uint16_t next;
    uint16_t count;
    uint8_t boot;
    uint8_t pad[3];
    StoredProblem items[kStoredProblems];
    uint32_t crc;
};

// The latest kStoredProblems problems through restarts. Opening the store counts a boot; one that
// does not hold a log is cleared.
class ProblemLog {
public:
    explicit ProblemLog(ProblemStore &store);
    // A problem at `local_ms` since this boot, and at `utc` seconds when the clock is known; its
    // text is folded to ASCII and cut.
    void add(std::optional<int64_t> utc, int64_t local_ms, std::string_view what);
    // The kept problems, the newest first, placed on this boot's millisecond counter for the
    // debug pages; one from an earlier boot without a time is left without one.
    std::vector<LoggedProblem> newest_first(std::optional<int64_t> utc, int64_t local_ms) const;
    // The kept problems, the oldest first, as Unix seconds (0 unknown) and text.
    std::vector<std::pair<int64_t, std::string>> oldest_first(std::optional<int64_t> utc, int64_t local_ms) const;
    // How many were added since the log was cleared, also those it let go.
    size_t total() const;

private:
    ProblemStore &store_;
};

// --- the debug log ------------------------------------------------------------------------------

// The debug log (HUD-059): events in ordinary memory (PSRAM on the device), kept through a restart
// but not through deep sleep or a power loss, read only over USB page by page. Never a password, a
// token, a URL, a network's name or snapshot content.
constexpr size_t kEventChars = 59;

struct EventEntry {
    uint32_t seq;    // from 1, counting on through restarts
    uint32_t t;      // Unix seconds; 0 while the clock is unknown
    uint32_t up_ms;  // milliseconds since its boot
    uint8_t boot;    // which boot, counted round
    char text[kEventChars];
    uint32_t crc;    // of the entry before it
};

struct EventHead {
    uint32_t magic;
    uint32_t capacity;
    uint32_t next_seq;
    uint32_t write;
    uint32_t count;
    uint8_t boot;
    uint8_t pad[3];
    uint32_t crc;
};

// A page of the debug log: the oldest event kept, the number after the last one in it, whether
// more follow, and its events, the oldest first.
struct EventPage {
    uint32_t first = 0;
    uint32_t next = 0;
    bool more = false;
    std::vector<EventEntry> events;
};

class EventLog {
public:
    // Opens the log in `entries` (capacity of them) with its head: one that does not hold this log
    // is cleared. Counts a boot.
    EventLog(EventHead &head, EventEntry *entries, size_t capacity);
    void add(std::optional<int64_t> utc, int64_t local_ms, std::string_view text);
    // The events from `from` on, at most `most`; a damaged entry is left out.
    EventPage page(uint64_t from, size_t most) const;

private:
    EventHead &head_;
    EventEntry *entries_;
};

// The most events one page sends: its records stay within kLogParts.
constexpr size_t kLogPageEvents = 320;
constexpr size_t kLogParts = 16;

// The answer to `{"log":{"id","from"}}`: `{"log":{"id","part","of",...}}` records, each at most
// kDiagRecordBytes.
std::vector<std::string> log_records(uint32_t id, const EventPage &page);

// --- the answer --------------------------------------------------------------------------------

// The longest record of the answer, so its frame fits aHerald's 4096-byte line.
constexpr size_t kDiagRecordBytes = 3800;

struct DiagInput {
    uint32_t id = 0;
    std::string fw;
    std::string reset;  // power_on, software, panic, watchdog, deep_sleep, brownout or other
    DebugInfo info;     // the system, the battery and the link, as the debug pages read them
    std::string link;   // usb, wifi or none
    bool token = false;
    int64_t local_ms = 0;
    std::vector<std::pair<int64_t, std::string>> problems;  // the oldest first
    size_t problems_total = 0;
    std::vector<PowerRow> rows;  // the oldest first
};

// The answer's records, `{"diag":{"id","part","of",...}}`, each at most kDiagRecordBytes.
std::vector<std::string> diag_records(const DiagInput &input);

// The problem line a start logs for a core dump (HUD-082, HUD-085): "dump: cause N pc PC task",
// cut to a problem record, of which the task's name is what goes.
std::string core_dump_line(std::string_view task, uint32_t pc, uint32_t cause);

}  // namespace hud
