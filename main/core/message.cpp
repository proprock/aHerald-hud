#include "message.h"

#include "clock.h"
#include "show.h"

#include <cmath>
#include <cstring>
#include <memory>

#include "cJSON.h"

namespace hud {

namespace {

using Json = std::unique_ptr<cJSON, decltype(&cJSON_Delete)>;

bool read_int(const cJSON *object, const char *name, int64_t &out)
{
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(object, name);
    if (!cJSON_IsNumber(item) || !std::isfinite(item->valuedouble) ||
        item->valuedouble != std::floor(item->valuedouble)) {
        return false;
    }
    out = static_cast<int64_t>(item->valuedouble);
    return true;
}

bool read_string(const cJSON *object, const char *name, std::string &out)
{
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(object, name);
    if (!cJSON_IsString(item) || item->valuestring == nullptr) return false;
    out = item->valuestring;
    return true;
}

bool parse_state(const std::string &text, State &state)
{
    if (text == "working") state = State::Working;
    else if (text == "needs_you") state = State::NeedsYou;
    else if (text == "done") state = State::Done;
    else if (text == "idle") state = State::Idle;
    else return false;
    return true;
}

bool parse_window(const cJSON *quota, const char *name, Window &window)
{
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(quota, name);
    if (item == nullptr) return true;
    if (!cJSON_IsObject(item)) return false;
    int64_t used = 0;
    if (!read_int(item, "used", used) || used < 0 || used > 100) return false;
    window.present = true;
    window.used = static_cast<int>(used);
    window.has_resets = read_int(item, "resets", window.resets);
    return true;
}

void parse_spend(const cJSON *quota, Spend &spend)
{
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(quota, "spend");
    Spend parsed;
    if (!cJSON_IsObject(item) || !read_string(item, "kind", parsed.kind) ||
        !read_string(item, "plan", parsed.plan) || !read_string(item, "used", parsed.used) ||
        !read_string(item, "limit", parsed.limit)) {
        return;
    }
    read_string(item, "currency", parsed.currency);
    const cJSON *percent = cJSON_GetObjectItemCaseSensitive(item, "percent");
    if (cJSON_IsNumber(percent) && percent->valuedouble >= 0) {
        parsed.has_percent = true;
        parsed.percent = percent->valuedouble;
    }
    parsed.present = true;
    spend = std::move(parsed);
}

Message parse_snapshot(const cJSON *root)
{
    Message message;
    int64_t v = 0;
    if (!read_int(root, "v", v)) return message;
    if (v != kProtocolVersion) {
        message.kind = Kind::UnknownVersion;
        return message;
    }
    Snapshot &snapshot = message.snapshot;
    int64_t rev = 0;
    int64_t stale_after = 0;
    if (!read_int(root, "rev", rev) || rev < 0 || !read_int(root, "now", snapshot.now) ||
        !read_int(root, "stale_after", stale_after) || stale_after <= 0) {
        return message;
    }
    snapshot.rev = static_cast<uint64_t>(rev);
    snapshot.stale_after = static_cast<uint32_t>(stale_after);
    int64_t more = 0;
    if (read_int(root, "more", more) && more > 0) snapshot.more = static_cast<uint32_t>(more);
    int64_t offset = 0;
    if (read_int(root, "utc_offset", offset) && valid_utc_offset(offset)) {
        snapshot.utc_offset = static_cast<int>(offset);
    }

    const cJSON *sessions = cJSON_GetObjectItemCaseSensitive(root, "sessions");
    if (!cJSON_IsArray(sessions)) return message;
    const cJSON *item = nullptr;
    cJSON_ArrayForEach(item, sessions) {
        Session session;
        std::string state;
        if (!cJSON_IsObject(item) || !read_string(item, "id", session.id) ||
            !read_string(item, "harness", session.harness) ||
            !read_string(item, "state", state) || !read_int(item, "since", session.since)) {
            return message;
        }
        read_string(item, "name", session.name);
        read_string(item, "folder", session.folder);
        session.dismissed = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(item, "dismissed"));
        if (!parse_state(state, session.state)) continue;
        snapshot.sessions.push_back(std::move(session));
    }

    const cJSON *usage = cJSON_GetObjectItemCaseSensitive(root, "usage");
    if (!cJSON_IsObject(usage)) return message;
    cJSON_ArrayForEach(item, usage) {
        Quota quota;
        quota.agent = item->string != nullptr ? item->string : "";
        if (!cJSON_IsObject(item) || !parse_window(item, "five_hour", quota.five_hour) ||
            !parse_window(item, "seven_day", quota.seven_day)) {
            return message;
        }
        // Optional, from aHerald 0.21: a malformed one is left out rather than the snapshot.
        read_string(item, "status", quota.status);
        parse_spend(item, quota.spend);
        snapshot.usage.push_back(std::move(quota));
    }
    std::string display;
    snapshot.show_remaining = read_string(root, "usage_display", display) && display == "remain";
    message.kind = Kind::Snapshot;
    return message;
}

Message parse_provision(const cJSON *record)
{
    Message message;
    if (!cJSON_IsObject(record)) return message;
    Provision &p = message.provision;
    if (!read_string(record, "ssid", p.ssid) || !read_string(record, "psk", p.psk) ||
        !read_string(record, "url", p.url) || !read_string(record, "token", p.token)) {
        return message;
    }
    message.kind = Kind::Provision;
    return message;
}

bool is_hex(const std::string &text)
{
    for (char c : text) {
        const bool digit = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') ||
                           (c >= 'A' && c <= 'F');
        if (!digit) return false;
    }
    return true;
}

size_t utf8_chars(const std::string &text)
{
    size_t count = 0;
    for (unsigned char c : text) {
        if ((c & 0xC0) != 0x80) ++count;
    }
    return count;
}

// A request to show a page (HUD-019): `id` is required, the rest is taken when it is known.
Message parse_show(const cJSON *root, const cJSON *show)
{
    Message message;
    int64_t id = 0;
    if (cJSON_GetArraySize(root) != 1 || !cJSON_IsObject(show) || !read_int(show, "id", id) ||
        id < 1 || id > 0xFFFFFFFF) {
        return message;
    }
    message.kind = Kind::Show;
    message.show.id = static_cast<uint32_t>(id);
    std::string text;
    if (read_string(show, "page", text)) message.show.page = page_named(text);
    int64_t view = 0;
    if (read_int(show, "view", view) && view >= 0 && view <= 255) {
        message.show.view = static_cast<int>(view);
    }
    if (read_string(show, "orientation", text)) {
        if (text == "landscape") message.show.layout = Layout::Landscape;
        else if (text == "portrait") message.show.layout = Layout::Portrait;
        else if (text == "auto") message.show.layout = Layout::Auto;
    }
    return message;
}

}  // namespace

