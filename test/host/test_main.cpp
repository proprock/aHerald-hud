// Host tests of the firmware core against aHerald's HUD fixtures. Every page is rendered to a PGM
// image in the build directory for a person to look at, and checked by its pixels here.
#include <cstdio>
#include <cstring>
#include <fstream>
#include <functional>
#include <sstream>
#include <string>
#include <vector>

#include "canvas.h"
#include "crc32.h"
#include "frame.h"
#include "hud_state.h"
#include "message.h"
#include "render.h"
#include "text.h"

using namespace hud;

namespace {

int g_failures = 0;
int g_checks = 0;
std::string g_fixtures;
std::string g_output;

#define CHECK(condition)                                                                 \
    do {                                                                                 \
        ++g_checks;                                                                      \
        if (!(condition)) {                                                              \
            ++g_failures;                                                                \
            std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #condition); \
        }                                                                                \
    } while (0)

std::string read_fixture(const char *name)
{
    std::ifstream file(g_fixtures + "/" + name);
    std::stringstream text;
    text << file.rdbuf();
    std::string json = text.str();
    while (!json.empty() && (json.back() == '\n' || json.back() == '\r')) json.pop_back();
    return json;
}

Snapshot fixture(const char *name)
{
    Message message = parse_message(read_fixture(name));
    CHECK(message.kind == Kind::Snapshot);
    return message.snapshot;
}

struct Image {
    std::vector<uint8_t> buffer = std::vector<uint8_t>((kWidth + 3) / 4 * kHeight);
    Canvas canvas{kWidth, kHeight, buffer.data(), buffer.size()};

