#include "diag.h"

#include <algorithm>
#include <cinttypes>
#include <cstdio>
#include <cstddef>
#include <cstring>
#include <limits>

#include "crc32.h"
#include "text.h"

namespace hud {

namespace {

constexpr uint32_t kPowerMagic = 0x50574C31;    // "PWL1"
constexpr uint32_t kProblemMagic = 0x50424C31;  // "PBL1"
constexpr uint32_t kEventMagic = 0x45564C31;    // "EVL1"

// The CRC of a store's bytes before its trailing crc field.
template <typename Store>
uint32_t crc_of(const Store &store)
{
    return crc32(reinterpret_cast<const uint8_t *>(&store), offsetof(Store, crc));
}

template <typename Store>
void seal(Store &store)
{
    store.crc = crc_of(store);
}

template <typename T>
T clamp_to(int64_t value)
{
    return static_cast<T>(std::clamp<int64_t>(value, std::numeric_limits<T>::min(), std::numeric_limits<T>::max()));
}

std::string json_text(std::string_view text)
{
    std::string out = "\"";
    for (char c : text) {
        if (c == '"' || c == '\\') out += '\\';
        if (static_cast<unsigned char>(c) < 0x20 || static_cast<unsigned char>(c) > 0x7e) c = '?';
        out += c;
    }
    return out + "\"";
}

std::string json_number(std::optional<int64_t> value)
{
    return value ? std::to_string(*value) : std::string("null");
}

std::string json_bool(bool value) { return value ? "true" : "false"; }

std::string row_json(const PowerRow &row)
{
    const int64_t values[] = {row.t,     int64_t{row.up_min} * 60, row.flags,   row.ma,     row.mah,
                              row.mv,    row.pct,                  row.still,   row.held,   row.wakes,
                              row.full,  row.partial,              row.polls,   row.failed, row.touch,
                              row.rssi};
    std::string out = "[";
    for (size_t i = 0; i < sizeof values / sizeof values[0]; ++i) {
        if (i > 0) out += ',';
        out += std::to_string(values[i]);
    }
    return out + "]";
}

}  // namespace

// --- the power log -----------------------------------------------------------------------------

namespace {

constexpr size_t kRowsPerPart = kPowerRows / kPowerParts;

uint32_t part_crc_of(const PowerStore &store, size_t part)
{
    return crc32(reinterpret_cast<const uint8_t *>(&store.rows[part * kRowsPerPart]), kRowsPerPart * sizeof(PowerRow));
}

void seal_power(PowerStore &store)
{
    for (size_t part = 0; part < kPowerParts; ++part) store.part_crc[part] = part_crc_of(store, part);
    seal(store);
}

}  // namespace

PowerLog::PowerLog(PowerStore &store) : store_(store)
{
    if (store_.magic != kPowerMagic) {
        cleared_ = "magic";
    } else if (store_.crc != crc_of(store_)) {
        std::string rows;
        for (size_t part = 0; part < kPowerParts; ++part) {
            if (store_.part_crc[part] == part_crc_of(store_, part)) continue;
            rows += (rows.empty() ? " " : ",") + std::to_string(part);
        }
        // Every part as sealed: the header or the parts' own sums were hit.
        cleared_ = rows.empty() ? "crc header" : "crc" + rows;
    } else if (store_.next >= kPowerRows || store_.count > kPowerRows) {
        cleared_ = "bounds";
    }
    if (!cleared_.empty()) {
        std::memset(static_cast<void *>(&store_), 0, sizeof store_);  // plain bytes in RTC memory
        store_.magic = kPowerMagic;
        seal_power(store_);
    }
}

void PowerLog::add(const PowerRow &row)
{
    store_.rows[store_.next] = row;
    store_.next = static_cast<uint16_t>((store_.next + 1) % kPowerRows);
    if (store_.count < kPowerRows) ++store_.count;
    seal_power(store_);
}

std::vector<PowerRow> PowerLog::oldest_first() const
{
    std::vector<PowerRow> rows;
    rows.reserve(store_.count);
    const size_t first = (store_.next + kPowerRows - store_.count) % kPowerRows;
    for (size_t i = 0; i < store_.count; ++i) rows.push_back(store_.rows[(first + i) % kPowerRows]);
    return rows;
}

PowerMeter::PowerMeter(int64_t local_ms) : start_ms_(local_ms), last_ms_(local_ms) {}

void PowerMeter::pass(int64_t local_ms, bool still)
{
    if (still_) still_ms_ += std::max<int64_t>(0, local_ms - last_ms_);
    last_ms_ = local_ms;
    still_ = still;
    ++wakes_;
}

bool PowerMeter::due(int64_t local_ms) const { return local_ms - start_ms_ >= kPowerPeriodMs; }

PowerRow PowerMeter::take(int64_t local_ms, const PowerReading &reading, bool sleeping)
{
    if (still_) still_ms_ += std::max<int64_t>(0, local_ms - last_ms_);
    last_ms_ = local_ms;
    const int64_t span = std::max<int64_t>(1, local_ms - start_ms_);
    const PowerTotals &now = reading.totals;
    PowerRow row{};
    row.t = reading.utc ? clamp_to<uint32_t>(*reading.utc) : 0;
    row.up_min = clamp_to<uint16_t>(local_ms / 60'000);
    row.ma = reading.ma ? clamp_to<int16_t>(*reading.ma) : 0;
    row.mah = reading.mah ? clamp_to<uint16_t>(*reading.mah) : 0;
    row.mv = reading.mv ? clamp_to<uint16_t>(*reading.mv) : 0;
    row.pct = clamp_to<uint8_t>(reading.percent);
    row.flags = static_cast<uint8_t>((reading.external ? kRowCable : 0) |
                                     (reading.external && reading.charging ? kRowCharging : 0) |
                                     (reading.rssi ? kRowJoined : 0) | (first_ ? kRowStart : 0) |
                                     (sleeping ? kRowSleep : 0));
    row.still = clamp_to<uint8_t>(still_ms_ * 100 / span);
    row.held = clamp_to<uint8_t>((now.held_ms - before_.held_ms) * 100 / span);
    row.wakes = clamp_to<uint16_t>(wakes_);
    row.full = clamp_to<uint8_t>(int64_t{now.full} - before_.full);
    row.partial = clamp_to<uint8_t>(int64_t{now.partial} - before_.partial);
    row.polls = clamp_to<uint8_t>(int64_t{now.polls} - before_.polls);
    row.failed = clamp_to<uint8_t>(int64_t{now.failed} - before_.failed);
    row.touch = clamp_to<uint8_t>(int64_t{now.touch} - before_.touch);
    row.rssi = reading.rssi ? clamp_to<int8_t>(*reading.rssi) : 0;
    start_ms_ = local_ms;
    still_ms_ = 0;
    wakes_ = 0;
    first_ = false;
    before_ = now;
    return row;
}

// --- the problem log ---------------------------------------------------------------------------

ProblemLog::ProblemLog(ProblemStore &store) : store_(store)
{
    if (store_.magic != kProblemMagic || store_.crc != crc_of(store_) || store_.next >= kStoredProblems ||
        store_.count > kStoredProblems) {
        std::memset(&store_, 0, sizeof store_);
        store_.magic = kProblemMagic;
    }
    ++store_.boot;
    seal(store_);
}

void ProblemLog::add(std::optional<int64_t> utc, int64_t local_ms, std::string_view what)
{
    StoredProblem &item = store_.items[store_.next];
    item.t = utc ? clamp_to<uint32_t>(*utc) : 0;
    item.up_s = clamp_to<uint32_t>(local_ms / 1000);
    item.boot = store_.boot;
    const std::string text = ascii_fold(what, kProblemChars);
    const size_t size = std::min(text.size(), kProblemChars);
    std::memset(item.what, 0, sizeof item.what);
    std::memcpy(item.what, text.data(), size);
    store_.next = static_cast<uint16_t>((store_.next + 1) % kStoredProblems);
    if (store_.count < kStoredProblems) ++store_.count;
    ++store_.total;
    seal(store_);
}

std::vector<LoggedProblem> ProblemLog::newest_first(std::optional<int64_t> utc, int64_t local_ms) const
{
    std::vector<LoggedProblem> kept;
    for (size_t i = 0; i < store_.count; ++i) {
        const StoredProblem &item = store_.items[(store_.next + kStoredProblems - 1 - i) % kStoredProblems];
        LoggedProblem problem;
        problem.what = std::string(item.what, strnlen(item.what, sizeof item.what));
        if (item.boot == store_.boot) {
            problem.ms = int64_t{item.up_s} * 1000;
        } else if (item.t != 0 && utc) {
            problem.ms = local_ms - (*utc - int64_t{item.t}) * 1000;
        } else {
            problem.known = false;
        }
        kept.push_back(std::move(problem));
    }
    return kept;
}

std::vector<std::pair<int64_t, std::string>> ProblemLog::oldest_first(std::optional<int64_t> utc,
                                                                      int64_t local_ms) const
{
    std::vector<std::pair<int64_t, std::string>> kept;
    const size_t first = (store_.next + kStoredProblems - store_.count) % kStoredProblems;
    for (size_t i = 0; i < store_.count; ++i) {
        const StoredProblem &item = store_.items[(first + i) % kStoredProblems];
        int64_t t = item.t;
        if (t == 0 && item.boot == store_.boot && utc) t = *utc - (local_ms / 1000 - int64_t{item.up_s});
        kept.emplace_back(t, std::string(item.what, strnlen(item.what, sizeof item.what)));
    }
    return kept;
}

size_t ProblemLog::total() const { return store_.total; }

// --- the debug log -----------------------------------------------------------------------------

EventLog::EventLog(EventHead &head, EventEntry *entries, size_t capacity) : head_(head), entries_(entries)
{
    if (head_.magic != kEventMagic || head_.crc != crc_of(head_) || head_.capacity != capacity ||
        head_.write >= capacity || head_.count > capacity || head_.next_seq == 0) {
        std::memset(&head_, 0, sizeof head_);
        head_.magic = kEventMagic;
        head_.capacity = static_cast<uint32_t>(capacity);
        head_.next_seq = 1;
    }
    ++head_.boot;
    seal(head_);
}

void EventLog::add(std::optional<int64_t> utc, int64_t local_ms, std::string_view text)
{
    if (head_.capacity == 0) return;
    EventEntry &entry = entries_[head_.write];
    std::memset(&entry, 0, sizeof entry);
    entry.seq = head_.next_seq;
    entry.t = utc ? clamp_to<uint32_t>(*utc) : 0;
    entry.up_ms = clamp_to<uint32_t>(local_ms);
    entry.boot = head_.boot;
    const std::string folded = ascii_fold(text, kEventChars - 1);
    std::memcpy(entry.text, folded.data(), std::min(folded.size(), kEventChars - 1));
    seal(entry);
    head_.write = (head_.write + 1) % head_.capacity;
    if (head_.count < head_.capacity) ++head_.count;
    ++head_.next_seq;
    seal(head_);
}

EventPage EventLog::page(uint64_t from, size_t most) const
{
    EventPage page;
    page.first = head_.next_seq - head_.count;
    page.next = head_.next_seq;
    const uint64_t start = std::max<uint64_t>(from, page.first);
    if (start >= head_.next_seq) return page;
    const size_t oldest = (head_.write + head_.capacity - head_.count) % head_.capacity;
    for (uint64_t seq = start; seq < head_.next_seq; ++seq) {
        if (page.events.size() >= most) {
            page.next = static_cast<uint32_t>(seq);
            page.more = true;
            break;
        }
        const EventEntry &entry = entries_[(oldest + (seq - page.first)) % head_.capacity];
        if (entry.crc != crc_of(entry) || entry.seq != seq) continue;
        EventEntry copy = entry;
        copy.text[kEventChars - 1] = '\0';
        page.events.push_back(copy);
    }
    return page;
}

// --- the gauge's current on battery (HUD-064) ---------------------------------------------------

std::string CurrentWatch::update(int64_t local_ms, bool external, std::optional<int> ma, std::optional<int> mah)
{
    const auto lasted = [&] {
        return std::to_string((local_ms - since_ms_) / 60'000) + " min, peak " + std::to_string(-peak_);
    };
    if (external) {
        if (!high_) return {};
        high_ = false;
        return "current back: cable after " + lasted();
    }
    if (!ma) return {};
    const int draw = -*ma;
    const std::string charge = mah ? std::to_string(*mah) : std::string("?");
    if (!high_) {
        if (draw < kCurrentHighMa) return {};
        high_ = true;
        since_ms_ = logged_ms_ = local_ms;
        peak_ = draw;
        start_mah_ = mah;
        return "current high: " + std::to_string(*ma) + " mA, " + charge + " mAh";
    }
    peak_ = std::max(peak_, draw);
    if (draw < kCurrentBackMa) {
        high_ = false;
        std::string text = "current back: " + std::to_string(*ma) + " mA after " + lasted();
        if (start_mah_ && mah) text += ", " + std::to_string(*start_mah_ - *mah) + " mAh";
        return text;
    }
    if (local_ms - logged_ms_ < kCurrentRepeatMs) return {};
    logged_ms_ = local_ms;
    return "current: " + std::to_string(*ma) + " mA, " + charge + " mAh";
}

std::vector<std::string> log_records(uint32_t id, const EventPage &page)
{
    // A part's head with its id, numbers and the page's fields takes under 128 bytes.
    std::vector<std::string> bodies;
    std::string events;
    for (const EventEntry &e : page.events) {
        const std::string one = "[" + std::to_string(e.seq) + "," + std::to_string(e.t) + "," +
                                std::to_string(e.up_ms) + "," + std::to_string(e.boot) + "," +
                                json_text(std::string_view(e.text, strnlen(e.text, kEventChars))) + "]";
        if (!events.empty() && events.size() + one.size() + 1 + 128 > kDiagRecordBytes) {
            bodies.push_back(events);
            events.clear();
        }
        if (!events.empty()) events += ',';
        events += one;
    }
    bodies.push_back(events);
    std::vector<std::string> records;
    const std::string of = std::to_string(bodies.size());
    for (size_t part = 0; part < bodies.size(); ++part) {
        std::string head = "{\"log\":{\"id\":" + std::to_string(id) + ",\"part\":" + std::to_string(part) +
                           ",\"of\":" + of;
        if (part == 0) {
            head += ",\"first\":" + std::to_string(page.first) + ",\"next\":" + std::to_string(page.next) +
                    ",\"more\":" + json_bool(page.more);
        }
        records.push_back(head + ",\"events\":[" + bodies[part] + "]}}");
    }
    return records;
}

// --- the answer --------------------------------------------------------------------------------

std::vector<std::string> diag_records(const DiagInput &input)
{
    const DebugInfo &info = input.info;
    std::vector<std::string> bodies;
    bodies.push_back(
        "\"system\":{\"fw\":" + json_text(input.fw) + ",\"reset\":" + json_text(input.reset) +
        ",\"uptime_s\":" + std::to_string(info.uptime_ms / 1000) + ",\"heap_k\":" + std::to_string(info.heap_k) +
        ",\"heap_min_k\":" + std::to_string(info.heap_min_k) + ",\"psram_k\":" + std::to_string(info.psram_k) +
        // The main task's stack when known (HUD-071, AH-371).
        (info.stack_used >= 0 ? ",\"stack_used\":" + std::to_string(info.stack_used) +
                                    ",\"stack_size\":" + std::to_string(info.stack_size)
                              : std::string()) +
        ",\"refreshes_full\":" + std::to_string(info.full_refreshes) +
        ",\"refreshes_partial\":" + std::to_string(info.partial_refreshes) + "},\"battery\":{\"percent\":" +
        std::to_string(info.percent) + ",\"mv\":" + json_number(info.mv) + ",\"ma\":" + json_number(info.ma) +
        ",\"external\":" + json_bool(info.external) + ",\"charging\":" + json_bool(info.external && info.charging) +
        ",\"run\":" + json_text(info.run) + "},\"link\":{\"link\":" + json_text(input.link) +
        ",\"token\":" + json_bool(input.token) + ",\"rssi\":" + json_number(info.rssi) + ",\"poll_age_s\":" +
        json_number(info.poll_ms ? std::optional<int64_t>((input.local_ms - *info.poll_ms) / 1000) : std::nullopt) +
        "},\"power_fields\":[\"t\",\"up\",\"flags\",\"ma\",\"mah\",\"mv\",\"pct\",\"still\",\"held\",\"wakes\","
        "\"full\",\"partial\",\"polls\",\"failed\",\"touch\",\"rssi\"]");
    std::string problems = "\"problems_total\":" + std::to_string(input.problems_total) + ",\"problems\":[";
    for (size_t i = 0; i < input.problems.size(); ++i) {
        if (i > 0) problems += ',';
        problems += "[" + std::to_string(input.problems[i].first) + "," + json_text(input.problems[i].second) + "]";
    }
    bodies.push_back(problems + "]");
    // The rows in as many parts as they need; a part's head and tail take under 64 bytes.
    std::string rows;
    auto close = [&] {
        bodies.push_back("\"power\":[" + rows + "]");
        rows.clear();
    };
    for (const PowerRow &row : input.rows) {
        const std::string one = row_json(row);
        if (!rows.empty() && rows.size() + one.size() + 1 + 64 > kDiagRecordBytes) close();
        if (!rows.empty()) rows += ',';
        rows += one;
    }
    close();
    std::vector<std::string> records;
    const std::string of = std::to_string(bodies.size());
    for (size_t part = 0; part < bodies.size(); ++part) {
        records.push_back("{\"diag\":{\"id\":" + std::to_string(input.id) + ",\"part\":" + std::to_string(part) +
                          ",\"of\":" + of + "," + bodies[part] + "}}");
    }
    return records;
}

namespace {

uint16_t pattern_word(size_t index)
{
    return static_cast<uint16_t>(index + 1);
}

}  // namespace

void fill_pattern(uint8_t *bytes, size_t size)
{
    for (size_t i = 0; i + 1 < size; i += 2) {
        const uint16_t word = pattern_word(i / 2);
        bytes[i] = static_cast<uint8_t>(word & 0xFF);
        bytes[i + 1] = static_cast<uint8_t>(word >> 8);
    }
}

PatternDamage pattern_damage(const uint8_t *bytes, size_t size)
{
    PatternDamage damage;
    bool in_run = false;
    for (size_t i = 0; i + 1 < size; i += 2) {
        const uint16_t found = static_cast<uint16_t>(bytes[i] | (bytes[i + 1] << 8));
        if (found == pattern_word(i / 2)) {
            in_run = false;
            continue;
        }
        ++damage.bad_words;
        if (!in_run) damage.runs.push_back({i, i + 1, found});
        damage.runs.back().last = i + 1;
        in_run = true;
    }
    return damage;
}

std::string core_dump_line(std::string_view task, uint32_t pc, uint32_t cause)
{
    // The cause and the PC first, so a long task name is what a problem record cuts.
    char head[48];
    std::snprintf(head, sizeof head, "dump: cause %" PRIu32 " pc %08" PRIx32 " ", cause, pc);
    std::string line = head;
    line.append(task.substr(0, 15));
    if (line.size() > kProblemChars) line.resize(kProblemChars);
    return line;
}

}  // namespace hud