Message parse_message(std::string_view json)
{
    Message message;
    if (json.size() > kMaxSnapshotBytes) return message;
    Json root(cJSON_ParseWithLength(json.data(), json.size()), cJSON_Delete);
    if (!root || !cJSON_IsObject(root.get())) return message;
    if (const cJSON *record = cJSON_GetObjectItemCaseSensitive(root.get(), "provision")) {
        return parse_provision(record);
    }
    // The saved networks (HUD-034, aHerald's AH-356): the list, or one to forget.
    if (const cJSON *networks = cJSON_GetObjectItemCaseSensitive(root.get(), "networks")) {
        if (cJSON_IsObject(networks)) message.kind = Kind::Networks;
        return message;
    }
    if (const cJSON *forget = cJSON_GetObjectItemCaseSensitive(root.get(), "forget")) {
        if (cJSON_IsObject(forget) && read_string(forget, "ssid", message.forget_ssid) &&
            !message.forget_ssid.empty() && message.forget_ssid.size() <= 32) {
            message.kind = Kind::Forget;
        }
        return message;
    }
    if (const cJSON *show = cJSON_GetObjectItemCaseSensitive(root.get(), "show")) {
        return parse_show(root.get(), show);
    }
    // Diagnostics over USB (HUD-059, aHerald's AH-367): a whole id and nothing else.
    if (const cJSON *diag = cJSON_GetObjectItemCaseSensitive(root.get(), "diag")) {
        int64_t id = 0;
        if (cJSON_GetArraySize(root.get()) == 1 && cJSON_IsObject(diag) && cJSON_GetArraySize(diag) == 1 &&
            read_int(diag, "id", id) && id >= 1 && id <= 0xFFFFFFFF) {
            message.kind = Kind::Diag;
            message.diag_id = static_cast<uint32_t>(id);
        }
        return message;
    }
    // A page of the debug log (HUD-059): a whole id, a whole first number and nothing else.
    if (const cJSON *log = cJSON_GetObjectItemCaseSensitive(root.get(), "log")) {
        int64_t id = 0;
        const cJSON *from = cJSON_GetObjectItemCaseSensitive(log, "from");
        if (cJSON_GetArraySize(root.get()) == 1 && cJSON_IsObject(log) && cJSON_GetArraySize(log) == 2 &&
            read_int(log, "id", id) && id >= 1 && id <= 0xFFFFFFFF && cJSON_IsNumber(from) &&
            from->valuedouble >= 0 && from->valuedouble <= 9007199254740991.0 &&
            from->valuedouble == static_cast<double>(static_cast<uint64_t>(from->valuedouble))) {
            message.kind = Kind::Log;
            message.diag_id = static_cast<uint32_t>(id);
            message.log_from = static_cast<uint64_t>(from->valuedouble);
        }
        return message;
    }
    if (cJSON_GetObjectItemCaseSensitive(root.get(), "shot") != nullptr) {
        int64_t id = 0;
        if (cJSON_GetArraySize(root.get()) == 1 && read_int(root.get(), "shot", id) && id >= 1 &&
            id <= 0xFFFFFFFF) {
            message.kind = Kind::Shot;
            message.shot_id = static_cast<uint32_t>(id);
        }
        return message;
    }
    if (cJSON_GetObjectItemCaseSensitive(root.get(), "v") == nullptr) {
        int64_t now = 0;
        if (cJSON_GetArraySize(root.get()) == 1 && read_int(root.get(), "hb", now)) {
            message.kind = Kind::Heartbeat;
            message.heartbeat_now = now;
        }
        return message;
    }
    return parse_snapshot(root.get());
}

std::string check_provision(const Provision &p)
{
    if (p.ssid.empty() || p.ssid.size() > 32) return "Wi-Fi name must be 1 to 32 bytes";
    const size_t psk = utf8_chars(p.psk);
    if (!p.psk.empty() && (psk < 8 || psk > 63)) {
        return "Wi-Fi password must be empty or 8 to 63 characters";
    }
    if (p.url.rfind("http://", 0) != 0 || p.url.size() <= 7 || p.url.size() > 200) {
        return "address must be http://HOST:PORT";
    }
    if (p.token.size() != 64 || !is_hex(p.token)) return "token must be 64 hex digits";
    return "";
}

std::string session_label(const Session &session)
{
    if (session.name.empty()) return session.folder;
    if (session.folder.empty()) return session.name;
    return session.name + " / " + session.folder;
}

}  // namespace hud