    int pixel(int x, int y) const
    {
        const uint8_t byte = buffer[static_cast<size_t>(y) * ((kWidth + 3) / 4) + x / 4];
        return (byte >> ((3 - (x & 3)) * 2)) & 3;
    }
    // Black pixels in a rectangle.
    int black(int x, int y, int w, int h) const
    {
        int count = 0;
        for (int j = y; j < y + h; ++j)
            for (int i = x; i < x + w; ++i) count += pixel(i, j) == 0;
        return count;
    }
    bool only_black_and_white() const
    {
        for (int y = 0; y < kHeight; ++y)
            for (int x = 0; x < kWidth; ++x)
                if (pixel(x, y) != 0 && pixel(x, y) != 3) return false;
        return true;
    }
    void save(const std::string &name) const
    {
        std::ofstream file(g_output + "/" + name + ".pgm", std::ios::binary);
        file << "P5\n" << kWidth << " " << kHeight << "\n255\n";
        for (int y = 0; y < kHeight; ++y)
            for (int x = 0; x < kWidth; ++x) file.put(static_cast<char>(pixel(x, y) * 85));
    }
};

constexpr int64_t kNow = 1'000'000;  // Local milliseconds when a snapshot arrives.

// --- framing ---------------------------------------------------------------------------------

void crc_matches_the_ieee_check_value()
{
    const char *text = "123456789";
    CHECK(crc32(reinterpret_cast<const uint8_t *>(text), 9) == 0xCBF43926u);
}

void a_frame_round_trips_and_a_bad_crc_or_log_line_is_dropped()
{
    std::string frame = make_frame("{\"hb\":5}");
    CHECK(frame.back() == '\n');
    frame.pop_back();
    CHECK(parse_frame(frame) == std::optional<std::string>("{\"hb\":5}"));
    std::string corrupt = frame;
    corrupt.back() = '6';
    CHECK(!parse_frame(corrupt));
    CHECK(!parse_frame("I (123) boot: log line"));
    CHECK(!parse_frame("AHUD1 zzzzzzzz {}"));
}

void lines_are_split_and_an_overlong_line_is_dropped_whole()
{
    LineBuffer lines;
    std::vector<std::string> got;
    auto collect = [&](std::string_view line) { got.emplace_back(line); };
    const std::string input = "one\r\ntw";
    lines.push(reinterpret_cast<const uint8_t *>(input.data()), input.size(), collect);
    const std::string rest = "o\n" + std::string(kMaxLine + 10, 'x') + "\nthree\n";
    lines.push(reinterpret_cast<const uint8_t *>(rest.data()), rest.size(), collect);
    CHECK((got == std::vector<std::string>{"one", "two", "three"}));
}

// --- records ---------------------------------------------------------------------------------

void every_fixture_parses_within_the_size_cap()
{
    for (const char *name : {"empty.json", "sessions-and-quota.json", "truncated.json"}) {
        CHECK(read_fixture(name).size() <= kMaxSnapshotBytes);
        CHECK(parse_message(read_fixture(name)).kind == Kind::Snapshot);
    }
}

void the_sessions_and_quota_fixture_is_read_field_by_field()
{
    const Snapshot s = fixture("sessions-and-quota.json");
    CHECK(s.rev == 42);
    CHECK(s.now == 1764672000);
    CHECK(s.stale_after == 60);
    CHECK(s.sessions.size() == 4);
    CHECK(s.sessions[0].state == State::NeedsYou);
    CHECK(s.sessions[0].label == "aHerald");
    CHECK(s.sessions[1].label.empty());
    CHECK(s.usage.size() == 2);
    CHECK(s.usage[0].agent == "claude");
    CHECK(s.usage[0].seven_day.used == 41);
    CHECK(s.usage[1].five_hour.present && !s.usage[1].five_hour.has_resets);
    CHECK(!s.usage[1].seven_day.present);
}

void the_truncated_fixture_counts_what_was_left_out()
{
    const Snapshot s = fixture("truncated.json");
    CHECK(s.more == 12);
}

void a_heartbeat_and_a_provision_record_are_recognized()
{
    const Message hb = parse_message("{\"hb\":1764672020}");
    CHECK(hb.kind == Kind::Heartbeat && hb.heartbeat_now == 1764672020);
    const Message p = parse_message(
        "{\"provision\":{\"ssid\":\"Net\",\"psk\":\"password1\",\"url\":\"http://10.0.0.2:47821\","
        "\"token\":\"fedcba9876543210fedcba9876543210fedcba9876543210fedcba9876543210\"}}");
    CHECK(p.kind == Kind::Provision);
    CHECK(check_provision(p.provision).empty());
    Provision bad = p.provision;
    bad.psk = "short";
    CHECK(check_provision(bad).find("password") != std::string::npos);
    CHECK(check_provision(bad).find("short") == std::string::npos);
}

void another_version_or_a_broken_record_is_not_a_snapshot()
{
    std::string json = read_fixture("empty.json");
    const std::string v2 = "{\"v\":2" + json.substr(json.find(','));
    CHECK(parse_message(v2).kind == Kind::UnknownVersion);
    CHECK(parse_message("{\"v\":1,\"rev\":1}").kind == Kind::Invalid);
    CHECK(parse_message("not json").kind == Kind::Invalid);
    CHECK(parse_message(json + std::string(kMaxSnapshotBytes, ' ')).kind == Kind::Invalid);
}

void a_session_in_an_unknown_state_is_left_out()
{
    const Message m = parse_message(
        "{\"v\":1,\"rev\":1,\"now\":1,\"stale_after\":60,\"sessions\":[{\"id\":\"a\",\"harness\":"
        "\"claude\",\"state\":\"dreaming\",\"since\":1}],\"usage\":{}}");
    CHECK(m.kind == Kind::Snapshot && m.snapshot.sessions.empty());
}

// --- state -----------------------------------------------------------------------------------

void data_goes_stale_without_a_heartbeat_and_a_heartbeat_keeps_it_fresh()
{
    HudState state;
    CHECK(state.freshness(kNow) == Freshness::None);
    state.on_snapshot(fixture("empty.json"), kNow);
    CHECK(state.freshness(kNow + 59'000) == Freshness::Fresh);
    CHECK(state.freshness(kNow + 61'000) == Freshness::Stale);
    state.on_heartbeat(1764672050, kNow + 50'000);
    CHECK(state.freshness(kNow + 109'000) == Freshness::Fresh);
    CHECK(state.host_now(kNow + 60'000) == 1764672060);
}

void the_buzzer_cue_fires_only_for_a_new_wait()
{
    HudState state;
    CHECK(state.on_snapshot(fixture("sessions-and-quota.json"), kNow));
    CHECK(!state.on_snapshot(fixture("sessions-and-quota.json"), kNow + 1000));
    CHECK(!state.on_snapshot(fixture("empty.json"), kNow + 2000));
}

void text_is_folded_to_ascii_and_durations_are_compact()
{
    CHECK(ascii_fold("caf\xC3\xA9 \xF0\x9F\x98\x80!", 40) == "caf? ?!");
    CHECK(ascii_fold("abcdef", 3) == "abc");
    CHECK(ascii_fold("a\tb", 10) == "ab");
    CHECK(format_duration(-5) == "now");
    CHECK(format_duration(45) == "45s");
    CHECK(format_duration(720) == "12m");
    CHECK(format_duration(3 * 3600 + 5 * 60) == "3h05m");
    CHECK(format_duration(2 * 86400 + 4 * 3600) == "2d4h");
}

// --- pages -----------------------------------------------------------------------------------

Image draw(const HudState &state, Page page, Transport transport, int64_t at,
           const char *name)
{
    Image image;
    render(image.canvas, state, page, transport, at);
    image.save(name);
    CHECK(image.only_black_and_white());
    return image;
}

int row_ink(const Image &image, int row)
{
    return image.black(0, kStatusBarHeight + row * kRowHeight, kWidth, kRowHeight - 2);
}

void the_waiting_page_shows_before_any_data()
{
    HudState state;
    CHECK(screen_for(state, Page::Sessions) == Screen::Waiting);
    const Image image = draw(state, Page::Sessions, Transport::None, kNow, "waiting");
    CHECK(image.black(0, 150, kWidth, 150) > 500);
}

void the_needs_you_page_takes_over_and_lists_the_waiting_session()
{
    HudState state;
    state.on_snapshot(fixture("sessions-and-quota.json"), kNow);
    CHECK(screen_for(state, Page::Quota) == Screen::NeedsYou);
    const Image image = draw(state, Page::Sessions, Transport::Usb, kNow, "needs-you");
    const int body = kWidth * (kHeight - kStatusBarHeight);
    // A dark page with white writing on it.
    CHECK(image.black(0, kStatusBarHeight, kWidth, kHeight - kStatusBarHeight) > body * 8 / 10);
    // The one waiting session is listed; the row below it is empty.
    const int first = kStatusBarHeight + 110;
    CHECK(image.black(0, first, kWidth, kRowHeight) < kWidth * kRowHeight);
    CHECK(image.black(0, first + kRowHeight, kWidth, kRowHeight) == kWidth * kRowHeight);
}

void the_sessions_page_draws_one_row_per_session()
{
    Snapshot snapshot = fixture("sessions-and-quota.json");
    snapshot.sessions[0].state = State::Working;  // No wait, so the chosen page shows.
    HudState state;
    state.on_snapshot(snapshot, kNow);
    CHECK(screen_for(state, Page::Sessions) == Screen::Sessions);
    const Image image = draw(state, Page::Sessions, Transport::WiFi, kNow, "sessions");
    for (int row = 0; row < 4; ++row) CHECK(row_ink(image, row) > 300);
    CHECK(row_ink(image, 4) == 0);
}

void the_sessions_page_says_how_many_more_there_are()
{
    HudState state;
    state.on_snapshot(fixture("truncated.json"), kNow);
    const Image image = draw(state, Page::Sessions, Transport::Usb, kNow, "sessions-truncated");
    CHECK(row_ink(image, 0) > 300);
    CHECK(row_ink(image, 1) == 0);
    CHECK(image.black(0, kStatusBarHeight + kMaxRows * kRowHeight, kWidth, 60) > 100);
}

void the_quota_page_fills_each_bar_to_its_percentage()
{
    Snapshot snapshot = fixture("sessions-and-quota.json");
    snapshot.sessions.clear();
    HudState state;
    state.on_snapshot(snapshot, kNow);
    const Image image = draw(state, Page::Quota, Transport::Usb, kNow, "quota");
    // Claude's five-hour bar: 23 % of the inner width is filled.
    const int bar_y = kStatusBarHeight + 16 + 44;
    const int inner = kQuotaBarWidth - 4;
    const int filled = image.black(kQuotaBarX + 2, bar_y + 10, inner, 1);
    CHECK(filled == inner * 23 / 100);
    // Codex has no seven-day window: no bar is drawn for it.
    const int codex_7d = kStatusBarHeight + 16 + 200 + 112;
    CHECK(image.black(kQuotaBarX + 2, codex_7d + 10, inner, 1) == 0);
}

void stale_data_is_marked_in_the_status_bar()
{
    HudState state;
    state.on_snapshot(fixture("empty.json"), kNow);
    const Image fresh = draw(state, Page::Sessions, Transport::WiFi, kNow, "fresh");
    const Image stale = draw(state, Page::Sessions, Transport::WiFi, kNow + 120'000, "stale");
    // More white writing in the black bar: "STALE 2m" before the transport.
    CHECK(stale.black(0, 0, kWidth, kStatusBarHeight) < fresh.black(0, 0, kWidth, kStatusBarHeight));
}

void a_problem_page_replaces_the_data()
{
    HudState state;
    state.on_snapshot(fixture("sessions-and-quota.json"), kNow);
    state.set_problem(Problem::Reprovision);
    CHECK(screen_for(state, Page::Sessions) == Screen::Reprovision);
    draw(state, Page::Sessions, Transport::WiFi, kNow, "reprovision");
    state.set_problem(Problem::UpdateFirmware);
    CHECK(screen_for(state, Page::Sessions) == Screen::UpdateFirmware);
    draw(state, Page::Sessions, Transport::Usb, kNow, "update-firmware");
}

}  // namespace

int main(int argc, char **argv)
{
    if (argc != 3) {
        std::fprintf(stderr, "usage: %s FIXTURES_DIR OUTPUT_DIR\n", argv[0]);
        return 2;
    }
    g_fixtures = argv[1];
    g_output = argv[2];
    const std::vector<std::pair<const char *, std::function<void()>>> tests = {
        {"crc_matches_the_ieee_check_value", crc_matches_the_ieee_check_value},
        {"a_frame_round_trips_and_a_bad_crc_or_log_line_is_dropped",
         a_frame_round_trips_and_a_bad_crc_or_log_line_is_dropped},
        {"lines_are_split_and_an_overlong_line_is_dropped_whole",
         lines_are_split_and_an_overlong_line_is_dropped_whole},
        {"every_fixture_parses_within_the_size_cap", every_fixture_parses_within_the_size_cap},
        {"the_sessions_and_quota_fixture_is_read_field_by_field",
         the_sessions_and_quota_fixture_is_read_field_by_field},
        {"the_truncated_fixture_counts_what_was_left_out",
         the_truncated_fixture_counts_what_was_left_out},
        {"a_heartbeat_and_a_provision_record_are_recognized",
         a_heartbeat_and_a_provision_record_are_recognized},
        {"another_version_or_a_broken_record_is_not_a_snapshot",
         another_version_or_a_broken_record_is_not_a_snapshot},
        {"a_session_in_an_unknown_state_is_left_out", a_session_in_an_unknown_state_is_left_out},
        {"data_goes_stale_without_a_heartbeat_and_a_heartbeat_keeps_it_fresh",
         data_goes_stale_without_a_heartbeat_and_a_heartbeat_keeps_it_fresh},
        {"the_buzzer_cue_fires_only_for_a_new_wait", the_buzzer_cue_fires_only_for_a_new_wait},
        {"text_is_folded_to_ascii_and_durations_are_compact",
         text_is_folded_to_ascii_and_durations_are_compact},
        {"the_waiting_page_shows_before_any_data", the_waiting_page_shows_before_any_data},
        {"the_needs_you_page_takes_over_and_lists_the_waiting_session",
         the_needs_you_page_takes_over_and_lists_the_waiting_session},
        {"the_sessions_page_draws_one_row_per_session", the_sessions_page_draws_one_row_per_session},
        {"the_sessions_page_says_how_many_more_there_are",
         the_sessions_page_says_how_many_more_there_are},
        {"the_quota_page_fills_each_bar_to_its_percentage",
         the_quota_page_fills_each_bar_to_its_percentage},
        {"stale_data_is_marked_in_the_status_bar", stale_data_is_marked_in_the_status_bar},
        {"a_problem_page_replaces_the_data", a_problem_page_replaces_the_data},
    };
    for (const auto &[name, test] : tests) {
        const int before = g_failures;
        test();
        std::printf("%s %s\n", g_failures == before ? "ok  " : "FAIL", name);
    }
    std::printf("%zu tests, %d checks, %d failed\n", tests.size(), g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
