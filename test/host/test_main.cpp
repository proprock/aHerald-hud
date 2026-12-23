// Host tests of the firmware core against aHerald's HUD fixtures. Every page is rendered to a PGM
// image in the build directory for a person to look at, and checked by its pixels here.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <new>
#include <functional>
#include <sstream>
#include <set>
#include <string>
#include <vector>

#include "about.h"
#include "charge.h"
#include "canvas.h"
#include "cJSON.h"
#include "clock.h"
#include "crc32.h"
#include "debug.h"
#include "diag.h"
#include "dashboard.h"
#include "digits.h"
#include "frame.h"
#include "hud_state.h"
#include "keyboard.h"
#include "links.h"
#include "mascot.h"
#include "message.h"
#include "nav.h"
#include "networks.h"
#include "orientation.h"
#include "pace.h"
#include "prefs.h"
#include "probe.h"
#include "blocks.h"
#include "buttons.h"
#include "burn.h"
#include "draw.h"
#include "font.h"
#include "refresh.h"
#include "render.h"
#include "shot.h"
#include "show.h"
#include "sleep.h"
#include "station.h"
#include "text.h"
#include "touch.h"
#include "watchdog.h"
#include "weather.h"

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
    int w;
    int h;
    std::vector<uint8_t> buffer;
    Canvas canvas;

    explicit Image(int width = kWidth, int height = kHeight)
        : w(width),
          h(height),
          buffer(static_cast<size_t>((width + 3) / 4 * height)),
          canvas(static_cast<uint16_t>(width), static_cast<uint16_t>(height), buffer.data(),
                 buffer.size())
    {
    }
    Image(const Image &) = delete;
    Image &operator=(const Image &) = delete;
    Image(Image &&other) noexcept
        : w(other.w),
          h(other.h),
          buffer(std::move(other.buffer)),
          canvas(static_cast<uint16_t>(w), static_cast<uint16_t>(h), buffer.data(), buffer.size())
    {
    }

    int pixel(int x, int y) const
    {
        const uint8_t byte = buffer[static_cast<size_t>(y) * ((w + 3) / 4) + x / 4];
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
    bool only_black_and_white() const { return only_black_and_white_outside(Rect{}); }
    // Greys only inside `spot`, where a mascot keeps its grey levels (HUD-010).
    bool only_black_and_white_outside(const Rect &spot) const
    {
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) {
                const bool in_spot = x >= spot.x && x < spot.x + spot.w && y >= spot.y && y < spot.y + spot.h;
                if (!in_spot && pixel(x, y) != 0 && pixel(x, y) != 3) return false;
            }
        return true;
    }
    void save(const std::string &name) const
    {
        std::ofstream file(g_output + "/" + name + ".pgm", std::ios::binary);
        file << "P5\n" << w << " " << h << "\n255\n";
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) file.put(static_cast<char>(pixel(x, y) * 85));
    }
};

// A page's next view in both stands, for tests that draw both orientations (HUD-024).
Prefs change_both(Prefs prefs, Page page)
{
    return change_view(change_view(prefs, page, Stand::Landscape), page, Stand::Portrait);
}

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
    for (const char *name :
         {"empty.json", "sessions-and-quota.json", "truncated.json", "spend-and-status.json"}) {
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
    CHECK(s.sessions[0].name == "Fix the build" && s.sessions[0].folder == "aHerald");
    CHECK(s.sessions[1].name.empty() && s.sessions[1].folder.empty());
    CHECK(s.usage.size() == 2);
    CHECK(s.usage[0].agent == "claude");
    CHECK(s.usage[0].seven_day.used == 41);
    CHECK(s.usage[1].five_hour.present && !s.usage[1].five_hour.has_resets);
    CHECK(!s.usage[1].seven_day.present);
}

// The optional fields aHerald adds for the tray's quota line (AH-334).
void the_spend_and_status_fixture_is_read_field_by_field()
{
    const Snapshot s = fixture("spend-and-status.json");
    CHECK(s.show_remaining);
    CHECK(s.usage.size() == 2);
    const Quota &claude = s.usage[0];
    CHECK(claude.agent == "claude");
    CHECK(claude.status.empty());
    CHECK(claude.spend.present);
    CHECK(claude.spend.kind == "spend" && claude.spend.plan == "enterprise");
    CHECK(claude.spend.used == "0.74" && claude.spend.limit == "100.00");
    CHECK(claude.spend.currency == "USD");
    CHECK(claude.spend.has_percent && claude.spend.percent > 0.73 && claude.spend.percent < 0.75);
    CHECK(!claude.five_hour.present && !claude.seven_day.present);
    const Quota &codex = s.usage[1];
    CHECK(codex.status == "loading" && !codex.spend.present);
}

// An older aHerald sends none of them: quota reads as used, as firmware 0.1.0 showed it.
void without_the_new_fields_quota_reads_as_used()
{
    const Snapshot s = fixture("sessions-and-quota.json");
    CHECK(!s.show_remaining);
    CHECK(s.usage[0].status.empty() && !s.usage[0].spend.present);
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

// --- screenshot (HUD-018) --------------------------------------------------------------------

std::string read_file(const std::string &name)
{
    std::ifstream file(g_fixtures + "/" + name, std::ios::binary);
    std::stringstream text;
    text << file.rdbuf();
    return text.str();
}

// aHerald's fixture frame (shot/frame.pgm, greys 0/85/170/255) packed as Canvas stores it, its
// padding bits white.
struct ShotFixture {
    int w = 0;
    int h = 0;
    std::vector<uint8_t> raw;
};

ShotFixture shot_fixture()
{
    ShotFixture f;
    const std::string pgm = read_file("shot/frame.pgm");
    const std::string header = "P5\n158 120\n255\n";
    CHECK(pgm.compare(0, header.size(), header) == 0);
    f.w = 158;
    f.h = 120;
    const int stride = (f.w + 3) / 4;
    f.raw.assign(static_cast<size_t>(stride * f.h), 0xFF);
    Canvas canvas(static_cast<uint16_t>(f.w), static_cast<uint16_t>(f.h), f.raw.data(), f.raw.size());
    for (int y = 0; y < f.h; ++y)
        for (int x = 0; x < f.w; ++x) {
            const size_t at = header.size() + static_cast<size_t>(y * f.w + x);
            if (at >= pgm.size()) return f;
            const int level = static_cast<uint8_t>(pgm[at]) / 85;
            canvas.draw_pixel(x, y, static_cast<GrayLevel>(level));
        }
    return f;
}

std::vector<uint8_t> rle1(const std::vector<uint8_t> &data)
{
    std::vector<uint8_t> out(rle1_bound(data.size()));
    out.resize(rle1_encode(data.data(), data.size(), out.data()));
    return out;
}

void the_screenshot_request_is_read_and_a_bad_one_refused()
{
    const Message fixture = parse_message(read_fixture("shot/request.txt").substr(15));
    CHECK(fixture.kind == Kind::Shot && fixture.shot_id == 7);
    const Message largest = parse_message("{\"shot\":4294967295}");
    CHECK(largest.kind == Kind::Shot && largest.shot_id == 4294967295u);
    for (const char *bad : {"{\"shot\":0}", "{\"shot\":-1}", "{\"shot\":4294967296}",
                            "{\"shot\":\"7\"}", "{\"shot\":1.5}", "{\"shot\":7,\"hb\":1}"}) {
        CHECK(parse_message(bad).kind == Kind::Invalid);
    }
}

void the_request_fixture_is_a_valid_frame()
{
    const auto json = parse_frame(read_fixture("shot/request.txt"));
    CHECK(json && *json == "{\"shot\":7}");
}

void rle1_packs_runs_and_literals_as_the_reference_does()
{
    CHECK((rle1({1, 2, 2, 3, 3, 3}) == std::vector<uint8_t>{0x02, 1, 2, 2, 0x81, 3}));
    CHECK((rle1(std::vector<uint8_t>(130, 9)) == std::vector<uint8_t>{0xFF, 9, 0x00, 9}));
    std::vector<uint8_t> literal(200);
    for (size_t i = 0; i < literal.size(); ++i) literal[i] = static_cast<uint8_t>(i);
    const std::vector<uint8_t> packed = rle1(literal);
    CHECK(packed.size() == 202 && packed[0] == 0x7F && packed[129] == 71);
    CHECK(packed.size() <= rle1_bound(literal.size()));
    CHECK(rle1(std::vector<uint8_t>(96000, 0xFF)).size() < 1600);
    CHECK(rle1({}).empty());
}

void base64_matches_the_rfc_vectors()
{
    const std::pair<const char *, const char *> vectors[] = {
        {"", ""}, {"f", "Zg=="}, {"fo", "Zm8="}, {"foo", "Zm9v"}, {"foob", "Zm9vYg=="},
        {"fooba", "Zm9vYmE="}, {"foobar", "Zm9vYmFy"}};
    for (const auto &[in, out] : vectors) {
        CHECK(base64(reinterpret_cast<const uint8_t *>(in), std::strlen(in)) == out);
    }
    const uint8_t high[] = {0xFB, 0xFF};
    CHECK(base64(high, 2) == "+/8=");
}

void the_reply_matches_aheralds_fixture_byte_for_byte()
{
    const ShotFixture f = shot_fixture();
    const std::vector<uint8_t> encoded = rle1(f.raw);
    ShotReply reply;
    reply.id = 7;
    reply.width = f.w;
    reply.height = f.h;
    reply.crc = crc32(f.raw.data(), f.raw.size());
    reply.encoded = encoded.data();
    reply.encoded_size = encoded.size();
    CHECK(reply.chunks() == 2);
    std::string lines;
    for (size_t i = 0; i < reply.chunks(); ++i) {
        const std::string line = shot_chunk(reply, i);
        CHECK(line.size() <= kMaxLine);
        lines += line;
    }
    CHECK(lines == read_file("shot/reply.txt"));
    CHECK(shot_chunk(reply, 2).empty());
}

void a_whole_incompressible_screen_fits_the_line_limit()
{
    std::vector<uint8_t> raw(96000);
    uint32_t seed = 1;
    for (uint8_t &byte : raw) {
        seed = seed * 1103515245u + 12345u;
        byte = static_cast<uint8_t>(seed >> 16);
    }
    const std::vector<uint8_t> encoded = rle1(raw);
    CHECK(encoded.size() <= rle1_bound(raw.size()));
    ShotReply reply{9, 800, 480, crc32(raw.data(), raw.size()), encoded.data(), encoded.size()};
    CHECK(reply.chunks() <= 64);
    for (size_t i = 0; i < reply.chunks(); ++i) CHECK(shot_chunk(reply, i).size() <= kMaxLine);
}

void a_refusal_names_the_request_and_the_reason()
{
    CHECK(shot_refusal(7, "no_frame") == make_frame("{\"shot\":{\"id\":7,\"error\":\"no_frame\"}}"));
    CHECK(shot_refusal(4294967295u, "busy") ==
          make_frame("{\"shot\":{\"id\":4294967295,\"error\":\"busy\"}}"));
}

void the_hello_names_the_screenshot_cap()
{
    CHECK(hello_record("0.3.0", true) ==
          "{\"hello\":{\"fw\":\"0.3.0\",\"proto\":[1],\"w\":800,\"h\":480,\"caps\":[\"shot\","
          "\"show\",\"networks\",\"diag\",\"log\"]}}");
    // A build without the debug log (AHUD_DEBUG_LOG off, HUD-059) does not offer it.
    CHECK(hello_record("0.3.0", false) ==
          "{\"hello\":{\"fw\":\"0.3.0\",\"proto\":[1],\"w\":800,\"h\":480,\"caps\":[\"shot\","
          "\"show\",\"networks\",\"diag\"]}}");
}

// --- saved Wi-Fi networks (HUD-034) ----------------------------------------------------------

const std::string kUrlA = "http://192.168.1.10:47821";
const std::string kUrlB = "http://10.0.0.5:47821";

void saving_a_known_ssid_replaces_it_in_place()
{
    Networks n;
    n.save("Home", "password1", kUrlA);
    n.save("Office", "password2", kUrlB);
    n.save("Home", "password3", std::string("http://192.168.1.11:47821"));
    CHECK(n.list.size() == 2);
    if (n.list.size() != 2) return;
    CHECK(n.list[0].ssid == "Home" && n.list[0].psk == "password3");
    CHECK(n.list[0].url == "http://192.168.1.11:47821");
    CHECK(n.list[1].ssid == "Office");
}

void a_full_list_drops_the_network_used_longest_ago()
{
    Networks n;
    for (size_t i = 0; i < kMaxNetworks; ++i) n.save("net" + std::to_string(i), "", kUrlA);
    n.mark_used("net0");
    n.save("new", "", kUrlB);
    CHECK(n.list.size() == kMaxNetworks);
    CHECK(n.find("net0") != nullptr);
    CHECK(n.find("net1") == nullptr);
    CHECK(n.find("new") != nullptr);
}

void a_forgotten_network_is_gone_and_an_unknown_one_is_refused()
{
    Networks n;
    n.save("Home", "password1", kUrlA);
    n.save("Office", "", kUrlB);
    CHECK(n.forget("Home"));
    CHECK(!n.forget("Home"));
    CHECK(n.list.size() == 1);
    CHECK(!n.list.empty() && n.list[0].ssid == "Office");
}

void a_network_saved_on_the_device_takes_the_address_used_last()
{
    Networks n;
    n.save("Home", "password1", kUrlA);
    n.save("Office", "password2", kUrlB);
    n.mark_used("Home");
    n.save("Cafe", "password3", std::nullopt);
    CHECK(n.find("Cafe") != nullptr && n.find("Cafe")->url == kUrlA);
    // Saved again on the device, a provisioned network keeps its own address.
    n.save("Office", "password4", std::nullopt);
    const Network *office = n.find("Office");
    CHECK(office != nullptr && office->url == kUrlB && office->psk == "password4");
}

void the_strongest_saved_network_heard_comes_first()
{
    Networks n;
    n.save("Home", "password1", kUrlA);
    n.save("Office", "password2", kUrlB);
    n.save("Phone", "password3", kUrlB);
    const std::vector<Heard> heard = {
        {"Neighbour", -30}, {"Home", -80}, {"Office", -60}, {"Home", -55}, {"Cafe", -40}};
    const std::vector<Network> order = choose(n, heard);
    CHECK(order.size() == 2);
    CHECK(order.size() == 2 && order[0].ssid == "Home" && order[1].ssid == "Office");
    CHECK(choose(n, {}).empty());
}

void the_networks_survive_the_blob_and_a_bad_blob_reads_as_nothing()
{
    Networks n;
    n.save("Home", "password1", kUrlA);
    n.save("Open cafe", "", std::nullopt);
    n.mark_used("Open cafe");
    const std::string blob = encode_networks(n);
    const auto back = decode_networks(blob);
    CHECK(back.has_value());
    if (back) {
        CHECK(back->list.size() == 2);
        CHECK(back->list.size() == 2 && back->list[0].ssid == "Home" && back->list[0].psk == "password1" &&
              back->list[0].url == kUrlA && back->list[1].ssid == "Open cafe" &&
              back->list[1].url == kUrlA && n.list.size() == 2 &&
              back->list[1].used == n.list[1].used);
    }
    CHECK(!decode_networks(""));
    CHECK(!decode_networks(blob.substr(0, blob.size() - 1)));
    std::string other = blob;
    other[0] = static_cast<char>(other[0] + 1);
    CHECK(!decode_networks(other));
    CHECK(!decode_networks(blob + "x"));
}

void the_networks_records_match_aheralds_fixtures()
{
    const auto list = parse_frame(read_fixture("networks/list.txt"));
    CHECK(list && parse_message(*list).kind == Kind::Networks);
    const auto forget = parse_frame(read_fixture("networks/forget.txt"));
    const Message m = parse_message(forget.value_or(""));
    CHECK(m.kind == Kind::Forget && m.forget_ssid == "Office guest");
    CHECK(parse_message("{\"forget\":{\"ssid\":\"\"}}").kind == Kind::Invalid);
    CHECK(parse_message("{\"forget\":\"Home\"}").kind == Kind::Invalid);

    Networks n;
    n.save("Home", "secret-home", kUrlA);
    n.save("Office guest", "", kUrlB);
    CHECK(make_frame(networks_record(n)) == read_fixture("networks/networks.txt") + "\n");
    CHECK(networks_record(n).find("secret") == std::string::npos);
    CHECK(make_frame(forgotten_record(true)) == read_fixture("networks/forgotten.txt") + "\n");
    CHECK(make_frame(forgotten_record(false)) == read_fixture("networks/not-forgotten.txt") + "\n");
}


// --- show a page (HUD-019) -------------------------------------------------------------------

HudState with_data(const char *name, bool working);

void the_show_request_fixture_is_read()
{
    const auto json = parse_frame(read_fixture("show/request.txt"));
    CHECK(json.has_value());
    const Message m = parse_message(json.value_or(""));
    CHECK(m.kind == Kind::Show && m.show.id == 3);
    CHECK(m.show.page == Page::Weather);
    CHECK(m.show.view == 1);
    CHECK(m.show.layout == Layout::Portrait);
}

void a_show_request_takes_what_it_knows_and_needs_an_id()
{
    const Message odd = parse_message(
        "{\"show\":{\"id\":4,\"page\":\"calendar\",\"view\":-1,\"orientation\":\"sideways\",\"x\":1}}");
    CHECK(odd.kind == Kind::Show && odd.show.id == 4);
    CHECK(!odd.show.page && !odd.show.view && !odd.show.layout);
    const Message automatic = parse_message("{\"show\":{\"id\":5,\"orientation\":\"auto\"}}");
    CHECK(automatic.kind == Kind::Show && automatic.show.layout == Layout::Auto);
    CHECK(parse_message("{\"show\":{\"id\":6,\"orientation\":\"landscape\"}}").show.layout ==
          Layout::Landscape);
    for (const char *bad : {"{\"show\":{\"page\":\"home\"}}", "{\"show\":{\"id\":0}}",
                            "{\"show\":{\"id\":\"1\"}}", "{\"show\":1}",
                            "{\"show\":{\"id\":1},\"hb\":2}"}) {
        CHECK(parse_message(bad).kind == Kind::Invalid);
    }
}

void every_page_has_its_protocol_name()
{
    CHECK(page_named("home") == Page::Home);
    for (const Page page : kTiles) CHECK(page_named(page_name(page)) == page);
    CHECK(page_named("about") == Page::About);  // aHerald's AH-351
    CHECK(std::string(page_name(Page::Weather)) == "weather");
    CHECK(!page_named("Weather") && !page_named(""));
}

// The quota page is USAGE on Home, as Claude Code's /usage: aHerald from AH-368 asks for it as
// "usage" and the answer names it so; "quota" from an older aHerald still shows it (HUD-062).
void the_usage_page_is_called_usage_and_quota_still_works()
{
    CHECK(std::string(page_name(Page::Quota)) == "usage");
    CHECK(page_named("usage") == Page::Quota);
    CHECK(page_named("quota") == Page::Quota);
}

void a_held_orientation_wins_over_the_accelerometer_until_auto()
{
    std::optional<Orientation> held;
    CHECK(shown_orientation(held, Orientation::PortraitFlipped) == Orientation::PortraitFlipped);
    held = held_after(held, Layout::Portrait);
    CHECK(shown_orientation(held, Orientation::LandscapeFlipped) == Orientation::Portrait);
    held = held_after(held, std::nullopt);
    CHECK(shown_orientation(held, Orientation::Landscape) == Orientation::Portrait);
    held = held_after(held, Layout::Landscape);
    CHECK(shown_orientation(held, Orientation::Portrait) == Orientation::Landscape);
    held = held_after(held, Layout::Auto);
    CHECK(shown_orientation(held, Orientation::PortraitFlipped) == Orientation::PortraitFlipped);
}

void a_requested_view_stays_within_the_page()
{
    constexpr Stand wide = Stand::Landscape;
    CHECK(with_view(Prefs{}, Page::Clock, 1, wide).view(Page::Clock, wide) == 1);
    CHECK(with_view(Prefs{}, Page::Clock, 7, wide).view(Page::Clock, wide) == 1);
    CHECK(with_view(Prefs{}, Page::Home, 3, wide).view(Page::Home, wide) == 0);
    const Prefs back = with_view(with_view(Prefs{}, Page::Weather, 1, wide), Page::Weather, 0, wide);
    CHECK(back.view(Page::Weather, wide) == 0 && back.view(Page::Clock, wide) == 0);
    // Only in the stand the page is shown in (HUD-024).
    CHECK(with_view(Prefs{}, Page::Clock, 1, Stand::Portrait).view(Page::Clock, wide) == 0);
}

void a_show_request_moves_the_page_and_acknowledges_a_wait()
{
    const HudState state = with_data("sessions-and-quota.json", false);
    Nav nav;
    nav.on_new_wait();
    nav.show(Page::Clock);
    CHECK(nav.page() == Page::Clock && !nav.view(state).takeover);
    nav.show(Page::Home);
    CHECK(nav.view(state).tile == 4);  // Clock's tile, as going Home with the buttons
}

void the_shown_answer_matches_the_fixture()
{
    CHECK(make_frame(shown_record(3, Page::Weather, 1, Orientation::Portrait, false)) ==
          read_file("show/shown.txt"));
    CHECK(shown_record(9, Page::Home, 0, Orientation::LandscapeFlipped, true) ==
          "{\"shown\":{\"id\":9,\"page\":\"home\",\"view\":0,\"orientation\":\"landscape_flipped\","
          "\"auto\":true}}");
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
    CHECK(ascii_fold("caf\xC3\xA9 \xF0\x9F\x98\x80!", 40) == "cafe ?!");
    // Polish, German and Nordic letters lose their marks; Cyrillic is transliterated (HUD-027);
    // other scripts stay '?'.
    CHECK(ascii_fold("\xC5\x81\xC3\xB3" "d\xC5\xBA Krak\xC3\xB3w", 40) == "Lodz Krakow");
    CHECK(ascii_fold("Stra\xC3\x9F" "e \xC3\x98ster", 40) == "Strasse Oster");
    CHECK(ascii_fold("\xD0\x9C\xD0\xB8\xD1\x80", 40) == "Mir");
    CHECK(ascii_fold("\xCE\xB1\xD7\x90", 40) == "??");
    CHECK(ascii_fold("Stra\xC3\x9F" "e", 5) == "Stras");
    CHECK(ascii_fold("abcdef", 3) == "abc");
    CHECK(ascii_fold("a\tb", 10) == "ab");
    CHECK(format_duration(-5) == "now");
    CHECK(format_duration(45) == "45s");
    CHECK(format_duration(720) == "12m");
    CHECK(format_duration(3 * 3600 + 5 * 60) == "3h05m");
    CHECK(format_duration(2 * 86400 + 4 * 3600) == "2d4h");
    // A smaller unit of zero is left out (HUD-055).
    CHECK(format_duration(2 * 3600) == "2h");
    CHECK(format_duration(2 * 3600 + 59) == "2h");
    CHECK(format_duration(3 * 86400) == "3d");
    CHECK(format_duration(3 * 86400 + 3599) == "3d");
    CHECK(format_duration(3 * 86400 + 3600) == "3d1h");
}

// Russian and Ukrainian letters read in Latin (HUD-027): soft and hard signs drop, a capital
// spelled in two letters stays capital in an upper-case word, and the cut counts the Latin letters.
// Letters both languages share read the Russian way.
void cyrillic_is_transliterated()
{
    CHECK(ascii_fold("Добавить About", 40) == "Dobavit About");
    CHECK(ascii_fold("Жёлтый щит", 40) == "Zheltyy shchit");
    CHECK(ascii_fold("Объект Эхо", 40) == "Obekt Ekho");
    CHECK(ascii_fold("Цех Чай Юг Яма", 40) == "Tsekh Chay Yug Yama");
    CHECK(ascii_fold("ЮЛЯ ЩИТ", 40) == "YULYA SHCHIT");
    CHECK(ascii_fold("Ґанок Європа Їжак Ірпінь", 40) == "Ganok Yevropa Yizhak Irpin");
    CHECK(ascii_fold("Щит", 2) == "Sh");
}

// --- pages -----------------------------------------------------------------------------------

Image draw(const HudState &state, const View &view, Transport transport, int64_t at,
           const char *name, const Power &power = {})
{
    Image image;
    render(image.canvas, state, view, transport, at, power);
    image.save(name);
    // Quota draws the mascots in grey (HUD-016); every other page drawn here is black and white.
    if (view.page != Page::Quota) CHECK(image.only_black_and_white());
    return image;
}

int row_ink(const Image &image, int row)
{
    return image.black(0, kStatusBarHeight + row * kSessionRowHeight, kWidth, kSessionRowHeight - 2);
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
    CHECK(screen_for(state, View{Page::Quota, true}) == Screen::NeedsYou);
    for (Orientation orientation : {Orientation::Landscape, Orientation::Portrait}) {
        const int w = frame_width(orientation);
        const int h = frame_height(orientation);
        Image image(w, h);
        render(image.canvas, state, View{Page::Sessions, true}, Transport::Usb, kNow);
        image.save(w > h ? "needs-you" : "needs-you-portrait");
        // Black writing on white, like every page: the title and the waiting session.
        CHECK(image.black(0, kStatusBarHeight, w, h - kStatusBarHeight) > 2000);
        CHECK(image.black(0, kStatusBarHeight, w, h - kStatusBarHeight) < w * (h - kStatusBarHeight) / 4);
    }
}

// A wait whose card was closed in aHerald comes marked dismissed (AH-355); others do not.
void a_dismissed_wait_is_read()
{
    const Snapshot dismissed = fixture("dismissed-wait.json");
    CHECK(dismissed.sessions.size() == 2 && dismissed.sessions[0].dismissed && !dismissed.sessions[1].dismissed);
    const Snapshot plain = fixture("sessions-and-quota.json");
    CHECK(!plain.sessions.empty() && !plain.sessions[0].dismissed);
}

// A dismissed wait neither takes the screen over nor beeps; one that becomes dismissed while it
// covers the screen takes Needs you down (the owner, 2026-12-04).
void a_dismissed_wait_does_not_cover_the_screen()
{
    HudState fresh;
    CHECK(!fresh.on_snapshot(fixture("dismissed-wait.json"), kNow));
    CHECK(!fresh.any_needs_you());
    HudState state;
    Nav nav;
    CHECK(state.on_snapshot(fixture("sessions-and-quota.json"), kNow));
    nav.on_new_wait();
    CHECK(screen_for(state, nav.view(state)) == Screen::NeedsYou);
    Snapshot closed = fixture("sessions-and-quota.json");
    closed.sessions[0].dismissed = true;
    CHECK(!state.on_snapshot(closed, kNow + 1000));
    CHECK(screen_for(state, nav.view(state)) != Screen::NeedsYou);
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
    CHECK(image.black(0, kStatusBarHeight + (kHeight - kStatusBarHeight - 60) / kSessionRowHeight * kSessionRowHeight, kWidth, 60) > 100);
}

bool overlaps(const Rect &a, const Rect &b);
bool inside(const Rect &inner, const Rect &outer);

// The Quota page (HUD-016): a band per agent with its mascot and a line per window,
// "5H [bar] 23% 2h13m", the bar filled to the percentage.
void the_quota_page_fills_each_bar_to_its_percentage()
{
    Snapshot snapshot = fixture("sessions-and-quota.json");
    snapshot.sessions.clear();
    HudState state;
    state.on_snapshot(snapshot, kNow);
    for (Orientation orientation : {Orientation::Landscape, Orientation::Portrait}) {
        const int w = frame_width(orientation);
        const int h = frame_height(orientation);
        const Rect body{0, kStatusBarHeight, w, h - kStatusBarHeight};
        Image image(w, h);
        render(image.canvas, state, View{Page::Quota}, Transport::Usb, kNow);
        image.save("quota-" + std::to_string(w));
        const Rect claude = quota_band(body, 0, 2);
        const Rect codex = quota_band(body, 1, 2);
        CHECK(inside(claude, body) && inside(codex, body) && !overlaps(claude, codex));
        // The mascot instead of the name.
        const Rect spot = quota_mascot(claude, "claude");
        CHECK(spot.w >= 96 && inside(spot, claude));
        CHECK(image.black(spot.x + 20 * spot.w / 400, spot.y + spot.h / 4, 1, spot.h / 2) == spot.h / 2);
        // Claude's five-hour bar: 23 % of its inside is filled.
        const Rect bars = quota_bars_area(claude, "claude", true);
        CHECK(inside(bars, claude) && !overlaps(bars, spot));
        const Rect bar = window_bar(bars, 0, kQuotaScale);
        CHECK(bar.w >= 120 && inside(bar, bars));
        CHECK(image.black(bar.x + 2, bar.y + bar.h / 2, bar.w - 4, 1) == (bar.w - 4) * 23 / 100);
        // The window's name on the bar's left and the figures on its right, on the same line.
        CHECK(image.black(bars.x, bar.y, bar.x - bars.x, bar.h) > 20);
        CHECK(image.black(bar.x + bar.w, bar.y, bars.x + bars.w - bar.x - bar.w, bar.h) > 40);
        // Codex has no seven-day window: no bar for it.
        const Rect codex_7d = window_bar(quota_bars_area(codex, "codex", true), 1, kQuotaScale);
        CHECK(image.black(codex_7d.x, codex_7d.y, codex_7d.w, codex_7d.h) == 0);
    }
}

void with_remain_the_bar_shows_the_part_left()
{
    Snapshot snapshot = fixture("sessions-and-quota.json");
    snapshot.sessions.clear();
    snapshot.show_remaining = true;
    HudState state;
    state.on_snapshot(snapshot, kNow);
    const Image image = draw(state, Page::Quota, Transport::Usb, kNow, "quota-remain");
    const Rect body{0, kStatusBarHeight, kWidth, kHeight - kStatusBarHeight};
    const Rect bar = window_bar(quota_bars_area(quota_band(body, 0, 2), "claude", true), 0, kQuotaScale);
    // Claude's five-hour window is 23 % used: 77 % is left.
    CHECK(image.black(bar.x + 2, bar.y + bar.h / 2, bar.w - 4, 1) == (bar.w - 4) * 77 / 100);
}

// Without mascots the band writes the agent's name where the mascot would be.
void without_mascots_the_quota_page_names_the_agents()
{
    Snapshot snapshot = fixture("sessions-and-quota.json");
    snapshot.sessions.clear();
    HudState state;
    state.on_snapshot(snapshot, kNow);
    Device device;
    device.prefs.mascots = false;
    Image image;
    render(image.canvas, state, View{Page::Quota}, Transport::Usb, kNow, Power{}, device);
    const Rect body{0, kStatusBarHeight, kWidth, kHeight - kStatusBarHeight};
    const Rect band = quota_band(body, 0, 2);
    const Rect bars = quota_bars_area(band, "claude", false);
    CHECK(image.only_black_and_white());
    CHECK(image.black(band.x, band.y, band.w, bars.y - band.y) > 100);
    const Rect bar = window_bar(bars, 0, kQuotaScale);
    CHECK(image.black(bar.x + 2, bar.y + bar.h / 2, bar.w - 4, 1) == (bar.w - 4) * 23 / 100);
}

void an_account_billed_without_windows_shows_its_spend_line()
{
    HudState state;
    state.on_snapshot(fixture("spend-and-status.json"), kNow);
    const Image image = draw(state, Page::Quota, Transport::Usb, kNow, "quota-spend");
    const Rect body{0, kStatusBarHeight, kWidth, kHeight - kStatusBarHeight};
    const Rect bars = quota_bars_area(quota_band(body, 0, 2), "claude", true);
    // The spend line first, then its percentage as a bar (0.74 %).
    const Rect first = window_bar(bars, 0, kQuotaScale);
    CHECK(image.black(bars.x, first.y, bars.w, first.h) > 200);
    const Rect bar = window_bar(bars, 1, kQuotaScale);
    CHECK(image.black(bar.x + 2, bar.y + bar.h / 2, bar.w - 4, 1) == (bar.w - 4) * 74 / 10000);
    CHECK(image.black(bar.x, bar.y, bar.w, 1) == bar.w);
}

void a_quota_not_current_shows_its_status_instead_of_bars()
{
    HudState state;
    state.on_snapshot(fixture("spend-and-status.json"), kNow);
    const Image image = draw(state, Page::Quota, Transport::Usb, kNow, "quota-status");
    const Rect body{0, kStatusBarHeight, kWidth, kHeight - kStatusBarHeight};
    const Rect bars = quota_bars_area(quota_band(body, 1, 2), "codex", true);
    // Codex is loading: "LOADING" on the first line, no bars.
    const Rect first = window_bar(bars, 0, kQuotaScale);
    CHECK(image.black(bars.x, first.y, bars.w, first.h) > 50);
    const Rect second = window_bar(bars, 1, kQuotaScale);
    CHECK(image.black(bars.x, second.y, bars.w, bars.y + bars.h - second.y) == 0);
}

void stale_data_is_marked_in_the_status_bar()
{
    HudState state;
    state.on_snapshot(fixture("empty.json"), kNow);
    const Image fresh = draw(state, Page::Sessions, Transport::WiFi, kNow, "fresh");
    const Image stale = draw(state, Page::Sessions, Transport::WiFi, kNow + 120'000, "stale");
    // "STALE 2m" in black on the white bar, after the link icon on the left (AH-343).
    CHECK(stale.black(0, 0, kWidth / 2, kStatusBarHeight) >
          fresh.black(0, 0, kWidth / 2, kStatusBarHeight) + 100);
}


// --- status bar (AH-343) ---------------------------------------------------------------------

// The left corner of the status bar, where the link icon goes.
constexpr int kCorner = 80;

bool same(const Image &a, const Image &b, int x, int y, int w, int h)
{
    for (int j = y; j < y + h; ++j)
        for (int i = x; i < x + w; ++i)
            if (a.pixel(i, j) != b.pixel(i, j)) return false;
    return true;
}

// With stale data the status bar shows no link, only STALE and its age, whichever link the data
// came over (HUD-029: the USB icon stayed after the cable was pulled).
void stale_data_shows_no_link()
{
    HudState state;
    state.on_snapshot(fixture("empty.json"), kNow);
    const Image usb = draw(state, Page::Sessions, Transport::Usb, kNow + 120'000, "stale-usb");
    const Image wifi = draw(state, Page::Sessions, Transport::WiFi, kNow + 120'000, "stale-wifi");
    const Image none = draw(state, Page::Sessions, Transport::None, kNow + 120'000, "stale-none");
    CHECK(same(usb, wifi, 0, 0, kWidth / 2, kStatusBarHeight));
    CHECK(same(usb, none, 0, 0, kWidth / 2, kStatusBarHeight));
    CHECK(usb.black(0, 0, kWidth / 2, kStatusBarHeight) > 100);  // "STALE 2m"
}

// Like the stock firmware: a white bar with the link icon at the left and the battery and its
// charge at the right, nothing in between.
void the_status_bar_is_white_with_the_link_left_and_the_battery_right()
{
    HudState state;
    state.on_snapshot(fixture("empty.json"), kNow);
    const Image image =
        draw(state, Page::Sessions, Transport::WiFi, kNow, "status-bar", Power{95, false});
    const int bar = kWidth * kStatusBarHeight;
    CHECK(image.black(0, 0, kWidth, kStatusBarHeight) < bar / 5);
    CHECK(image.black(0, 0, kCorner, kStatusBarHeight) > 40);
    CHECK(image.black(kWidth - 160, 0, 160, kStatusBarHeight) > 80);
    // Between them only the time, in the middle (HUD-015).
    CHECK(image.black(200, 0, kWidth / 2 - 60 - 200, kStatusBarHeight - 4) == 0);
    CHECK(image.black(kWidth / 2 + 60, 0, kWidth / 2 - 60 - 200, kStatusBarHeight - 4) == 0);
}

void the_link_icon_tells_usb_from_wifi_and_says_when_there_is_none()
{
    HudState state;
    state.on_snapshot(fixture("empty.json"), kNow);
    const Image usb = draw(state, Page::Sessions, Transport::Usb, kNow, "status-usb");
    const Image wifi = draw(state, Page::Sessions, Transport::WiFi, kNow, "status-wifi");
    const Image none = draw(state, Page::Sessions, Transport::None, kNow, "status-none");
    CHECK(usb.black(0, 0, kCorner, kStatusBarHeight) > 40);
    CHECK(wifi.black(0, 0, kCorner, kStatusBarHeight) > 40);
    CHECK(!same(usb, wifi, 0, 0, kCorner, kStatusBarHeight));
    CHECK(none.black(0, 0, kWidth / 2, kStatusBarHeight) > 40);
    CHECK(!same(none, usb, 0, 0, kWidth / 2, kStatusBarHeight));
}

void the_battery_fills_with_its_charge_and_a_bolt_shows_on_external_power()
{
    HudState state;
    state.on_snapshot(fixture("empty.json"), kNow);
    const auto right = [](const Image &image) {
        return image.black(kWidth - 160, 0, 160, kStatusBarHeight);
    };
    const Image low = draw(state, Page::Sessions, Transport::WiFi, kNow, "battery-10", Power{10, false});
    const Image high = draw(state, Page::Sessions, Transport::WiFi, kNow, "battery-90", Power{90, false});
    const Image plugged =
        draw(state, Page::Sessions, Transport::Usb, kNow, "battery-external", Power{90, true});
    const Image unknown = draw(state, Page::Sessions, Transport::WiFi, kNow, "battery-unknown");
    CHECK(right(high) > right(low) + 100);
    CHECK(right(plugged) > right(high) + 20);
    // On the cable with the charger held off (HUD-045) a plug shows instead of the bolt.
    const Image held =
        draw(state, Page::Sessions, Transport::Usb, kNow, "battery-external-held", Power{90, true, false});
    CHECK(right(held) > right(high) + 20);
    CHECK(!same(held, plugged, kWidth - 160, 0, 160, kStatusBarHeight));
    // Without a reading the outline and "--%" still show.
    CHECK(right(unknown) > 40);
    CHECK(!same(unknown, low, kWidth - 160, 0, 160, kStatusBarHeight));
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

// --- orientation -----------------------------------------------------------------------------

void standing_on_an_edge_picks_the_orientation_and_lying_flat_keeps_it()
{
    CHECK(orientation_for(Gravity::ArrowDown, Orientation::Portrait) == Orientation::Landscape);
    CHECK(orientation_for(Gravity::ArrowUp, Orientation::Landscape) ==
          Orientation::LandscapeFlipped);
    // Checked on the device: standing on the ArrowLeft edge reads upright with the frame turned a
    // quarter clockwise.
    CHECK(orientation_for(Gravity::ArrowLeft, Orientation::Landscape) == Orientation::Portrait);
    CHECK(orientation_for(Gravity::ArrowRight, Orientation::Landscape) ==
          Orientation::PortraitFlipped);
    for (Gravity flat : {Gravity::FaceUp, Gravity::FaceDown, Gravity::Unknown}) {
        CHECK(orientation_for(flat, Orientation::PortraitFlipped) == Orientation::PortraitFlipped);
    }
    CHECK(frame_width(Orientation::Portrait) == 480 && frame_height(Orientation::Portrait) == 800);
    CHECK(frame_width(Orientation::PortraitFlipped) == 480);
    CHECK(frame_width(Orientation::LandscapeFlipped) == 800 &&
          frame_height(Orientation::LandscapeFlipped) == 480);
}

void a_turned_frame_keeps_every_pixel_and_its_top_left_goes_where_the_device_points()
{
    struct Case {
        Orientation orientation;
        int corner_x, corner_y;  // Where the frame's top-left 10 x 10 square lands on the panel.
        int edge_x, edge_y, edge_w, edge_h;  // Where a mark on its top edge, x 30..39, lands.
    };
    const Case cases[] = {
        {Orientation::Landscape, 0, 0, 30, 0, 10, 2},
        {Orientation::LandscapeFlipped, 790, 470, 760, 478, 10, 2},
        {Orientation::Portrait, 790, 0, 798, 30, 2, 10},
        {Orientation::PortraitFlipped, 0, 470, 0, 440, 2, 10},
    };
    for (const Case &c : cases) {
        Image frame(frame_width(c.orientation), frame_height(c.orientation));
        frame.canvas.clear(GrayLevel::White);
        frame.canvas.fill_rect(0, 0, 10, 10, GrayLevel::Black);
        frame.canvas.fill_rect(30, 0, 10, 2, GrayLevel::Black);
        Image panel;
        panel.canvas.clear(GrayLevel::White);
        rotate_into(frame.canvas, panel.canvas, c.orientation);
        CHECK(panel.black(0, 0, kWidth, kHeight) == 120);
        CHECK(panel.black(c.corner_x, c.corner_y, 10, 10) == 100);
        CHECK(panel.black(c.edge_x, c.edge_y, c.edge_w, c.edge_h) == 20);
    }
}

// Standing still (1 g along the axis the arrow names); `jolt` adds movement.
Reading standing(Gravity gravity, float jolt = 0)
{
    Reading r;
    switch (gravity) {
    case Gravity::ArrowDown: r.x = -1; break;
    case Gravity::ArrowUp: r.x = 1; break;
    case Gravity::ArrowRight: r.y = -1; break;
    case Gravity::ArrowLeft: r.y = 1; break;
    default: r.z = 1; break;
    }
    r.x += jolt;
    return r;
}

// Feeds a reading every 100 ms from `from` to `to`; returns what is shown at the end.
Orientation hold(Settler &settler, Gravity gravity, int64_t from, int64_t to, float jolt = 0)
{
    Orientation shown = Orientation::Landscape;
    for (int64_t ms = from; ms <= to; ms += 100) {
        shown = settler.feed(standing(gravity, (ms / 100) % 2 == 0 ? jolt : -jolt), ms);
    }
    return shown;
}

// The pace of a five-hour window against an even burn (HUD-054): the time gone, and the figure
// after it: 0 on pace, how long before its reset the quota runs out, or the use at the reset.
void a_window_burns_at_a_pace()
{
    const int64_t reset = 100'000;
    const auto at = [&](int64_t gone_s, int used) {
        Window w;
        w.present = true;
        w.used = used;
        w.has_resets = true;
        w.resets = reset;
        return pace_of(w, kFiveHourS, reset - kFiveHourS + gone_s);
    };
    // 1:30 gone, 70 % used: at that rate it runs out after 2:08, 2:51 before the reset.
    const BurnPace fast = at(5400, 70);
    CHECK(fast.timed && fast.known && !fast.on_pace);
    CHECK(std::fabs(fast.time_share - 0.3) < 1e-9);
    CHECK(pace_text(fast) == "-2h51m");
    // 2:30 gone, 50 % used: on pace.
    const BurnPace even = at(9000, 50);
    CHECK(even.on_pace && pace_text(even) == "0");
    // 3:00 gone, 50 % used: 83 % at the reset.
    const BurnPace slow = at(10800, 50);
    CHECK(slow.known && !slow.on_pace && slow.projected == 83 && pace_text(slow) == "~83%");
    CHECK(pace_text(at(10800, 0)) == "~0%");
    // Shown as the part left, the use at the reset reads as what is left then.
    CHECK(pace_text(slow, true) == "~17%" && pace_text(fast, true) == "-2h51m" && pace_text(even, true) == "0");
    // Within the first 5 % the time bar holds but no figure.
    const BurnPace early = at(600, 4);
    CHECK(early.timed && !early.known && pace_text(early).empty());
    // Without a reset time, or past it, nothing.
    Window untimed;
    untimed.present = true;
    untimed.used = 50;
    CHECK(!pace_of(untimed, kFiveHourS, 0).timed);
    CHECK(!at(kFiveHourS + 10, 50).timed);
    CHECK(window_seconds(0) == kFiveHourS && window_seconds(1) == kSevenDayS);
}

Snapshot burning(int64_t now, int used_5h, int64_t resets_5h)
{
    Snapshot s;
    s.now = now;
    Quota q;
    q.agent = "claude";
    q.five_hour.present = true;
    q.five_hour.used = used_5h;
    q.five_hour.has_resets = true;
    q.five_hour.resets = resets_5h;
    s.usage.push_back(q);
    return s;
}

// The log keeps a sample when a window is first seen and when its use changes; a reset starts it
// again; it stays bounded (HUD-054).
void the_burn_log_keeps_each_change_of_a_window()
{
    BurnLog log;
    log.feed(burning(1000, 10, 18'000));
    log.feed(burning(1100, 10, 18'000));
    log.feed(burning(1200, 12, 18'030));  // the reset moved a little: the same window
    const auto &points = log.points("claude", 0);
    CHECK(points.size() == 2);
    CHECK(points.size() == 2 && points[1].t == 1200 && points[1].used == 12);
    CHECK(log.points("claude", 1).empty() && log.points("codex", 0).empty());
    // The window reset: a new one.
    log.feed(burning(20'000, 1, 38'000));
    CHECK(log.points("claude", 0).size() == 1 && log.points("claude", 0)[0].used == 1);
    // Its use fell without the reset moving: a new one too.
    log.feed(burning(20'100, 3, 38'000));
    log.feed(burning(20'200, 0, 38'000));
    CHECK(log.points("claude", 0).size() == 1 && log.points("claude", 0)[0].used == 0);
    // Bounded, the first and the last kept.
    BurnLog rising;
    for (int i = 0; i <= 300; ++i) rising.feed(burning(i * 10, i, 50'000));
    const auto &kept = rising.points("claude", 0);
    CHECK(kept.size() <= BurnLog::kMaxPoints && kept.size() > BurnLog::kMaxPoints / 2);
    CHECK(!kept.empty() && kept.front().used == 0 && kept.back().used == 300);
    for (size_t i = 1; i < kept.size(); ++i) CHECK(kept[i].t > kept[i - 1].t);
}

// The state feeds the log with each snapshot.
void the_state_logs_the_burn()
{
    HudState state;
    state.on_snapshot(fixture("sessions-and-quota.json"), kNow);
    CHECK(state.burn().points("claude", 0).size() == 1);
    CHECK(state.burn().points("claude", 1).size() == 1);
    CHECK(state.burn().points("codex", 0).size() == 1);
    CHECK(state.burn().points("codex", 1).empty());
    // Heartbeats count as data: one after a break resumes the log.
    const int64_t later = fixture("sessions-and-quota.json").now + BurnLog::kGapS + 60;
    state.on_heartbeat(later, kNow + 1000);
    CHECK(state.burn().points("claude", 0).size() == 2 && state.burn().points("claude", 0).back().gap);
}

// A sharp rise is a step: 20 % within 10 minutes after an even burn; an even burn has none.
void a_sharp_rise_is_a_step()
{
    const int64_t start = 0;
    std::vector<BurnPoint> even;
    for (int i = 0; i <= 40; ++i) even.push_back({i * 180, i});  // 1 % every 3 minutes
    CHECK(burn_steps(even, start, kFiveHourS).empty());
    std::vector<BurnPoint> stepped = even;
    for (int i = 1; i <= 4; ++i) stepped.push_back({40 * 180 + i * 150, 40 + 8 * i});
    const std::vector<size_t> steps = burn_steps(stepped, start, kFiveHourS);
    CHECK(steps.size() == 1);
    CHECK(steps.size() == 1 && stepped[steps[0]].t > 40 * 180);
    // An hour without data, 20 % more after it: as fast as before, so no step; the rate counts
    // the time between the samples, not the quarter of an hour, and a break ends a run.
    for (bool marked : {true, false}) {
        std::vector<BurnPoint> resumed = even;
        resumed.push_back({40 * 180 + 3600, 60, marked});
        resumed.push_back({40 * 180 + 3700, 61});
        CHECK(burn_steps(resumed, start, kFiveHourS).empty());
    }
}

// A break in the data (HUD-054): ten minutes and more without a snapshot or a heartbeat. The log
// ends the samples before it where the data stopped and marks the first after it; the graph leaves
// the break empty.
void a_break_in_the_data_leaves_a_gap()
{
    BurnLog log;
    log.feed(burning(1000, 10, 18'000));
    log.seen(1200);  // a heartbeat
    log.feed(burning(1200 + BurnLog::kGapS + 1, 20, 18'000));
    const auto &points = log.points("claude", 0);
    CHECK(points.size() == 3);
    if (points.size() == 3) {
        CHECK(points[1].t == 1200 && points[1].used == 10 && !points[1].gap);
        CHECK(points[2].used == 20 && points[2].gap);
    }
    // A heartbeat after a break resumes at the same use.
    BurnLog quiet;
    quiet.feed(burning(1000, 10, 18'000));
    quiet.seen(1000 + BurnLog::kGapS + 5);
    const auto &resumed = quiet.points("claude", 0);
    CHECK(resumed.size() == 2 && resumed.back().gap && resumed.back().used == 10);
    // Shorter silences are no break; a heartbeat within it keeps the log as it was.
    BurnLog steady;
    steady.feed(burning(1000, 10, 18'000));
    steady.seen(1000 + BurnLog::kGapS - 5);
    steady.feed(burning(1000 + 2 * BurnLog::kGapS - 10, 11, 18'000));
    CHECK(steady.points("claude", 0).size() == 2 && !steady.points("claude", 0).back().gap);
    // The graph's runs: from each break to the next.
    const std::vector<BurnPoint> runs = {{0, 1}, {100, 2}, {2000, 5, true}, {2100, 6}, {5000, 9, true}};
    const auto segments = burn_segments(runs);
    CHECK(segments.size() == 3);
    if (segments.size() == 3) {
        CHECK(segments[0].first == 0 && segments[0].second == 2);
        CHECK(segments[1].first == 2 && segments[1].second == 4);
        CHECK(segments[2].first == 4 && segments[2].second == 5);
    }
    CHECK(burn_segments({}).empty());
}

// Quota's views: bars, pace, graph, text; the Dashboard shows the pace and the graph as a mark on
// its bars and the text as lines (HUD-054).
void the_quota_view_sets_the_dashboards_quota()
{
    CHECK(view_count(Page::Quota) == 4);
    CHECK(quota_style(0) == QuotaStyle::Bars);
    CHECK(quota_style(1) == QuotaStyle::Pace);
    CHECK(quota_style(2) == QuotaStyle::Graph);
    CHECK(quota_style(3) == QuotaStyle::Lines);
    CHECK(dashboard_quota_style(0) == QuotaStyle::Bars);
    CHECK(dashboard_quota_style(1) == QuotaStyle::Marker);
    CHECK(dashboard_quota_style(2) == QuotaStyle::Marker);
    CHECK(dashboard_quota_style(3) == QuotaStyle::Lines);
}

void the_side_down_follows_the_axis_that_carries_gravity()
{
    CHECK(gravity_of(-0.98F, 0.1F, 0.1F) == Gravity::ArrowDown);
    CHECK(gravity_of(0.9F, 0, 0.2F) == Gravity::ArrowUp);
    CHECK(gravity_of(0.1F, -0.95F, 0) == Gravity::ArrowRight);
    CHECK(gravity_of(0, 0.8F, 0.3F) == Gravity::ArrowLeft);
    CHECK(gravity_of(0.2F, 0.1F, 0.97F) == Gravity::FaceUp);
    CHECK(gravity_of(0, 0, -1) == Gravity::FaceDown);
    // Halfway between two sides, neither carries 0.7 g.
    CHECK(gravity_of(-0.6F, -0.6F, 0) == Gravity::Unknown);
}

// Leaning up to 60 degrees from upright, the side down still counts (HUD-053): upside down and
// leaning 45 degrees back, gravity splits evenly between the panel's plane and its face.
void the_side_down_counts_while_the_device_leans()
{
    CHECK(gravity_of(0.71F, 0, 0.71F) == Gravity::ArrowUp);
    CHECK(gravity_of(-0.6F, 0.05F, -0.8F) == Gravity::ArrowDown);
    CHECK(gravity_of(0.05F, -0.55F, 0.83F) == Gravity::ArrowRight);
    CHECK(gravity_of(0, 0.5F, -0.86F) == Gravity::ArrowLeft);
    // Within 30 degrees of lying flat it lies.
    CHECK(gravity_of(0.45F, 0, 0.89F) == Gravity::FaceUp);
    // Leaning, and halfway between two sides: neither.
    CHECK(gravity_of(0.45F, 0.45F, 0.77F) == Gravity::Unknown);
}

void a_new_orientation_shows_once_the_device_stood_still_in_it()
{
    Settler settler;
    CHECK(hold(settler, Gravity::ArrowLeft, 0, 200) == Orientation::Landscape);
    CHECK(settler.pending());
    CHECK(hold(settler, Gravity::ArrowLeft, 300, 300) == Orientation::Portrait);
    CHECK(!settler.pending());
}

// A reading at `degrees` in the panel's plane: 180 stands on the landscape edge, 90 on the portrait
// one, -90 portrait flipped, 0 landscape flipped.
Reading at_angle(double degrees)
{
    const double r = degrees * 3.14159265358979 / 180;
    return Reading{static_cast<float>(std::cos(r)), static_cast<float>(std::sin(r)), 0.2F};
}

void turning_the_device_over_does_not_stop_at_the_sideways_layout()
{
    Settler settler;
    hold(settler, Gravity::ArrowDown, 0, 500);
    // Over in a second, 180 degrees a second: it passes the side without stopping.
    Orientation shown = Orientation::Landscape;
    for (int64_t ms = 600; ms <= 1600; ms += 80) shown = settler.feed(at_angle(180 - (ms - 600) * 0.18), ms);
    CHECK(shown == Orientation::Landscape);
    CHECK(hold(settler, Gravity::ArrowUp, 1680, 2600) == Orientation::LandscapeFlipped);
}

// A hand still turning holds the turn back, however close it passes to an edge (HUD-060).
void a_hand_still_turning_holds_the_turn_back()
{
    Settler settler;
    hold(settler, Gravity::ArrowDown, 0, 500);
    // Slowly, 120 degrees a second, from landscape to portrait and on past it.
    Orientation shown = Orientation::Landscape;
    for (int64_t ms = 600; ms <= 1600; ms += 80) shown = settler.feed(at_angle(180 - (ms - 600) * 0.12), ms);
    CHECK(shown == Orientation::Landscape);
}

// Jolts along gravity, as each step of a walk gives, leave its direction alone: the turn shows
// (HUD-060). Before, any change of 0.2 g between readings held it back for as long as they came.
void jolts_along_gravity_do_not_hold_the_turn_back()
{
    Settler settler;
    CHECK(hold(settler, Gravity::ArrowUp, 0, 1500, 0.3F) == Orientation::LandscapeFlipped);
}

// Samples read every 100 ms from a sensor that takes one every 80 ms come one or two at a time;
// they are timed 80 ms apart all the same (HUD-060).
void fifo_samples_are_timed_at_the_sensors_rate()
{
    SampleClock clock(80);
    std::vector<int64_t> times;
    // Reads at 1000, 1100, 1200, 1300, 1400 taking 1, 1, 2, 1, 1 samples.
    const size_t counts[] = {1, 1, 2, 1, 1};
    for (size_t r = 0; r < 5; ++r) {
        for (size_t i = 0; i < counts[r]; ++i) times.push_back(clock.stamp(1000 + 100 * static_cast<int64_t>(r), i, counts[r]));
    }
    CHECK(times.size() == 6);
    for (size_t i = 1; i < times.size(); ++i) CHECK(times[i] - times[i - 1] == 80);
    CHECK(times.back() <= 1400);
    // After a second without samples it starts again from the read.
    CHECK(clock.stamp(3000, 0, 1) == 3000);
}

// A sensor a little faster than its nominal rate brings more samples than the reads' pace: their
// times keep moving on, never back (HUD-060; on the Sticky 8 of 461 went 20 ms back).
void fifo_sample_times_never_go_back()
{
    SampleClock clock(80);
    int64_t last = -1;
    bool forward = true;
    for (int64_t r = 0; r < 50; ++r) {
        const size_t count = r % 4 == 3 ? 2 : 1;  // 5 samples every 4 reads of 100 ms: 80 ms each
        for (size_t i = 0; i < count; ++i) {
            const int64_t at = clock.stamp(1000 + 100 * r - (r * 3), i, count);  // reads drift 3 ms
            if (at <= last) forward = false;
            last = at;
        }
    }
    CHECK(forward);
}

// The walk the owner recorded on the Sticky (HUD-060): 16 quarter turns clockwise, each held for 2
// to 4 s while walking. Each shows once, in order, and none while walking before the first.
// The turns a recorded walk (ms x y z in mg a line) shows, in order, with their times.
std::vector<std::pair<int64_t, Orientation>> replay_walk(const std::string &name)
{
    std::ifstream file(g_fixtures + "/imu/" + name);
    CHECK(file.good());
    Settler settler;
    Orientation shown = Orientation::Landscape;
    std::vector<std::pair<int64_t, Orientation>> turns;
    std::string line;
    while (std::getline(file, line)) {
        if (line.empty() || line[0] == '#') continue;
        int64_t ms = 0;
        int x = 0, y = 0, z = 0;
        std::istringstream(line) >> ms >> x >> y >> z;
        const Orientation now = settler.feed(Reading{x / 1000.0F, y / 1000.0F, z / 1000.0F}, ms);
        if (now != shown) turns.emplace_back(ms, now);
        shown = now;
    }
    return turns;
}

// A second walk on the Sticky (HUD-060), the device often leaning far back: under 0.5 g in the
// panel's plane, about 0.44 g, the turns at 400.5 s and 420.9 s showed 5 and 3.6 s late. Each shows
// within about a second; the fast double turn at 427 s goes straight to its end.
void a_walk_leaning_back_shows_each_turn_in_time()
{
    const auto turns = replay_walk("walk-leaning.txt");
    using O = Orientation;
    const O expected[] = {O::PortraitFlipped, O::LandscapeFlipped, O::Portrait, O::Landscape, O::PortraitFlipped,
                          O::LandscapeFlipped, O::Portrait, O::Landscape, O::PortraitFlipped, O::LandscapeFlipped,
                          O::Portrait, O::Landscape, O::PortraitFlipped, O::LandscapeFlipped, O::Portrait,
                          O::LandscapeFlipped, O::Landscape};
    CHECK(turns.size() == 17);
    for (size_t i = 0; i < turns.size() && i < 17; ++i) CHECK(turns[i].second == expected[i]);
    CHECK(turns.size() == 17 && turns[7].first < 402'000 && turns[14].first < 422'500);
}

void a_walk_with_turns_shows_each_turn_once()
{
    const auto turns = replay_walk("walk.txt");
    const Orientation round[] = {Orientation::PortraitFlipped, Orientation::LandscapeFlipped, Orientation::Portrait,
                                 Orientation::Landscape};
    CHECK(turns.size() == 16);
    for (size_t i = 0; i < turns.size() && i < 16; ++i) CHECK(turns[i].second == round[i % 4]);
    CHECK(!turns.empty() && turns.front().first > 306'000);
}

// A hand that just put the device down still shakes it a little; on the device the turn took
// 0.5-1.2 s to settle instead of 0.3 s. Such a tremor must not hold the turn back.
void a_hand_tremor_does_not_hold_the_turn_back()
{
    Settler settler;
    CHECK(hold(settler, Gravity::ArrowLeft, 0, 300, 0.08F) == Orientation::Portrait);
}

void lying_flat_keeps_what_is_shown_and_waits_for_nothing()
{
    Settler settler(Orientation::PortraitFlipped);
    CHECK(hold(settler, Gravity::FaceUp, 0, 3000) == Orientation::PortraitFlipped);
    CHECK(!settler.pending());
}

// Every page of either orientation, drawn into an area with a margin around it: the margin stays
// white, so no text runs past the page.
void every_page_stays_inside_its_area_in_either_orientation()
{
    constexpr int kMargin = 40;
    Snapshot working = fixture("sessions-and-quota.json");
    working.sessions[0].state = State::Working;
    struct Page_ {
        const char *name;
        std::function<void(HudState &)> setup;
        View page;
        int64_t at;
    };
    const Page_ pages[] = {
        {"waiting", [](HudState &) {}, Page::Sessions, kNow},
        {"needs-you", [](HudState &s) { s.on_snapshot(fixture("sessions-and-quota.json"), kNow); },
         View{Page::Sessions, true}, kNow},
        {"sessions", [&](HudState &s) { s.on_snapshot(working, kNow); }, Page::Sessions, kNow},
        {"truncated", [](HudState &s) { s.on_snapshot(fixture("truncated.json"), kNow); },
         Page::Sessions, kNow},
        {"quota", [&](HudState &s) { s.on_snapshot(working, kNow); }, Page::Quota, kNow},
        {"agent", [](HudState &s) { s.on_snapshot(fixture("sessions-and-quota.json"), kNow); },
         Page::Agent, kNow},
        {"dashboard", [](HudState &s) { s.on_snapshot(fixture("sessions-and-quota.json"), kNow); },
         Page::Dashboard, kNow},
        {"quota-spend", [](HudState &s) { s.on_snapshot(fixture("spend-and-status.json"), kNow); },
         Page::Quota, kNow},
        {"stale", [&](HudState &s) { s.on_snapshot(working, kNow); }, Page::Sessions,
         kNow + 4'000'000},
        {"reprovision",
         [&](HudState &s) {
             s.on_snapshot(working, kNow);
             s.set_problem(Problem::Reprovision);
         },
         Page::Sessions, kNow},
        {"update-firmware",
         [&](HudState &s) {
             s.on_snapshot(working, kNow);
             s.set_problem(Problem::UpdateFirmware);
         },
         Page::Sessions, kNow},
    };
    for (Orientation orientation : {Orientation::Landscape, Orientation::Portrait}) {
        const int w = frame_width(orientation);
        const int h = frame_height(orientation);
        for (const Page_ &p : pages) {
            HudState state;
            p.setup(state);
            Image sheet(w + 2 * kMargin, h + 2 * kMargin);
            sheet.canvas.clear(GrayLevel::White);
            render(sheet.canvas, Rect{kMargin, kMargin, w, h}, state, p.page, Transport::None,
                   p.at);
            sheet.save(std::string("area-") + (w > h ? "landscape-" : "portrait-") + p.name);
            const int outside = sheet.black(0, 0, sheet.w, kMargin) +
                                sheet.black(0, kMargin + h, sheet.w, kMargin) +
                                sheet.black(0, kMargin, kMargin, h) +
                                sheet.black(kMargin + w, kMargin, kMargin, h);
            if (outside != 0) std::fprintf(stderr, "  %s %dx%d: %d px outside\n", p.name, w, h, outside);
            CHECK(outside == 0);
            // Something is drawn on the page itself.
            CHECK(sheet.black(kMargin, kMargin + kStatusBarHeight, w, h - kStatusBarHeight) > 200);
        }
    }
}

// Each Sessions row has the agent and its state on the first line and the session name and folder
// under them, in either orientation and either view (HUD-016).
void sessions_rows_show_the_name_and_folder()
{
    Snapshot full = fixture("sessions-and-quota.json");
    full.sessions[0].state = State::Working;
    Snapshot no_name = full;
    no_name.sessions[0].name.clear();
    Snapshot no_folder = full;
    no_folder.sessions[0].folder.clear();
    for (Orientation orientation : {Orientation::Landscape, Orientation::Portrait}) {
        const int w = frame_width(orientation);
        const int h = frame_height(orientation);
        for (int view : {0, 1}) {
            Device device;
            if (view == 1) device.prefs = change_both(device.prefs, Page::Sessions);
            const auto drawn = [&](const Snapshot &snapshot) {
                HudState state;
                state.on_snapshot(snapshot, kNow);
                Image image(w, h);
                render(image.canvas, state, View{Page::Sessions}, Transport::Usb, kNow, Power{}, device);
                return image;
            };
            const Image all = drawn(full);
            all.save("sessions-" + std::to_string(w) + "-" + std::to_string(view));
            const Image nameless = drawn(no_name);
            const Image folderless = drawn(no_folder);
            const Rect second_line{0, kStatusBarHeight + kSessionRowHeight / 2, w, kSessionRowHeight / 2 - 2};
            CHECK(all.black(0, kStatusBarHeight, w, kSessionRowHeight / 2) > 200);
            CHECK(all.black(second_line.x, second_line.y, second_line.w, second_line.h) > 100);
            CHECK(!same(all, nameless, second_line.x, second_line.y, second_line.w, second_line.h));
            CHECK(!same(all, folderless, second_line.x, second_line.y, second_line.w, second_line.h));
            // The Codex session has neither: nothing under its first line (right of its mascot).
            CHECK(all.black(100, kStatusBarHeight + kSessionRowHeight + kSessionRowHeight / 2, w - 100,
                            kSessionRowHeight / 2 - 2) == 0);
        }
    }
}

// A name and folder too long for one line go onto two: the name wraps, the folder at the right of
// the second line beside the name's rest; what still does not fit is cut and marked; one label alone
// wraps onto two lines (HUD-028).
void a_long_name_and_folder_take_two_lines()
{
    using Lines = std::vector<std::pair<std::string, std::string>>;
    CHECK((name_and_folder("Fix the build", "aHerald", 30) == Lines{{"Fix the build", "aHerald"}}));
    CHECK((name_and_folder("aherald-hud session smoke test", "aHerald-hud", 30) ==
           Lines{{"aherald-hud session smoke test", ""}, {"", "aHerald-hud"}}));
    CHECK((name_and_folder(std::string(40, 'x'), std::string(40, 'y'), 30) ==
           Lines{{std::string(30, 'x'), ""}, {std::string(10, 'x'), std::string(17, 'y') + ".."}}));
    CHECK((name_and_folder("aherald-hud session smoke test with a long name too", "aHerald-hud", 32) ==
           Lines{{"aherald-hud session smoke test", ""}, {"with a long name too", "aHerald-hud"}}));
    CHECK((name_and_folder("hud-snapshot-session-name", "", 18) == Lines{{"hud-snapshot-", ""}, {"session-name", ""}}));
    CHECK((name_and_folder("Fix the long build now please", "", 10) == Lines{{"Fix the", ""}, {"long bui..", ""}}));
    CHECK((name_and_folder("", "repos/aHerald_hud", 10) == Lines{{"", "repos/"}, {"", "aHerald_.."}}));
    CHECK(name_and_folder("", "", 30).empty());
}

// On Sessions a name and folder too long for one line draw the folder on a second line inside the
// row, in either orientation (HUD-028, seen in portrait with the folder lost).
void a_long_session_label_draws_the_folder_on_a_second_line()
{
    Snapshot full = fixture("sessions-and-quota.json");
    full.sessions[0].name = "aherald-hud session smoke test with a long name too";
    full.sessions[0].folder = "aHerald-hud";
    Snapshot no_folder = full;
    no_folder.sessions[0].folder.clear();
    for (Orientation orientation : {Orientation::Landscape, Orientation::Portrait}) {
        const int w = frame_width(orientation);
        const int h = frame_height(orientation);
        const auto drawn = [&](const Snapshot &snapshot) {
            HudState state;
            state.on_snapshot(snapshot, kNow);
            Image image(w, h);
            render(image.canvas, state, View{Page::Sessions}, Transport::Usb, kNow, Power{}, Device{});
            return image;
        };
        const Image all = drawn(full);
        all.save("sessions-long-label-" + std::to_string(w));
        const Image folderless = drawn(no_folder);
        const int top = kStatusBarHeight;
        // The second line, under the first line of the name: the folder is drawn there.
        CHECK(!same(all, folderless, w / 2, top + 66, w / 2, 12));
        // Nothing reaches the row's rule.
        CHECK(all.black(0, top + kSessionRowHeight - 6, w, 4) == 0);
    }
}

// The second view of Sessions draws the mascot instead of the agent's name where there is one.
void the_second_sessions_view_draws_mascots()
{
    Snapshot snapshot = fixture("sessions-and-quota.json");
    snapshot.sessions[0].state = State::Working;
    HudState state;
    state.on_snapshot(snapshot, kNow);
    Device device;
    device.prefs = change_both(device.prefs, Page::Sessions);
    for (Orientation orientation : {Orientation::Landscape, Orientation::Portrait}) {
        const int w = frame_width(orientation);
        const int h = frame_height(orientation);
        Image image(w, h);
        render(image.canvas, state, View{Page::Sessions}, Transport::Usb, kNow, Power{}, device);
        for (int i = 0; i < 2; ++i) {
            const Rect row{0, kStatusBarHeight + i * kSessionRowHeight, w, kSessionRowHeight};
            const Rect spot = row_mascot(row, snapshot.sessions[static_cast<size_t>(i)].harness);
            CHECK(spot.w == 64 && spot.h == 64 && spot.y >= row.y && spot.y + spot.h <= row.y + row.h);
            // The fixture frame's left side, black down its middle.
            CHECK(image.black(spot.x + 20 * spot.w / 400, spot.y + spot.h / 4, 1, spot.h / 2) == spot.h / 2);
        }
        // Goose has no mascot: its name is written there instead.
        const Rect goose{0, kStatusBarHeight + 2 * kSessionRowHeight, w, kSessionRowHeight};
        CHECK(row_mascot(goose, "goose").w == 0);
        CHECK(image.black(goose.x, goose.y, 200, kSessionRowHeight / 2) > 100);
    }
}

// A long session name or folder wraps onto lines at its separators instead of shrinking to fit
// (HUD-016, seen on the Sticky with "hud-snapshot-session-name").
void long_names_wrap_at_their_separators()
{
    using Lines = std::vector<std::string>;
    CHECK((wrap("hud-snapshot-session-name", 18, 2) == Lines{"hud-snapshot-", "session-name"}));
    CHECK((wrap("Fix the build", 18, 2) == Lines{"Fix the build"}));
    CHECK((wrap("Fix the long build now", 10, 3) == Lines{"Fix the", "long build", "now"}));
    CHECK((wrap("repos/aHerald_hud", 8, 3) == Lines{"repos/", "aHerald_", "hud"}));
    CHECK((wrap("abcdefghij", 4, 2) == Lines{"abcd", "efgh"}));
    CHECK(wrap("", 4, 2).empty());
}

// The scale is chosen by the text's length: one line at the full scale when it fits, wrapped at the
// same scale when that fits, smaller only after that.
void names_keep_their_scale_while_two_lines_hold_them()
{
    using Lines = std::vector<std::string>;
    const int width = 24 * 18;  // 24 characters at scale 3
    const Fitted short_name = fit_lines("Fix the build", 3, 2, width, 2);
    CHECK(short_name.scale == 3 && (short_name.lines == Lines{"Fix the build"}));
    const Fitted long_name = fit_lines("hud-snapshot-session-name-for-the-hud", 3, 2, width, 2);
    CHECK(long_name.scale == 3 && (long_name.lines == Lines{"hud-snapshot-session-", "name-for-the-hud"}));
    const std::string longer(60, 'x');
    const Fitted smaller = fit_lines(longer, 3, 2, width, 2);
    CHECK(smaller.scale == 2 && (smaller.lines == Lines{std::string(36, 'x'), std::string(24, 'x')}));
    const Fitted cut = fit_lines(std::string(100, 'x'), 3, 2, width, 2);
    CHECK(cut.scale == 2 && cut.lines.size() == 2 && cut.lines[1].size() == 36);
}

// A session's first line reads alike everywhere (the owner, 2026-12-04): the agent where no mascot
// stands for it and the state, then how long.
void a_session_status_reads_agent_state_and_time()
{
    using Pair = std::pair<std::string, std::string>;
    Session session;
    session.harness = "claude";
    session.state = State::Working;
    session.since = kNow - 50;
    CHECK((session_status(session, kNow, true) == Pair{"CLAUDE WORKS", "50s"}));
    CHECK((session_status(session, kNow, false) == Pair{"WORKS", "50s"}));
}

// The session name and the folder share a line, one at each end; too long, each is cut and marked.
void two_labels_share_a_line()
{
    using Pair = std::pair<std::string, std::string>;
    CHECK((fit_pair("Fix the build", "aHerald", 30) == Pair{"Fix the build", "aHerald"}));
    CHECK((fit_pair("aherald-hud session smoke test", "aHerald-hud", 30) ==
           Pair{"aherald-hud sess..", "aHerald-hud"}));
    CHECK((fit_pair(std::string(30, 'x'), std::string(30, 'y'), 30) ==
           Pair{std::string(12, 'x') + "..", std::string(13, 'y') + ".."}));
    CHECK((fit_pair("Fix the build", "", 30) == Pair{"Fix the build", ""}));
}

// An agent card keeps its parts inside it and apart, standing tall or wide, with or without a
// mascot or a name.
void the_agent_card_keeps_its_parts_inside_and_apart()
{
    for (const Rect &card : {Rect{0, 48, 480, 752}, Rect{0, 48, 800, 432}, Rect{0, 48, 392, 432}}) {
        for (int mascot : {0, 120}) {
            for (int name : {0, 6}) {
                const AgentCard c = agent_card(card, mascot, name);
                CHECK(inside(c.words, card) && c.words.w > 0 && c.words.h > 0);
                if (mascot > 0) CHECK(inside(c.mascot, card) && !overlaps(c.mascot, c.words));
                if (name > 0) CHECK(inside(c.name, card) && !overlaps(c.name, c.words));
                if (mascot > 0 && name > 0) CHECK(!overlaps(c.mascot, c.name));
            }
        }
    }
}

// Agent's first view writes the session name and the folder under what the agent does.
void agent_shows_the_name_and_folder()
{
    Snapshot full = fixture("sessions-and-quota.json");
    Snapshot no_name = full;
    no_name.sessions[0].name.clear();
    Snapshot no_folder = full;
    no_folder.sessions[0].folder.clear();
    for (Orientation orientation : {Orientation::Landscape, Orientation::Portrait}) {
        const int w = frame_width(orientation);
        const int h = frame_height(orientation);
        const auto drawn = [&](const Snapshot &snapshot) {
            HudState state;
            state.on_snapshot(snapshot, kNow);
            Image image(w, h);
            render(image.canvas, state, View{Page::Agent}, Transport::Usb, kNow);
            return image;
        };
        const Image all = drawn(full);
        Snapshot long_name = full;
        long_name.sessions[0].name = "hud-snapshot-session-name";
        drawn(long_name).save("agent-long-name-" + std::to_string(w));
        CHECK(!same(all, drawn(no_name), 0, kStatusBarHeight, w, h - kStatusBarHeight));
        CHECK(!same(all, drawn(no_folder), 0, kStatusBarHeight, w, h - kStatusBarHeight));
    }
}

// Agent's second view halves the page: Claude's first session in one half, Codex's in the other,
// each with its mascot; a half without a session of its agent stays empty.
void agent_second_view_halves_claude_and_codex()
{
    HudState state;
    state.on_snapshot(fixture("sessions-and-quota.json"), kNow);
    Snapshot claude_only = fixture("sessions-and-quota.json");
    claude_only.sessions.erase(claude_only.sessions.begin() + 1);
    HudState alone;
    alone.on_snapshot(claude_only, kNow);
    Device device;
    device.prefs = change_both(device.prefs, Page::Agent);
    for (Orientation orientation : {Orientation::Landscape, Orientation::Portrait}) {
        const int w = frame_width(orientation);
        const int h = frame_height(orientation);
        const Rect area{0, 0, w, h};
        const Rect claude = agent_half(area, 0);
        const Rect codex = agent_half(area, 1);
        CHECK(claude.y >= kStatusBarHeight && codex.y >= kStatusBarHeight);
        CHECK(!overlaps(claude, codex) && inside(claude, area) && inside(codex, area));
        CHECK(claude.w * claude.h > w * (h - kStatusBarHeight) / 3);
        CHECK(w > h ? codex.x > claude.x : codex.y > claude.y);
        Image image(w, h);
        render(image.canvas, state, View{Page::Agent}, Transport::Usb, kNow, Power{}, device);
        image.save("agent-halves-" + std::to_string(w));
        for (const auto &[half, harness] : {std::pair{claude, "claude"}, std::pair{codex, "codex"}}) {
            const Rect spot = half_mascot(half, harness);
            CHECK(spot.w > 0 && inside(spot, half) && spot.h <= h / 4);
            CHECK(image.black(spot.x + 20 * spot.w / 400, spot.y + spot.h / 4, 1, spot.h / 2) == spot.h / 2);
            // The state, the name and the folder beside or under the mascot.
            CHECK(image.black(half.x, half.y, half.w, half.h) -
                      image.black(spot.x, spot.y, spot.w, spot.h) > 300);
        }
        Image only(w, h);
        render(only.canvas, alone, View{Page::Agent}, Transport::Usb, kNow, Power{}, device);
        CHECK(only.black(codex.x + 8, codex.y + 8, codex.w - 16, codex.h - 16) == 0);
        CHECK(only.black(claude.x, claude.y, claude.w, claude.h) > 300);
    }
}

// USB wins while its data is fresh; Wi-Fi data is taken once it is not, and shows in the status bar.
void usb_wins_while_fresh_and_wifi_takes_over_once_it_is_stale()
{
    Links links;
    CHECK(links.shown() == Transport::None);
    CHECK(links.take(Transport::Usb, Delivery::Snapshot, 0));
    CHECK(links.shown() == Transport::Usb);
    // USB stays the link for half of stale_after (AH-342), so Wi-Fi can take over in time.
    CHECK(links.usb_fresh(30'000));
    CHECK(!links.take(Transport::WiFi, Delivery::Snapshot, 20'000));
    CHECK(!links.take(Transport::WiFi, Delivery::Confirmed, 30'000));
    CHECK(links.shown() == Transport::Usb);
    CHECK(!links.usb_fresh(30'001));
    CHECK(links.take(Transport::WiFi, Delivery::Snapshot, 31'000));
    CHECK(links.shown() == Transport::WiFi);
    links.set_usb_stale_after(10);
    CHECK(links.take(Transport::Usb, Delivery::Snapshot, 70'000));
    CHECK(links.usb_fresh(75'000) && !links.usb_fresh(75'001));
}

// HUD-069: a pulled cable ends USB at once: no USB icon, Wi-Fi data is taken without waiting for
// the USB window; a cable pulled while Wi-Fi is shown changes nothing.
void a_pulled_cable_ends_usb_at_once()
{
    Links links;
    CHECK(links.take(Transport::Usb, Delivery::Snapshot, 0));
    links.cable_out();
    CHECK(links.shown() == Transport::None);
    CHECK(!links.usb_fresh(1'000) && links.usb_fresh_left_ms(1'000) == 0);
    CHECK(links.take(Transport::WiFi, Delivery::Snapshot, 2'000));
    CHECK(links.shown() == Transport::WiFi);
    links.cable_out();
    CHECK(links.shown() == Transport::WiFi);
    CHECK(links.take(Transport::Usb, Delivery::Snapshot, 3'000));
    CHECK(links.shown() == Transport::Usb && links.usb_fresh(3'000));
}

// The device says hello after 60 s without a frame, and every second on the cable while its data
// did not come over USB (HUD-074; HUD-073 waited for a heartbeat and allowed one in 20 s).
void the_device_says_hello_every_second_on_the_cable_without_usb_data()
{
    CHECK(!hello_due(60'000, 0, 0, false, false));
    CHECK(hello_due(60'001, 0, 0, false, true));
    CHECK(!hello_due(60'001, 0, 50'000, false, true));  // and not within 60 s of the last hello
    CHECK(hello_due(1'000, 1'000, 0, true, false));
    CHECK(!hello_due(999, 999, 0, true, false));
    CHECK(hello_due(5'000, 0, 4'000, true, false));      // no frame needed
    CHECK(!hello_due(5'000, 5'000, 0, true, true));      // the data came over USB
    CHECK(!hello_due(5'000, 5'000, 0, false, false));    // on battery: no cable, no host
}

// HUD-073: data that came over USB is known as such until the cable is pulled.
void a_pulled_cable_forgets_the_usb_data()
{
    Links links;
    CHECK(!links.usb_data());
    CHECK(links.take(Transport::Usb, Delivery::Heartbeat, 0));
    CHECK(!links.usb_data());
    CHECK(links.take(Transport::Usb, Delivery::Snapshot, 1'000));
    CHECK(links.usb_data());
    links.cable_out();
    CHECK(!links.usb_data());
}

// A heartbeat confirms only the data of its own link; a snapshot on the other link takes over.
void a_heartbeat_counts_only_on_the_link_the_data_came_from()
{
    Links links;
    CHECK(links.take(Transport::WiFi, Delivery::Snapshot, 0));
    CHECK(!links.take(Transport::Usb, Delivery::Heartbeat, 1'000));
    CHECK(links.shown() == Transport::WiFi);
    CHECK(!links.usb_fresh(1'000));
    CHECK(links.take(Transport::Usb, Delivery::Snapshot, 2'000));
    CHECK(links.shown() == Transport::Usb);
    CHECK(links.take(Transport::Usb, Delivery::Heartbeat, 3'000));
}

// AH-341: after the cable is pulled, the status bar shows Wi-Fi even when nothing changed on the
// host: the first poll asks for a full snapshot (HUD-001), which the host always answers.
void a_wifi_poll_after_usb_went_stale_shows_wifi()
{
    Links links;
    CHECK(links.take(Transport::Usb, Delivery::Snapshot, 0));
    CHECK(links.poll_rev(3) == 0);
    CHECK(links.take(Transport::WiFi, Delivery::Snapshot, 61'000));
    CHECK(links.shown() == Transport::WiFi);
}

// AH-342: after the cable is pulled, the Wi-Fi task wakes when USB stops being fresh and its first
// poll confirms the data before it goes stale, so STALE never shows.
void wifi_takes_over_before_the_data_goes_stale()
{
    const std::string json = read_fixture("sessions-and-quota.json");
    Links links;
    HudState state;
    CHECK(links.take(Transport::Usb, Delivery::Snapshot, 0));
    state.on_snapshot(parse_message(json).snapshot, 0);
    links.set_usb_stale_after(state.snapshot()->stale_after);
    // Asleep on battery 10 s after the last USB data: it wakes just after the USB window ends.
    const int64_t left = links.usb_fresh_left_ms(10'000);
    CHECK(left == 20'000);
    const int64_t wake = 10'000 + next_poll_in_ms(left, 60'000);
    CHECK(!links.usb_fresh(wake));
    CHECK(links.poll_rev(state.rev()) == 0);
    CHECK(links.take(Transport::WiFi, Delivery::Snapshot, wake));
    CHECK(state.freshness(wake) == Freshness::Fresh);
    state.on_snapshot(parse_message(json).snapshot, wake);
    CHECK(links.shown() == Transport::WiFi);
    // Without USB the task keeps its own interval.
    CHECK(links.usb_fresh_left_ms(wake) == 0);
    CHECK(next_poll_in_ms(0, 60'000) == 60'000);
    CHECK(next_poll_in_ms(0, 15'000) == 15'000);
    CHECK(next_poll_in_ms(90'000, 15'000) == 15'000);
}

// --- canvas capacity (HUD-007) ----------------------------------------------------------------

// A canvas whose buffer is shorter than its frame. The bytes behind it belong to someone else: they
// hold a pattern (grey pixels) that drawing must neither change nor show.
struct Short {
    static constexpr uint8_t kPattern = 0xA5;
    std::vector<uint8_t> bytes;
    size_t capacity;
    Canvas canvas;

    Short(int w, int h, size_t capacity_)
        : bytes(static_cast<size_t>((w + 3) / 4 * h) + 64, kPattern),
          capacity(capacity_),
          canvas(static_cast<uint16_t>(w), static_cast<uint16_t>(h), bytes.data(), capacity_)
    {
    }
    bool beyond_untouched() const
    {
        return std::all_of(bytes.begin() + static_cast<std::ptrdiff_t>(capacity), bytes.end(),
                           [](uint8_t b) { return b == kPattern; });
    }
};

// Capacities that end mid-row, after a few rows and one byte short of the frame.
std::vector<size_t> short_capacities(int w, int h)
{
    const size_t stride = static_cast<size_t>((w + 3) / 4);
    return {stride * 10 + 37, stride * static_cast<size_t>(h) / 2,
            stride * static_cast<size_t>(h) - 1};
}

// A state whose quota burned evenly, then jumped (HUD-054): Claude's five hours rise 1 % every
// five minutes with a 25-minute break in the data, then 10 % within ten minutes; its week rises
// slowly.
HudState burned_state()
{
    HudState state;
    Snapshot snapshot = fixture("sessions-and-quota.json");
    const int64_t end = snapshot.now;
    for (int k = 0; k <= 30; ++k) {
        if (k >= 10 && k < 15) continue;  // the break
        snapshot.now = end - 9000 + 300 * k;
        snapshot.usage[0].five_hour.used = k <= 26 ? k : 26 + 4 * (k - 26);
        snapshot.usage[0].seven_day.used = 30 + k / 4;
        state.on_snapshot(snapshot, kNow);
    }
    return state;
}

// Each of Quota's views, and the Dashboard's quota after each, draw inside the frame in black and
// white in both orientations; the pace's rows stay in their band (HUD-054).
void the_quota_views_draw_inside_their_frame()
{
    const HudState state = burned_state();
    for (Orientation orientation : {Orientation::Landscape, Orientation::Portrait}) {
        const int w = frame_width(orientation);
        const int h = frame_height(orientation);
        const std::string stand = w > h ? "landscape" : "portrait";
        Device device;
        device.prefs.mascots = false;
        for (int view = 0; view < view_count(Page::Quota); ++view) {
            for (Page page : {Page::Quota, Page::Dashboard}) {
                for (int dash = 0; dash < (page == Page::Dashboard ? 2 : 1); ++dash) {
                    Device shown = device;
                    if (dash == 1) shown.prefs = change_both(shown.prefs, Page::Dashboard);
                    Image image(w, h);
                    render(image.canvas, state, View{page}, Transport::Usb, kNow, Power{}, shown);
                    image.save((page == Page::Quota ? "quota-view" : dash ? "dashboard-lines-quota" : "dashboard-quota") +
                               std::to_string(view) + "-" + stand);
                    CHECK(image.only_black_and_white());
                    for (size_t capacity : short_capacities(w, h)) {
                        Short frame(w, h, capacity);
                        render(frame.canvas, state, View{page}, Transport::Usb, kNow, Power{}, shown);
                        CHECK(frame.beyond_untouched());
                    }
                }
            }
            device.prefs = change_both(device.prefs, Page::Quota);
        }
        const Rect body{0, kStatusBarHeight, w, h - kStatusBarHeight};
        for (size_t i = 0; i < 2; ++i) {
            const Rect band = quota_band(body, i, 2);
            const Rect bars = quota_bars_area(band, i == 0 ? "claude" : "codex", false, QuotaStyle::Pace);
            CHECK(inside(bars, band));
            CHECK(inside(pace_bar(bars, 1, kQuotaScale), bars));
        }
    }
}

// An account billed by budget alone (an enterprise plan): Claude's spend, `used` of `limit`.
Snapshot budget(const std::string &used, const std::string &limit, double percent)
{
    Snapshot snapshot = fixture("spend-and-status.json");
    Spend &spend = snapshot.usage[0].spend;
    spend.used = used;
    spend.limit = limit;
    spend.percent = percent;
    return snapshot;
}

// A budget alone, short or long, draws in every Quota view, both of the Dashboard's and Home inside
// the frame in black and white, in both orientations (HUD-054); its line keeps inside its block.
void a_budget_alone_draws_in_every_quota_view()
{
    const auto tile_of = [](Page page) {
        size_t i = 0;
        while (i < static_cast<size_t>(kTileCount) && kTiles[i] != page) ++i;
        return i;
    };
    for (const Snapshot &snapshot : {budget("40.00", "100.00", 40), budget("12345.67", "100000.00", 12.35)}) {
        HudState state;
        state.on_snapshot(snapshot, kNow);
        const bool shortish = snapshot.usage[0].spend.used == "40.00";
        CHECK(home_hints(state, Transport::Usb, Device{}, kNow)[tile_of(Page::Quota)] ==
              (shortish ? "CLAUDE 40%" : "CLAUDE 12.35%"));
        // Nothing to log: the burn graph has no samples for it.
        CHECK(state.burn().points("claude", 0).empty() && state.burn().points("claude", 1).empty());
        for (Orientation orientation : {Orientation::Landscape, Orientation::Portrait}) {
            const int w = frame_width(orientation);
            const int h = frame_height(orientation);
            const std::string stand = w > h ? "landscape" : "portrait";
            Device device;
            device.prefs.mascots = false;
            for (int view = 0; view < view_count(Page::Quota); ++view) {
                for (Page page : {Page::Quota, Page::Dashboard, Page::Home}) {
                    for (int dash = 0; dash < (page == Page::Dashboard ? 2 : 1); ++dash) {
                        Device shown = device;
                        if (dash == 1) shown.prefs = change_both(shown.prefs, Page::Dashboard);
                        Image image(w, h);
                        render(image.canvas, state, View{page}, Transport::Usb, kNow, Power{}, shown);
                        if (shortish) {
                            image.save(std::string(page == Page::Quota ? "budget-quota-view"
                                                   : page == Page::Home ? "budget-home-view"
                                                   : dash ? "budget-dashboard-lines-quota" : "budget-dashboard-quota") +
                                       std::to_string(view) + "-" + stand);
                        }
                        CHECK(image.only_black_and_white());
                        for (size_t capacity : short_capacities(w, h)) {
                            Short frame(w, h, capacity);
                            render(frame.canvas, state, View{page}, Transport::Usb, kNow, Power{}, shown);
                            CHECK(frame.beyond_untouched());
                        }
                        if (page != Page::Dashboard) continue;
                        // Claude's block keeps its quota: nothing between it and the divider.
                        const DashboardLayout l = dashboard_layout(Rect{0, 0, w, h});
                        const Rect bars = block_bars(l.first);
                        const int right = l.first.x + l.first.w;
                        if (l.second.x > right) {
                            const int divider = right + (l.second.x - right) / 2;
                            CHECK(image.black(right, bars.y, divider - right, bars.h) == 0);
                        }
                        // At the block's foot, except as lines under the session's on the lines view.
                        if (!(dash == 1 && quota_style(view) == QuotaStyle::Lines)) {
                            CHECK(image.black(l.first.x, bars.y, l.first.w, bars.h) > 50);
                        }
                    }
                }
                device.prefs = change_both(device.prefs, Page::Quota);
            }
        }
    }
    // The plan goes before the line is made smaller: kept where it fits, left out where not.
    const Spend spend = budget("40.00", "100.00", 40).usage[0].spend;
    CHECK(spend_row_text(spend, kQuotaScale, 700) == "enterprise: SPEND 40.00 / 100.00 USD");
    CHECK(spend_row_text(spend, kBlockScale, 376) == "SPEND 40.00 / 100.00 USD");
    // The bar shows the share spent: 40 % of it on Quota's bars and pace views.
    HudState state;
    state.on_snapshot(budget("40.00", "100.00", 40), kNow);
    const Rect body{0, kStatusBarHeight, kWidth, kHeight - kStatusBarHeight};
    for (int view : {0, 1}) {
        Device device;
        device.prefs.mascots = false;
        for (int i = 0; i < view; ++i) device.prefs = change_both(device.prefs, Page::Quota);
        Image image;
        render(image.canvas, state, View{Page::Quota}, Transport::Usb, kNow, Power{}, device);
        const QuotaStyle style = quota_style(view);
        // The spend's rows keep their place whatever the view: a line, then its bar.
        const Rect bar = window_bar(quota_bars_area(quota_band(body, 0, 2), "claude", false, style), 1,
                                    kQuotaScale);
        CHECK(image.black(bar.x + 2, bar.y + bar.h / 2, bar.w - 4, 1) == (bar.w - 4) * 40 / 100);
    }
}

void drawing_never_writes_past_a_short_canvas()
{
    Snapshot working = fixture("sessions-and-quota.json");
    working.sessions[0].state = State::Working;
    for (Orientation orientation : {Orientation::Landscape, Orientation::Portrait}) {
        const int w = frame_width(orientation);
        const int h = frame_height(orientation);
        for (size_t capacity : short_capacities(w, h)) {
            for (Page page : {Page::Sessions, Page::Quota}) {
                for (bool waiting : {false, true}) {
                    HudState state;
                    state.on_snapshot(waiting ? fixture("sessions-and-quota.json") : working, kNow);
                    Short frame(w, h, capacity);
                    render(frame.canvas, state, page, Transport::Usb, kNow, Power{50, true});
                    CHECK(frame.beyond_untouched());
                }
            }
            Short frame(w, h, capacity);
            render(frame.canvas, HudState{}, Page::Sessions, Transport::None, kNow);
            CHECK(frame.beyond_untouched());
        }
    }
}

void turning_a_frame_never_reads_or_writes_past_a_short_buffer()
{
    for (Orientation orientation : {Orientation::Landscape, Orientation::Portrait,
                                    Orientation::LandscapeFlipped, Orientation::PortraitFlipped}) {
        const int w = frame_width(orientation);
        const int h = frame_height(orientation);
        // A short frame: what lies behind it never reaches the panel.
        for (size_t capacity : short_capacities(w, h)) {
            Short frame(w, h, capacity);
            std::fill(frame.bytes.begin(), frame.bytes.begin() + static_cast<std::ptrdiff_t>(capacity),
                      0xFF);
            Image panel;
            panel.canvas.clear(GrayLevel::White);
            rotate_into(frame.canvas, panel.canvas, orientation);
            CHECK(panel.only_black_and_white());
        }
        // A short panel: nothing is written behind it.
        for (size_t capacity : short_capacities(kWidth, kHeight)) {
            Image frame(w, h);
            frame.canvas.clear(GrayLevel::Black);
            Short panel(kWidth, kHeight, capacity);
            rotate_into(frame.canvas, panel.canvas, orientation);
            CHECK(panel.beyond_untouched());
        }
    }
}

// --- link handover (HUD-001) ------------------------------------------------------------------

// Two residents number their snapshots on their own, so a rev the device got over USB says nothing
// about the Wi-Fi host's: the first poll after USB asks for a full snapshot.
void a_wifi_poll_after_usb_asks_for_a_full_snapshot()
{
    Links links;
    CHECK(links.poll_rev(0) == 0);
    CHECK(links.take(Transport::Usb, Delivery::Snapshot, 0));
    CHECK(links.poll_rev(5) == 0);
    CHECK(links.take(Transport::WiFi, Delivery::Snapshot, 31'000));
    CHECK(links.poll_rev(7) == 7);
    CHECK(links.take(Transport::Usb, Delivery::Snapshot, 40'000));
    CHECK(links.poll_rev(9) == 0);
}

// The same rev on both links with different content: a `204` from the Wi-Fi host does not confirm
// the USB host's snapshot.
void a_wifi_204_does_not_confirm_usb_data_with_the_same_rev()
{
    HudState state;
    Links links;
    CHECK(links.take(Transport::Usb, Delivery::Snapshot, 0));
    state.on_snapshot(fixture("sessions-and-quota.json"), 0);
    CHECK(!links.take(Transport::WiFi, Delivery::Confirmed, 31'000));
    CHECK(links.shown() == Transport::Usb);
    CHECK(state.freshness(61'000) == Freshness::Stale);
}

// After the handover Wi-Fi shows, and its own `204`s keep its snapshot fresh.
void after_the_handover_wifi_shows_and_its_204_keeps_the_data_fresh()
{
    HudState state;
    Links links;
    CHECK(links.take(Transport::Usb, Delivery::Snapshot, 0));
    state.on_snapshot(fixture("sessions-and-quota.json"), 0);
    CHECK(links.take(Transport::WiFi, Delivery::Snapshot, 31'000));
    state.on_snapshot(fixture("sessions-and-quota.json"), 31'000);
    CHECK(links.shown() == Transport::WiFi);
    CHECK(links.take(Transport::WiFi, Delivery::Confirmed, 80'000));
    state.on_confirmed(80'000);
    CHECK(state.freshness(130'000) == Freshness::Fresh);
}

// A `401` to a poll that left before fresh USB data arrived does not turn a working USB HUD into
// "provision again", and Wi-Fi keeps polling.
void a_late_401_while_usb_is_fresh_is_ignored()
{
    Links links;
    CHECK(links.take(Transport::Usb, Delivery::Snapshot, 1'000));
    CHECK(!links.take(Transport::WiFi, Delivery::Refused, 1'500));
    CHECK(!links.polling_stopped());
    CHECK(links.shown() == Transport::Usb);
}

// A current `401` stops polling (the protocol says to stop until provisioned again); USB still
// delivers, and provisioning restarts the device with polling on.
void a_current_401_stops_polling_until_provisioned_again()
{
    Links links;
    CHECK(links.take(Transport::WiFi, Delivery::Snapshot, 0));
    CHECK(links.take(Transport::WiFi, Delivery::Refused, 15'000));
    CHECK(links.polling_stopped());
    CHECK(links.take(Transport::Usb, Delivery::Snapshot, 20'000));
    CHECK(links.polling_stopped());
    const Links restarted;
    CHECK(!restarted.polling_stopped());
}

// On battery the joined radio listens to one beacon in ten, about once a second; on the cable to
// every one, so a poll is answered quickly (HUD-043).
void the_radio_sleeps_longer_on_battery()
{
    CHECK(wifi_sleep(true) == WifiSleep::EveryBeacon);
    CHECK(wifi_sleep(false) == WifiSleep::ListenInterval);
    CHECK(kListenBeacons * 1024 / 10 >= 900 && kListenBeacons * 1024 / 10 <= 1100);  // about a second
}

// Polls go out every 15 s on the cable and every minute on battery. On battery, after two failed
// polls in a row (aHerald not running, the host asleep) the wait doubles up to 5 minutes; a poll
// that is answered brings the minute back (HUD-043).
void polls_back_off_while_they_fail_on_battery()
{
    CHECK(poll_interval_ms(true, 0) == 15'000);
    CHECK(poll_interval_ms(true, 50) == 15'000);
    CHECK(poll_interval_ms(false, 0) == 60'000);
    CHECK(poll_interval_ms(false, 2) == 60'000);
    CHECK(poll_interval_ms(false, 3) == 120'000);
    CHECK(poll_interval_ms(false, 4) == 240'000);
    CHECK(poll_interval_ms(false, 5) == 300'000);
    CHECK(poll_interval_ms(false, 1'000'000) == 300'000);
    CHECK(poll_interval_ms(false, -1) == 60'000);
}

// Polls that aHerald does not answer stretch the wait on battery; an answer, or a swipe down,
// brings the minute back (HUD-043, HUD-056).
void a_refresh_ends_the_poll_backoff()
{
    PollBackoff polls;
    CHECK(polls.interval_ms(false) == 60'000);
    for (int i = 0; i < 4; ++i) polls.on_poll(false);
    CHECK(polls.interval_ms(false) == 240'000);
    CHECK(polls.interval_ms(true) == 15'000);
    polls.on_refresh();
    CHECK(polls.interval_ms(false) == 60'000);
    for (int i = 0; i < 2000; ++i) polls.on_poll(false);
    CHECK(polls.interval_ms(false) == 300'000);
    polls.on_poll(true);
    CHECK(polls.interval_ms(false) == 60'000);
}

// --- Wi-Fi reconnection (HUD-002) -------------------------------------------------------------

// After the connection drops the device tries again soon, then less and less often while the access
// point stays away, never more than once a minute after a while; a large count does not overflow.
void reconnecting_backs_off_to_once_a_minute()
{
    CHECK(reconnect_delay_ms(0) == 1'000);
    CHECK(reconnect_delay_ms(1) == 2'000);
    CHECK(reconnect_delay_ms(2) == 4'000);
    int64_t previous = 0;
    for (int failures = 0; failures < 100; ++failures) {
        const int64_t delay = reconnect_delay_ms(failures);
        CHECK(delay >= previous);
        CHECK(delay <= 60'000);
        previous = delay;
    }
    CHECK(reconnect_delay_ms(6) == 60'000);
    CHECK(reconnect_delay_ms(1'000'000) == 60'000);
    CHECK(reconnect_delay_ms(-1) == 1'000);
}


// A device with these preferences, provisioning and Wi-Fi problem; the rest default.
Device device_with(const Prefs &prefs, bool provisioned, const std::string &wifi_problem)
{
    Device device;
    device.prefs = prefs;
    device.provisioned = provisioned;
    device.token_set = provisioned;
    device.wifi_problem = wifi_problem;
    return device;
}

// --- navigation (HUD-003, reworked by HUD-012) ------------------------------------------------

HudState with_data(const char *name = "sessions-and-quota.json", bool working = true)
{
    Snapshot snapshot = fixture(name);
    if (working) {
        for (Session &session : snapshot.sessions) session.state = State::Working;
    }
    HudState state;
    state.on_snapshot(snapshot, kNow);
    return state;
}

// Opens `page` from Home through its tile.
void open_from_home(Nav &nav, const HudState &state, Page page)
{
    // Bounded, so a broken Nav fails the checks instead of hanging the run.
    for (int i = 0; i < 3 && nav.page() != Page::Home; ++i) {
        nav.press(Button::LongOk, state, kSettingItems);
    }
    for (int i = 0; i < kTileCount && kTiles[nav.view(state).tile] != page; ++i) {
        nav.press(Button::Down, state, kSettingItems);
    }
    nav.press(Button::Ok, state, kSettingItems);
}

// OK held from 0.75 s to 1 s is a long press (HUD-041, asked by the owner on 2026-12-04: 2 s plus
// the refresh felt like 3 s; the owner's range is 750-1000 ms). An ordinary press, released by
// 500 ms, stays a short one, and the wait after a release for a second click is unchanged.
void ok_held_under_a_second_is_a_long_press()
{
    CHECK(is_long_press(1000));
    CHECK(!is_long_press(500));
    CHECK(!is_long_press(100));
    CHECK(kLongPressMs >= 750 && kLongPressMs <= 1000);
    CHECK(kShortPressMs == 180);
    CHECK(kLongPressMs > kShortPressMs);
}

// With the click sound on (HUD-042, the owner's choice on 2026-12-04), every press of UP, DOWN or
// OK and every gesture clicks short, taps and swipes alike; a long press of OK clicks longer, so
// the holder knows to let go. Off, the default, nothing clicks; a stroke that is no gesture never.
void presses_and_gestures_click_when_the_click_sound_is_on()
{
    const Prefs off;
    Prefs on;
    on.click = true;
    for (Button button : {Button::Up, Button::Down, Button::Ok, Button::LongOk}) {
        CHECK(click_for(off, button) == Click::None);
        CHECK(click_for(on, button) == (button == Button::LongOk ? Click::Long : Click::Short));
    }
    for (GestureKind gesture : {GestureKind::Tap, GestureKind::Home, GestureKind::Next, GestureKind::Previous,
                                GestureKind::Refresh}) {
        CHECK(click_for(off, gesture) == Click::None);
        CHECK(click_for(on, gesture) == Click::Short);
    }
    CHECK(click_for(on, GestureKind::None) == Click::None);
    // A finger held still sounds as OK held (HUD-056).
    CHECK(click_for(on, GestureKind::Hold) == Click::Long);
    CHECK(click_for(off, GestureKind::Hold) == Click::None);
    CHECK(click_ms(Click::None) == 0);
    CHECK(click_ms(Click::Short) == 20);
    CHECK(click_ms(Click::Long) == 70);
}

// Home is a launcher: UP and DOWN move over the tiles, wrapping, and OK opens the one selected.
void on_home_the_buttons_pick_a_tile_and_ok_opens_it()
{
    const HudState state = with_data();
    Nav nav;
    CHECK(nav.page() == Page::Home);
    CHECK(screen_for(state, nav.view(state)) == Screen::Home);
    CHECK(nav.view(state).tile == 0);
    CHECK(nav.press(Button::Down, state, kSettingItems) == Action::None);
    CHECK(nav.page() == Page::Home && nav.view(state).tile == 1);
    nav.press(Button::Up, state, kSettingItems);
    nav.press(Button::Up, state, kSettingItems);
    CHECK(nav.view(state).tile == kTileCount - 1);
    nav.press(Button::Up, state, kSettingItems);
    // The owner's order (2026-12-03, HUD-015), About last (HUD-023).
    CHECK(kTileCount == 8);
    const Page order[] = {Page::Dashboard, Page::Agent,   Page::Quota,    Page::Sessions,
                          Page::Clock,     Page::Weather, Page::Settings, Page::About};
    for (int i = 0; i < kTileCount && i < 8; ++i) CHECK(kTiles[i] == order[i]);
    CHECK(nav.press(Button::Ok, state, kSettingItems) == Action::None);
    CHECK(nav.page() == Page::Settings);
    // OK held on Home stays there.
    nav.press(Button::LongOk, state, kSettingItems);
    CHECK(nav.page() == Page::Home);
    CHECK(nav.press(Button::LongOk, state, kSettingItems) == Action::None);
    CHECK(nav.page() == Page::Home);
}

// The ring is Dashboard, Agent, Quota, Sessions, Clock, Weather, as on Home (HUD-015): neither Home
// nor Settings is on it. OK held goes Home with the tile of the page left selected.
void the_ring_goes_round_the_four_pages_without_home_or_settings()
{
    const HudState state = with_data();
    Nav nav;
    open_from_home(nav, state, Page::Dashboard);
    CHECK(nav.page() == Page::Dashboard);
    const Page forward[] = {Page::Agent, Page::Quota,   Page::Sessions,
                            Page::Clock, Page::Weather, Page::Dashboard};
    for (Page page : forward) {
        CHECK(nav.press(Button::Down, state, kSettingItems) == Action::None);
        CHECK(nav.page() == page);
    }
    nav.press(Button::Up, state, kSettingItems);
    CHECK(nav.page() == Page::Weather);
    CHECK(screen_for(state, nav.view(state)) == Screen::Weather);
    nav.press(Button::Up, state, kSettingItems);
    nav.press(Button::Up, state, kSettingItems);
    nav.press(Button::Up, state, kSettingItems);
    CHECK(nav.page() == Page::Quota);
    CHECK(screen_for(state, nav.view(state)) == Screen::Quota);
    nav.press(Button::LongOk, state, kSettingItems);
    CHECK(nav.page() == Page::Home);
    CHECK(kTiles[nav.view(state).tile] == Page::Quota);
}

// On a ring page OK switches the page to its other view; the choice is kept per page, also across
// a restart (it is stored), and a device that never stored one shows the first view.
void ok_on_a_ring_page_switches_its_view_and_the_choice_is_kept()
{
    const HudState state = with_data();
    Nav nav;
    open_from_home(nav, state, Page::Sessions);
    CHECK(nav.press(Button::Ok, state, kSettingItems) == Action::ChangeView);
    CHECK(nav.page() == Page::Sessions);
    Prefs prefs;
    constexpr Stand wide = Stand::Landscape;
    CHECK(prefs.view(Page::Sessions, wide) == 0);
    prefs = change_view(prefs, Page::Sessions, wide);
    CHECK(prefs.view(Page::Sessions, wide) == 1 && prefs.view(Page::Agent, wide) == 0);
    for (Page page : {Page::Agent, Page::Dashboard}) {
        CHECK(view_count(page) == 2);
        CHECK(change_view(change_view(prefs, page, wide), page, wide).view(page, wide) == prefs.view(page, wide));
    }
    CHECK(change_view(prefs, Page::Sessions, wide).view(Page::Sessions, wide) == 0);
    Prefs back;
    decode_views(back, encode_views(prefs, wide), encode_views(prefs, Stand::Portrait));
    CHECK(back.view(Page::Sessions, wide) == 1 && back.view(Page::Quota, wide) == 0);
    Prefs fresh;
    decode_views(fresh, std::nullopt, std::nullopt);
    CHECK(fresh.view(Page::Sessions, wide) == 0);
    // A stored view the firmware no longer has reads as the first one.
    Prefs odd;
    decode_views(odd, 0xFFFFFFFFu, 0xFFFFFFFFu);
    CHECK(odd.view(Page::Agent, wide) == 0 && odd.view(Page::Quota, Stand::Portrait) == 0);
}

// Each orientation keeps its own views (HUD-024): chosen, stored and read back apart; a device
// from before kept one word, which both take.
void views_are_kept_per_orientation()
{
    const Prefs prefs = change_view(Prefs{}, Page::Clock, Stand::Portrait);
    CHECK(prefs.view(Page::Clock, Stand::Portrait) == 1 && prefs.view(Page::Clock, Stand::Landscape) == 0);
    Prefs back;
    decode_views(back, encode_views(prefs, Stand::Landscape), encode_views(prefs, Stand::Portrait));
    CHECK(back.view(Page::Clock, Stand::Portrait) == 1 && back.view(Page::Clock, Stand::Landscape) == 0);
    Prefs old;
    decode_views(old, encode_views(change_view(Prefs{}, Page::Sessions, Stand::Landscape), Stand::Landscape),
                 std::nullopt);
    CHECK(old.view(Page::Sessions, Stand::Portrait) == 1 && old.view(Page::Sessions, Stand::Landscape) == 1);
}

// On Settings UP and DOWN pick an item, wrapping; OK changes it; OK held goes back Home.
void on_settings_the_buttons_pick_and_change_items()
{
    const HudState state = with_data();
    Nav nav;
    open_from_home(nav, state, Page::Settings);
    CHECK(nav.view(state).setting == 0);
    nav.press(Button::Down, state, 3);
    nav.press(Button::Down, state, 3);
    CHECK(nav.page() == Page::Settings && nav.view(state).setting == 2);
    nav.press(Button::Down, state, 3);
    CHECK(nav.view(state).setting == 0);
    nav.press(Button::Up, state, 3);
    CHECK(nav.view(state).setting == 2);
    nav.press(Button::Up, state, 3);
    CHECK(nav.view(state).setting == 1);
    CHECK(nav.press(Button::Ok, state, 3) == Action::ChangeSetting);
    nav.press(Button::LongOk, state, 3);
    CHECK(nav.page() == Page::Home);
    CHECK(kTiles[nav.view(state).tile] == Page::Settings);
    nav.press(Button::Ok, state, 0);
    CHECK(nav.page() == Page::Settings && nav.view(state).setting == 0);
    nav.press(Button::Down, state, 0);
    CHECK(nav.view(state).setting == 0);
}

// Waiting for data, a refused token and a newer protocol cover the ring pages, but Home and Settings
// show over each of them and Settings states the problem.
void home_and_settings_open_over_every_problem()
{
    HudState waiting;
    HudState refused = with_data();
    refused.set_problem(Problem::Reprovision);
    HudState newer = with_data();
    newer.set_problem(Problem::UpdateFirmware);
    const std::pair<HudState *, Screen> cases[] = {
        {&waiting, Screen::Waiting}, {&refused, Screen::Reprovision}, {&newer, Screen::UpdateFirmware}};
    Image calm;
    const HudState fine = with_data();
    render(calm.canvas, fine, View{Page::Settings}, Transport::Usb, kNow);
    for (const auto &[state, problem] : cases) {
        Nav nav;
        CHECK(screen_for(*state, nav.view(*state)) == Screen::Home);
        open_from_home(nav, *state, Page::Dashboard);
        CHECK(screen_for(*state, nav.view(*state)) == problem);
        open_from_home(nav, *state, Page::Settings);
        CHECK(screen_for(*state, nav.view(*state)) == Screen::Settings);
        Image image;
        render(image.canvas, *state, nav.view(*state), Transport::Usb, kNow);
        CHECK(image.buffer != calm.buffer);
    }
}

// A new wait covers the page once; any button acknowledges it and the page that was on comes back,
// for as long as the same wait goes on.
void a_new_wait_takes_over_once_and_any_button_returns()
{
    for (Button button : {Button::Up, Button::Down, Button::Ok, Button::LongOk}) {
        HudState state = with_data();
        Nav nav;
        open_from_home(nav, state, Page::Quota);
        CHECK(nav.page() == Page::Quota);
        const Snapshot waiting = fixture("sessions-and-quota.json");
        if (state.on_snapshot(waiting, kNow + 1'000)) nav.on_new_wait();
        CHECK(screen_for(state, nav.view(state)) == Screen::NeedsYou);
        CHECK(nav.press(button, state, kSettingItems) == Action::None);
        CHECK(nav.page() == Page::Quota);
        CHECK(screen_for(state, nav.view(state)) == Screen::Quota);
        state.on_heartbeat(waiting.now + 20, kNow + 21'000);
        if (state.on_snapshot(waiting, kNow + 40'000)) nav.on_new_wait();
        CHECK(screen_for(state, nav.view(state)) == Screen::Quota);
    }
}

// A takeover whose wait ended before any button does not swallow the next press.
void a_takeover_whose_wait_ended_does_not_swallow_a_press()
{
    HudState state = with_data();
    Nav nav;
    if (state.on_snapshot(fixture("sessions-and-quota.json"), kNow + 1'000)) nav.on_new_wait();
    CHECK(screen_for(state, nav.view(state)) == Screen::NeedsYou);
    state = with_data();
    CHECK(screen_for(state, nav.view(state)) == Screen::Home);
    nav.press(Button::Down, state, kSettingItems);
    CHECK(nav.view(state).tile == 1);
}

// --- Home, the launcher (HUD-012) -------------------------------------------------------------

// One tile per page, in order, all inside the body and apart: four across in landscape, two in
// portrait.
void home_lays_out_a_tile_per_page()
{
    for (Orientation orientation : {Orientation::Landscape, Orientation::Portrait}) {
        const Rect area{0, 0, frame_width(orientation), frame_height(orientation)};
        const Rect body{0, kStatusBarHeight, area.w, area.h - kStatusBarHeight};
        for (int i = 0; i < kTileCount; ++i) {
            const Rect tile = home_tile(area, i);
            CHECK(inside(tile, body) && tile.w >= 170 && tile.h >= 150);
            for (int j = 0; j < i; ++j) CHECK(!overlaps(tile, home_tile(area, j)));
        }
        const int across = area.w > area.h ? 4 : 2;
        CHECK(home_tile(area, across - 1).y == home_tile(area, 0).y);
        CHECK(home_tile(area, across).y > home_tile(area, 0).y);
    }
}

// Each tile carries a live hint: the first session, how many sessions, how many wait, the first
// quota as the tray shows it, the link. Clock and Weather have none until HUD-013 and HUD-014.
void home_tiles_carry_live_hints()
{
    HudState state;
    state.on_snapshot(fixture("sessions-and-quota.json"), kNow);
    const std::vector<std::string> hints = home_hints(state, Transport::Usb, Device{}, kNow);
    // In the tiles' order: Dashboard, Agent, Quota, Sessions, Clock, Weather, Settings, About. The
    // Clock's hint is the snapshot's time (HUD-026).
    const std::string time = clock_lines(wall_time(state, Clock{}, std::nullopt, kNow)).front();
    const std::vector<std::string> expected = {"4 SESSIONS", "CLAUDE WAITS", "CLAUDE 23% USED",
                                               "1 WAITS", time, "", "USB", ""};
    CHECK(hints == expected);
    Snapshot remain = fixture("sessions-and-quota.json");
    remain.show_remaining = true;
    state.on_snapshot(remain, kNow);
    const std::vector<std::string> wifi = home_hints(state, Transport::WiFi, Device{}, kNow);
    CHECK(wifi.size() == kTileCount && wifi[2] == "CLAUDE 77% LEFT");
    CHECK(wifi.size() == kTileCount && wifi[6] == "WI-FI");
    const std::vector<std::string> nothing = {"", "", "", "", "", "", "NO LINK", ""};
    CHECK(home_hints(HudState{}, Transport::None) == nothing);
    Device device;
    device.firmware.version = "0.2.0";
    const std::vector<std::string> about = home_hints(HudState{}, Transport::None, device);
    // The version alone, one line on the tile (the owner, 2026-12-04).
    CHECK(about.size() == 8 && about.back() == "0.2.0");
    // Once the data is stale no link is live: Settings says so (HUD-029).
    const std::vector<std::string> stale = home_hints(state, Transport::Usb, Device{}, kNow + 120'000);
    CHECK(stale.size() == kTileCount && stale[6] == "NO LINK");
}


// The selected tile carries a thick bar down its right side instead of being drawn dark (HUD-015);
// all tiles stay light, in either orientation.
void home_marks_the_selected_tile()
{
    HudState state;
    state.on_snapshot(fixture("sessions-and-quota.json"), kNow);
    for (Orientation orientation : {Orientation::Landscape, Orientation::Portrait}) {
        const int w = frame_width(orientation);
        const int h = frame_height(orientation);
        View view{Page::Home};
        view.tile = 2;
        Image image(w, h);
        render(image.canvas, state, view, Transport::Usb, kNow);
        image.save(w > h ? "home" : "home-portrait");
        CHECK(image.only_black_and_white());
        for (int i = 0; i < kTileCount; ++i) {
            const Rect t = home_tile(Rect{0, 0, w, h}, i);
            const int ink = image.black(t.x, t.y, t.w, t.h);
            CHECK(ink < t.w * t.h / 4 && ink > 300);
            // A column 10 pixels in from the right edge: solid down the selected tile only.
            const int bar = image.black(t.x + t.w - 10, t.y + 4, 1, t.h - 8);
            if (i == 2) CHECK(bar == t.h - 8);
            else CHECK(bar < t.h / 2);
        }
    }
}

// The pages' second views: a small mascot, sessions without labels, quota as figures, a Dashboard
// without the session rows.
void each_ring_page_has_a_second_view()
{
    HudState state;
    state.on_snapshot(fixture("sessions-and-quota.json"), kNow);
    CHECK(agent_mascot(Rect{0, 0, kWidth, kHeight}, "claude", 0).h == kHeight / 2);
    for (Page page : {Page::Agent, Page::Dashboard, Page::Sessions, Page::Quota}) {
        Device first;
        Device second;
        second.prefs = change_both(second.prefs, page);
        Image a;
        Image b;
        render(a.canvas, state, View{page}, Transport::Usb, kNow, Power{}, first);
        render(b.canvas, state, View{page}, Transport::Usb, kNow, Power{}, second);
        b.save(std::string("view-") + std::to_string(static_cast<int>(page)));
        CHECK(a.buffer != b.buffer);
        CHECK(b.black(0, kStatusBarHeight, kWidth, kHeight - kStatusBarHeight) > 1000);
    }
}

// --- Agent and the mascots (HUD-004) -----------------------------------------------------------

// Only harnesses with usage have a mascot; the largest image that fits is taken.
void each_harness_with_usage_gets_its_mascot_and_the_others_none()
{
    for (const char *harness : {"claude", "codex"}) {
        CHECK(mascot_for(harness, 400).size == 400);
        CHECK(mascot_for(harness, 399).size == 240);
        CHECK(mascot_for(harness, 240).size == 240);
        CHECK(mascot_for(harness, 200).size == 200);
        CHECK(mascot_for(harness, 120).size == 120);
        // Smaller ones for Sessions rows and Dashboard blocks (HUD-016).
        CHECK(mascot_for(harness, 119).size == 96);
        CHECK(mascot_for(harness, 95).size == 64);
        CHECK(!mascot_for(harness, 63));
    }
    for (const char *harness : {"opencode", "pi", "goose", "crush", "other", "", "Claude", "claudex"}) {
        CHECK(!mascot_for(harness, 400));
    }
}

// The images come from the sources: Claude's placeholder has one frame, Codex's a second inside it,
// and the scaled copies keep them where they were.
void the_mascot_images_are_scaled_from_their_sources()
{
    for (int size : {120, 200, 240, 400}) {
        const Mascot claude = mascot_for("claude", size);
        const Mascot codex = mascot_for("codex", size);
        CHECK(claude.size == size && codex.size == size);
        const int at = [&](int source) { return source * size / 400; }(20);
        const int inner = 92 * size / 400;
        const int middle = size / 2;
        CHECK(mascot_pixel(claude, at, middle) == 0);
        CHECK(mascot_pixel(codex, at, middle) == 0);
        CHECK(mascot_pixel(claude, middle, middle) == 3);
        CHECK(mascot_pixel(claude, inner, middle) == 3);
        CHECK(mascot_pixel(codex, inner, middle) == 0);
        CHECK(mascot_pixel(claude, 0, 0) == 3);
    }
}

// A column through the left side of the mascot's frame: black along it when the mascot is drawn.
int mascot_frame_ink(const Image &image, const Rect &spot)
{
    const int x = spot.x + 20 * spot.w / 400;
    return image.black(x, spot.y + spot.h / 4, 1, spot.h / 2);
}

// Agent shows the first session (the host orders waiting ones first) with its mascot: half the
// screen height, 240 in landscape and 400 in portrait.
void agent_shows_the_first_session_with_its_mascot()
{
    HudState state;
    state.on_snapshot(fixture("sessions-and-quota.json"), kNow);
    CHECK(screen_for(state, View{Page::Agent}) == Screen::Agent);
    for (Orientation orientation : {Orientation::Landscape, Orientation::Portrait}) {
        const int w = frame_width(orientation);
        const int h = frame_height(orientation);
        Image image(w, h);
        render(image.canvas, state, View{Page::Agent}, Transport::Usb, kNow);
        image.save(w > h ? "agent" : "agent-portrait");
        const Rect spot = agent_mascot(Rect{0, 0, w, h}, "claude");
        CHECK(spot.w > 0 && spot.w == spot.h);
        CHECK(spot.x >= 0 && spot.y >= kStatusBarHeight && spot.x + spot.w <= w && spot.y + spot.h <= h);
        CHECK(mascot_frame_ink(image, spot) == spot.h / 2);
        CHECK(image.only_black_and_white_outside(spot));
        // Text beside or under the mascot: the harness, the state and how long.
        const int outside_mascot = image.black(0, kStatusBarHeight, w, h - kStatusBarHeight) -
                                   image.black(spot.x, spot.y, spot.w, spot.h);
        CHECK(outside_mascot > 2000);
    }
}

// A harness without usage has no mascot; Agent still names it and its state (Goose chosen in
// place of Codex, HUD-081).
void agent_names_a_harness_without_a_mascot()
{
    Snapshot snapshot = fixture("sessions-and-quota.json");
    snapshot.sessions[0].harness = "goose";
    HudState state;
    state.on_snapshot(snapshot, kNow);
    Device device;
    toggle_agent(device.agents, 1);
    toggle_agent(device.agents, 4);
    Image image;
    render(image.canvas, state, View{Page::Agent}, Transport::Usb, kNow, Power{}, device);
    image.save("agent-no-mascot");
    CHECK(agent_mascot(Rect{0, 0, kWidth, kHeight}, "goose").w == 0);
    const Rect spot = agent_mascot(Rect{0, 0, kWidth, kHeight}, "claude");
    CHECK(mascot_frame_ink(image, spot) < spot.h / 4);
    CHECK(image.black(0, kStatusBarHeight, kWidth, kHeight - kStatusBarHeight) > 2000);
}

// With nothing to show, Agent says so and draws no mascot.
void agent_with_no_sessions_says_so()
{
    Snapshot snapshot = fixture("sessions-and-quota.json");
    snapshot.sessions.clear();
    HudState state;
    state.on_snapshot(snapshot, kNow);
    Image image;
    render(image.canvas, state, View{Page::Agent}, Transport::Usb, kNow);
    image.save("agent-empty");
    const Rect spot = agent_mascot(Rect{0, 0, kWidth, kHeight}, "claude");
    CHECK(mascot_frame_ink(image, spot) < spot.h / 4);
    CHECK(image.black(0, kStatusBarHeight, kWidth, kHeight - kStatusBarHeight) > 500);
}

// With more sessions waiting, Agent counts the others; with one it does not.
void agent_counts_the_other_waiting_sessions()
{
    Snapshot one = fixture("sessions-and-quota.json");
    Snapshot three = one;
    three.sessions[1].state = State::NeedsYou;
    three.sessions[2].state = State::NeedsYou;
    HudState a;
    a.on_snapshot(one, kNow);
    HudState b;
    b.on_snapshot(three, kNow);
    Image first;
    Image second;
    render(first.canvas, a, View{Page::Agent}, Transport::Usb, kNow);
    render(second.canvas, b, View{Page::Agent}, Transport::Usb, kNow);
    second.save("agent-three-waiting");
    // The same session and mascot, and a count line added under the text.
    const Rect spot = agent_mascot(Rect{0, 0, kWidth, kHeight}, "claude");
    CHECK(first.black(spot.x, spot.y, spot.w, spot.h) == second.black(spot.x, spot.y, spot.w, spot.h));
    CHECK(second.black(0, kStatusBarHeight, kWidth, kHeight - kStatusBarHeight) >
          first.black(0, kStatusBarHeight, kWidth, kHeight - kStatusBarHeight) + 300);
}

// Stale data: Agent keeps showing the session, and the status bar says STALE.
void agent_keeps_the_session_when_the_data_is_stale()
{
    HudState state;
    state.on_snapshot(fixture("sessions-and-quota.json"), kNow);
    Image fresh;
    Image stale;
    render(fresh.canvas, state, View{Page::Agent}, Transport::Usb, kNow);
    render(stale.canvas, state, View{Page::Agent}, Transport::Usb, kNow + 120'000);
    CHECK(screen_for(state, View{Page::Agent}) == Screen::Agent);
    const Rect spot = agent_mascot(Rect{0, 0, kWidth, kHeight}, "claude");
    CHECK(mascot_frame_ink(stale, spot) == spot.h / 2);
    CHECK(stale.black(0, 0, kWidth, kStatusBarHeight) > fresh.black(0, 0, kWidth, kStatusBarHeight));
}

// --- Dashboard (HUD-005) ----------------------------------------------------------------------

bool overlaps(const Rect &a, const Rect &b)
{
    return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;
}

bool inside(const Rect &inner, const Rect &outer)
{
    return inner.x >= outer.x && inner.y >= outer.y && inner.x + inner.w <= outer.x + outer.w &&
           inner.y + inner.h <= outer.y + outer.h;
}

// The Dashboard's four blocks (HUD-016): Claude and Codex over Clock and Weather in landscape, a
// row each for the agents and Clock beside Weather in portrait; all under the status bar and apart.
void the_dashboard_blocks_tile_the_page()
{
    for (Orientation orientation : {Orientation::Landscape, Orientation::Portrait}) {
        const Rect area{0, 0, frame_width(orientation), frame_height(orientation)};
        const Rect body{0, kStatusBarHeight, area.w, area.h - kStatusBarHeight};
        const DashboardLayout l = dashboard_layout(area);
        const Rect blocks[] = {l.first, l.second, l.clock, l.weather};
        for (size_t i = 0; i < 4; ++i) {
            CHECK(inside(blocks[i], body) && blocks[i].w > 150 && blocks[i].h > 150);
            for (size_t j = i + 1; j < 4; ++j) CHECK(!overlaps(blocks[i], blocks[j]));
        }
        CHECK(l.clock.y == l.weather.y && l.clock.x < l.weather.x);
        if (orientation == Orientation::Landscape) {
            CHECK(l.first.y == l.second.y && l.first.x < l.second.x && l.clock.y > l.first.y);
        } else {
            CHECK(l.first.w == area.w && l.second.y > l.first.y && l.clock.y > l.second.y);
        }
    }
}

const int64_t kHostNow = 1764672000;  // `now` in the fixtures

// The lines the Quota page's second view and the Dashboard's second view write for an agent: a line
// per window without "RESET IN", so they fit at a larger size.
void quota_lines_leave_out_reset_in()
{
    const Snapshot snapshot = fixture("sessions-and-quota.json");
    CHECK(quota_heading(snapshot.usage[0]) == "CLAUDE");
    CHECK((quota_lines(snapshot.usage[0], false, kHostNow) ==
           std::vector<std::string>{"5H 23% USED 2h13m", "7D 41% USED 3d19h"}));
    CHECK((quota_lines(snapshot.usage[1], false, kHostNow) == std::vector<std::string>{"5H 7% USED"}));
    CHECK((quota_lines(snapshot.usage[0], true, kHostNow) ==
           std::vector<std::string>{"5H 77% LEFT 2h13m", "7D 59% LEFT 3d19h"}));
}

// A spend line for an account billed without windows; a quota not current says so in its heading.
void quota_lines_show_spend_and_status()
{
    const Snapshot snapshot = fixture("spend-and-status.json");
    CHECK((quota_lines(snapshot.usage[0], false, kHostNow) ==
           std::vector<std::string>{"SPEND 0.74 / 100.00 USD, 0.74%"}));
    CHECK(quota_heading(snapshot.usage[1]) == "CODEX LOADING");
    CHECK(quota_lines(snapshot.usage[1], false, kHostNow).empty());
}

// An agent's block: the mascot on the right, the session name and state left of it, the folder
// under them across the block, the quota bars at the bottom.
void the_dashboard_agent_block_shows_session_folder_and_bars()
{
    Snapshot full = fixture("sessions-and-quota.json");
    Snapshot no_name = full;
    no_name.sessions[0].name.clear();
    Snapshot no_folder = full;
    no_folder.sessions[0].folder.clear();
    for (Orientation orientation : {Orientation::Landscape, Orientation::Portrait}) {
        const int w = frame_width(orientation);
        const int h = frame_height(orientation);
        const auto drawn = [&](const Snapshot &snapshot) {
            HudState state;
            state.on_snapshot(snapshot, kNow);
            Image image(w, h);
            render(image.canvas, state, View{Page::Dashboard}, Transport::Usb, kNow);
            return image;
        };
        const Image image = drawn(full);
        image.save(w > h ? "dashboard" : "dashboard-portrait");
        const DashboardLayout l = dashboard_layout(Rect{0, 0, w, h});
        const Rect spot = block_mascot(l.first, "claude");
        CHECK(spot.w >= 64 && inside(spot, l.first) && spot.x > l.first.x + l.first.w / 2);
        CHECK(image.black(spot.x + 20 * spot.w / 400, spot.y + spot.h / 4, 1, spot.h / 2) == spot.h / 2);
        // The name and the folder are written, above the bars.
        CHECK(!same(image, drawn(no_name), l.first.x, l.first.y, l.first.w, block_bars(l.first).y - l.first.y));
        const Rect bars = block_bars(l.first);
        CHECK(inside(bars, l.first) && bars.y >= spot.y + spot.h);
        Snapshot long_name = full;
        long_name.sessions[0].name = "hud-snapshot-session-name";
        drawn(long_name).save(w > h ? "dashboard-long-name" : "dashboard-long-name-portrait");
        CHECK(!same(image, drawn(no_folder), l.first.x, l.first.y, l.first.w, bars.y - l.first.y));
        const Rect bar = window_bar(bars, 0, kBlockScale);
        CHECK(image.black(bar.x + 2, bar.y + bar.h / 2, bar.w - 4, 1) == (bar.w - 4) * 23 / 100);
        // Codex has a session without a name or folder, and its quota.
        const Rect codex_bar = window_bar(block_bars(l.second), 0, kBlockScale);
        CHECK(image.black(codex_bar.x + 2, codex_bar.y + codex_bar.h / 2, codex_bar.w - 4, 1) ==
              (codex_bar.w - 4) * 7 / 100);
        // The clock and the weather block are written in.
        CHECK(image.black(l.clock.x, l.clock.y, l.clock.w, l.clock.h) > 500);
        CHECK(image.black(l.weather.x, l.weather.y, l.weather.w, l.weather.h) > 200);
        CHECK(image.black(0, 0, 60, kStatusBarHeight - 2) > 50);
    }
}

// An agent without a session says so; its quota still shows.
void a_dashboard_agent_without_a_session_says_so()
{
    Snapshot snapshot = fixture("sessions-and-quota.json");
    snapshot.sessions.erase(snapshot.sessions.begin() + 1);  // Codex's
    HudState state;
    state.on_snapshot(snapshot, kNow);
    HudState with;
    with.on_snapshot(fixture("sessions-and-quota.json"), kNow);
    Image image;
    Image before;
    render(image.canvas, state, View{Page::Dashboard}, Transport::Usb, kNow);
    render(before.canvas, with, View{Page::Dashboard}, Transport::Usb, kNow);
    const DashboardLayout l = dashboard_layout(Rect{0, 0, kWidth, kHeight});
    const Rect spot = block_mascot(l.second, "codex");
    CHECK(!same(image, before, l.second.x, spot.y, spot.x - l.second.x, spot.h));
    CHECK(image.black(l.second.x, spot.y, spot.x - l.second.x, spot.h) > 100);
    const Rect bar = window_bar(block_bars(l.second), 0, kBlockScale);
    CHECK(image.black(bar.x + 2, bar.y + bar.h / 2, bar.w - 4, 1) == (bar.w - 4) * 7 / 100);
}

// The second view writes each agent as lines: agent, name and state; the folder; the quota lines
// while Quota shows its figures (HUD-054).
void the_dashboard_second_view_writes_agents_as_lines()
{
    HudState state;
    state.on_snapshot(fixture("sessions-and-quota.json"), kNow);
    Device device;
    device.prefs = change_both(device.prefs, Page::Dashboard);
    for (int i = 0; i < 3; ++i) device.prefs = change_both(device.prefs, Page::Quota);
    for (Orientation orientation : {Orientation::Landscape, Orientation::Portrait}) {
        const int w = frame_width(orientation);
        const int h = frame_height(orientation);
        Image image(w, h);
        render(image.canvas, state, View{Page::Dashboard}, Transport::Usb, kNow, Power{}, device);
        image.save(w > h ? "dashboard-lines" : "dashboard-lines-portrait");
        CHECK(image.only_black_and_white());
        const DashboardLayout l = dashboard_layout(Rect{0, 0, w, h});
        // Four lines in Claude's block (agent line, folder, two windows), three in Codex's.
        const auto lines = [&](const Rect &r) {
            int count = 0;
            bool ink = false;
            for (int y = r.y; y < r.y + r.h; ++y) {
                const bool row = image.black(r.x, y, r.w, 1) > 0;
                count += row && !ink;
                ink = row;
            }
            return count;
        };
        CHECK(lines(l.first) == 4);
        CHECK(lines(l.second) == 2);
        CHECK(image.black(l.clock.x, l.clock.y, l.clock.w, l.clock.h) > 500);
    }
}

// The agent's line keeps the agent and its state whole and cuts the session name between them;
// only when those two alone do not fit is the end cut (HUD-058).
void the_agent_line_cuts_the_name_between_agent_and_state()
{
    CHECK(join_cut("CLAUDE", "Fix", "WORKS 2m", 40) == "CLAUDE Fix WORKS 2m");
    CHECK(join_cut("CLAUDE", "Vidzhet pogody na dashborde", "WORKS 2m", 31) == "CLAUDE Vidzhet pogody WORKS 2m");
    CHECK(join_cut("CLAUDE", "", "NO SESSION", 40) == "CLAUDE NO SESSION");
    CHECK(join_cut("CLAUDE", "Vidzhet", "WORKS 2m", 16) == "CLAUDE WORKS 2m");
    CHECK(join_cut("CLAUDE", "x", "WORKS 2m", 10) == "CLAUDE WOR");
}

// A long session name never shrinks the second view's agent line below the small text size: it
// is cut instead (HUD-058).
void the_dashboard_agent_line_stays_legible_with_a_long_name()
{
    Snapshot snapshot = fixture("sessions-and-quota.json");
    snapshot.sessions[0].name = "Vidzhet pogody na dashborde aHerald-hud";
    HudState state;
    state.on_snapshot(snapshot, kNow);
    Device device;
    device.prefs = change_both(device.prefs, Page::Dashboard);
    for (Orientation orientation : {Orientation::Landscape, Orientation::Portrait}) {
        const int w = frame_width(orientation);
        const int h = frame_height(orientation);
        Image image(w, h);
        render(image.canvas, state, View{Page::Dashboard}, Transport::Usb, kNow, Power{}, device);
        image.save(w > h ? "dashboard-lines-long-name" : "dashboard-lines-long-name-portrait");
        const Rect block = dashboard_layout(Rect{0, 0, w, h}).first;
        int top = -1;
        int bottom = -1;
        for (int y = block.y; y < block.y + block.h; ++y) {
            const bool ink = image.black(block.x, y, block.w, 1) > 0;
            if (ink && top < 0) top = y;
            if (top >= 0 && !ink) {
                bottom = y;
                break;
            }
        }
        CHECK(top >= 0 && bottom - top >= kFontHeight * 2);
    }
}

// --- Settings (HUD-006) -----------------------------------------------------------------------

// A device that never stored preferences beeps at HIGH and shows mascots, without clicks; stored
// ones read back as they were.
void preferences_default_on_and_read_back_as_stored()
{
    const Prefs defaults = decode_prefs(std::nullopt);
    CHECK(defaults.sound == Volume::High && defaults.mascots && !defaults.click);
    for (Volume sound : {Volume::Off, Volume::Low, Volume::Mid, Volume::High}) {
        for (bool mascots : {false, true}) {
            for (bool click : {false, true}) {
                const Prefs back = decode_prefs(encode_prefs(Prefs{sound, mascots, click}));
                CHECK(back.sound == sound && back.mascots == mascots && back.click == click);
            }
        }
    }
}

void ok_on_settings_switches_the_selected_item_only()
{
    // The owner's order (2026-12-04, HUD-042): mascots, wait sound, click sound, city, Wi-Fi.
    const Prefs on;
    const Prefs plain = change_setting(on, kMascotsItem);
    CHECK(plain.sound == Volume::High && !plain.mascots && !plain.click);
    const Prefs clicking = change_setting(on, kClickItem);
    CHECK(clicking.sound == Volume::High && clicking.mascots && clicking.click);
    CHECK(!change_setting(clicking, kClickItem).click);
    for (int item : {kCityItem, kWifiItem, kSettingItems}) {
        const Prefs same = change_setting(on, item);
        CHECK(same.sound == Volume::High && same.mascots && !same.click && same.eco);
    }
}

// Eco charge (HUD-045) is on by default, OK switches it, NVS keeps it, and its line names it.
void eco_charge_is_a_setting_on_by_default()
{
    const Prefs on;
    CHECK(on.eco && decode_prefs(std::nullopt).eco);
    const Prefs off = change_setting(on, kEcoItem);
    CHECK(!off.eco && off.sound == Volume::High && off.mascots && !off.click);
    CHECK(change_setting(off, kEcoItem).eco);
    CHECK(!decode_prefs(encode_prefs(off)).eco && decode_prefs(encode_prefs(on)).eco);
    Prefs mixed = off;
    mixed.sound = Volume::Low;
    mixed.click = true;
    const Prefs back = decode_prefs(encode_prefs(mixed));
    CHECK(!back.eco && back.sound == Volume::Low && back.click && back.mascots);
    Device device;
    device.prefs = off;
    CHECK(settings_lines(device, kEcoItem)[kEcoItem] == "> ECO CHARGE: OFF");
}

// On the cable the charger stops at 80 % and starts again at 60 %, keeping its last decision in
// between; without eco charge or a reading it charges (HUD-045).
// Without a clock a timer redraws every 30 s so durations stay current; with one the minute's
// redraw does it, and the timer never wakes the device (HUD-043).
void the_timer_redraws_only_without_a_clock()
{
    CHECK(!timer_redraw_due(false, kTimerRedrawMs - 1));
    CHECK(timer_redraw_due(false, kTimerRedrawMs));
    CHECK(!timer_redraw_due(true, kTimerRedrawMs));
    CHECK(!timer_redraw_due(true, 10 * kTimerRedrawMs));
}

void eco_charge_holds_the_battery_between_60_and_80()
{
    ChargeGate fresh;
    CHECK(!fresh.update(true, 70));  // the first decision in between: no charge
    ChargeGate gate;
    CHECK(gate.update(true, 40));
    CHECK(gate.update(true, 61) && gate.update(true, 79) && gate.charging());
    CHECK(!gate.update(true, 80) && !gate.charging());
    CHECK(!gate.update(true, 79) && !gate.update(true, 61));
    CHECK(gate.update(true, 60));
    CHECK(gate.update(true, 75));
    CHECK(gate.update(true, std::nullopt));  // no reading: charge
    CHECK(gate.update(false, 95));           // eco off: charge to full
    CHECK(!gate.update(true, 95));
}

// A sensor missing at boot is looked for again after a minute, then after a pause that doubles up
// to 15 minutes; asking in between does not count (HUD-083).
void a_missing_sensor_is_looked_for_again_with_a_growing_pause()
{
    ProbeRetry retry;
    CHECK(!retry.due(true, kProbeFirstPauseMs - 1));
    CHECK(retry.due(true, kProbeFirstPauseMs));
    CHECK(!retry.due(true, kProbeFirstPauseMs + 1));
    int64_t now = kProbeFirstPauseMs;
    int64_t pause = 2 * kProbeFirstPauseMs;
    for (int i = 0; i < 10; ++i) {
        CHECK(!retry.due(true, now + pause - 1));
        CHECK(retry.due(true, now + pause));
        now += pause;
        pause = std::min(2 * pause, kProbeMaxPauseMs);
    }
    CHECK(pause == kProbeMaxPauseMs);
}

// A sensor that is there is never probed again (HUD-083).
void a_sensor_present_is_not_looked_for()
{
    ProbeRetry retry;
    CHECK(!retry.due(false, kProbeFirstPauseMs));
    CHECK(!retry.due(false, 100 * kProbeMaxPauseMs));
}

// OK on the wait sound steps it round, as pocketplay's settings do: HIGH, OFF, LOW, MID, HIGH;
// nothing else changes, the line names the step, and OFF keeps the takeover without the beep
// (HUD-047).
void ok_on_the_wait_sound_steps_it_round()
{
    const Prefs high;
    const Prefs off = change_setting(high, kSoundItem);
    CHECK(off.sound == Volume::Off && off.mascots && !off.click);
    const Prefs low = change_setting(off, kSoundItem);
    CHECK(low.sound == Volume::Low);
    const Prefs mid = change_setting(low, kSoundItem);
    CHECK(mid.sound == Volume::Mid);
    CHECK(change_setting(mid, kSoundItem).sound == Volume::High);
    Device device;
    const std::pair<Prefs, const char *> steps[] = {{off, "OFF"}, {low, "LOW"}, {mid, "MID"}, {high, "HIGH"}};
    for (const auto &[prefs, name] : steps) {
        device.prefs = prefs;
        CHECK(settings_lines(device, kSoundItem)[kSoundItem] == std::string("> WAIT SOUND: ") + name);
        Nav nav;
        CHECK(nav.on_new_wait(prefs) == (prefs.sound != Volume::Off));
    }
}

// Changing a sound setting plays what was chosen: the wait beep at the new volume, nothing for OFF,
// a click when the click sound comes on and none when it goes off; other items stay silent
// (HUD-047).
void a_sound_setting_plays_its_choice()
{
    for (Volume sound : {Volume::Low, Volume::Mid, Volume::High}) {
        Prefs prefs;
        prefs.sound = sound;
        const Tone played = setting_tone(prefs, kSoundItem);
        const Tone wanted = wait_tone(sound);
        CHECK(played.hz == wanted.hz && played.duty == wanted.duty && played.ms == wanted.ms);
    }
    Prefs off;
    off.sound = Volume::Off;
    CHECK(setting_tone(off, kSoundItem).ms == 0);
    Prefs clicking;
    clicking.click = true;
    const Tone click = setting_tone(clicking, kClickItem);
    const Tone wanted = click_tone(Click::Short);
    CHECK(click.ms > 0 && click.hz == wanted.hz && click.duty == wanted.duty && click.ms == wanted.ms);
    CHECK(setting_tone(Prefs{}, kClickItem).ms == 0);
    for (int item : {0, kCityItem, kWifiItem}) CHECK(setting_tone(clicking, item).ms == 0);
}

// The wait beep sounds on the resonance, louder at each step up to half duty, the loudest, and not
// at all when off; a click is quieter than the softest wait beep and off the resonance, whatever
// the volume (HUD-047).
void the_wait_beep_follows_its_volume_and_clicks_stay_quiet()
{
    CHECK(wait_tone(Volume::Off).ms == 0);
    const Tone low = wait_tone(Volume::Low);
    const Tone mid = wait_tone(Volume::Mid);
    const Tone high = wait_tone(Volume::High);
    CHECK(low.hz > 0 && low.hz == mid.hz && mid.hz == high.hz);
    CHECK(0 < low.duty && low.duty < mid.duty && mid.duty < high.duty && high.duty == 512);
    CHECK(low.ms > 0 && low.ms == mid.ms && mid.ms == high.ms);
    const Tone tap = click_tone(Click::Short);
    const Tone held = click_tone(Click::Long);
    CHECK(tap.hz > 0 && tap.hz != high.hz && tap.hz == held.hz);
    CHECK(0 < tap.duty && tap.duty < low.duty && tap.duty == held.duty);
    CHECK(tap.ms == click_ms(Click::Short) && held.ms == click_ms(Click::Long));
    CHECK(click_tone(Click::None).ms == 0);
}

void settings_lists_the_items_and_the_link()
{
    HudState state;
    state.on_snapshot(fixture("sessions-and-quota.json"), kNow);
    const Device device = device_with(Prefs{Volume::Off, true, true}, true, "");
    // The items only; the lines about the links are on About (HUD-048).
    const std::vector<std::string> items = settings_lines(device, kSoundItem);
    const std::vector<std::string> expected = {"  AGENTS: CLAUDE+CODEX", "  MASCOTS: ON", "> WAIT SOUND: OFF", "  CLICK SOUND: ON",
                                               "  ECO CHARGE: ON", "  WEATHER STATION: OFF", "  CITY: NONE",
                                               "  WI-FI: NOT JOINED",
                                               "  SLEEP",          "  POWER OFF"};
    CHECK(items == expected);
    CHECK((link_lines(state, Transport::Usb, kNow + 12'000, device) ==
           std::vector<std::string>{"LINK: USB", "TOKEN: SET"}));
    // Stale data means no live link; the page names the last one (HUD-029).
    CHECK((link_lines(state, Transport::WiFi, kNow + 120'000, Device{}) ==
           std::vector<std::string>{"LINK: NONE, LAST WI-FI", "TOKEN: NOT SET"}));
}

// Without provisioning or data Settings still works; a Wi-Fi that failed to start says why.
void settings_tells_why_wifi_is_off_and_when_there_is_no_data()
{
    const HudState nothing;
    const Device device = device_with(Prefs{}, true, "esp_wifi_init: ESP_ERR_NO_MEM");
    const std::vector<std::string> lines = settings_lines(device, 0);
    CHECK(int(lines.size()) == kSettingItems && lines[kWifiItem] == "  WI-FI: OFF, esp_wifi_init: ESP_ERR_NO_MEM");
    CHECK((link_lines(nothing, Transport::None, kNow, device) ==
           std::vector<std::string>{"LINK: NONE", "TOKEN: SET"}));
}

// With the sound off a new wait still takes the screen over; it only does not beep.
void with_the_sound_off_a_new_wait_takes_over_without_a_beep()
{
    const HudState state = with_data("sessions-and-quota.json", false);
    Nav quiet;
    CHECK(!quiet.on_new_wait(Prefs{Volume::Off, true}));
    CHECK(screen_for(state, quiet.view(state)) == Screen::NeedsYou);
    Nav loud;
    CHECK(loud.on_new_wait(Prefs{}));
}

// With mascots off Agent draws none and still names the session.
void with_mascots_off_agent_draws_none()
{
    HudState state;
    state.on_snapshot(fixture("sessions-and-quota.json"), kNow);
    Image image;
    render(image.canvas, state, View{Page::Agent}, Transport::Usb, kNow, Power{},
           device_with(Prefs{Volume::High, false}, false, ""));
    image.save("agent-mascots-off");
    const Rect spot = agent_mascot(Rect{0, 0, kWidth, kHeight}, "claude");
    CHECK(mascot_frame_ink(image, spot) < spot.h / 4);
    CHECK(image.black(0, kStatusBarHeight, kWidth, kHeight - kStatusBarHeight) > 2000);
}

// The Settings page draws its lines, the selected item marked, in either orientation.
void the_settings_page_draws_its_lines()
{
    HudState state;
    state.on_snapshot(fixture("sessions-and-quota.json"), kNow);
    for (Orientation orientation : {Orientation::Landscape, Orientation::Portrait}) {
        const int w = frame_width(orientation);
        const int h = frame_height(orientation);
        Image first(w, h);
        Image second(w, h);
        render(first.canvas, state, View{Page::Settings, false, 0}, Transport::Usb, kNow);
        render(second.canvas, state, View{Page::Settings, false, 1}, Transport::Usb, kNow);
        first.save(w > h ? "settings" : "settings-portrait");
        CHECK(first.only_black_and_white());
        // The items (the lines about the links are on About, HUD-048).
        CHECK(first.black(0, kStatusBarHeight, w, h - kStatusBarHeight) > 3000);
        CHECK(first.buffer != second.buffer);
    }
}

// --- drawing speed (HUD-008) ------------------------------------------------------------------

// A mascot draws the same pixels wherever it lands: on a byte boundary (the fast path), off it, and
// cut by the canvas edge or a short buffer.
void a_mascot_draws_the_same_pixels_wherever_it_lands()
{
    const Mascot mascot = mascot_for("codex", 120);
    CHECK(mascot);
    const int places[][2] = {{0, 0}, {16, 50}, {17, 50}, {18, 51}, {19, 52}, {740, 400}, {-30, -10}};
    for (const auto &place : places) {
        Image fast;
        fast.canvas.clear(GrayLevel::LightGray);
        draw_mascot(fast.canvas, place[0], place[1], mascot);
        for (int y = 0; y < kHeight; ++y) {
            for (int x = 0; x < kWidth; ++x) {
                const int i = x - place[0];
                const int j = y - place[1];
                int expected = 2;  // untouched
                if (i >= 0 && j >= 0 && i < mascot.size && j < mascot.size) {
                    expected = mascot_pixel(mascot, i, j);
                }
                if (fast.pixel(x, y) != expected) {
                    CHECK(fast.pixel(x, y) == expected);
                    y = kHeight;
                    break;
                }
            }
        }
    }
    Short frame(kWidth, kHeight, static_cast<size_t>(kWidth / 4 * 60 + 7));
    draw_mascot(frame.canvas, 16, 0, mascot);
    CHECK(frame.beyond_untouched());
}

// --- touch (HUD-009) --------------------------------------------------------------------------

// A touch lands where the page drew: the panel pixel a frame pixel was turned onto maps back to it,
// in every orientation.
void a_touch_maps_back_to_the_upright_page_in_every_orientation()
{
    for (Orientation orientation : {Orientation::Landscape, Orientation::Portrait,
                                    Orientation::LandscapeFlipped, Orientation::PortraitFlipped}) {
        const int w = frame_width(orientation);
        const int h = frame_height(orientation);
        const Point spots[] = {{0, 0}, {w - 1, 0}, {0, h - 1}, {w - 1, h - 1}, {123, 321}, {w / 2, h / 3}};
        for (const Point &spot : spots) {
            Image frame(w, h);
            frame.canvas.clear(GrayLevel::White);
            frame.canvas.draw_pixel(spot.x, spot.y, GrayLevel::Black);
            Image panel;
            rotate_into(frame.canvas, panel.canvas, orientation);
            Point found{-1, -1};
            for (int y = 0; y < kHeight && found.x < 0; ++y)
                for (int x = 0; x < kWidth; ++x)
                    if (panel.pixel(x, y) == 0) {
                        found = {x, y};
                        break;
                    }
            const Point back = upright_point(found, orientation);
            CHECK(back.x == spot.x && back.y == spot.y);
        }
    }
}

// The accelerometer is read every 100 ms on the cable or while a turn settles; on battery every
// 500 ms while the device is in use and every 2 s while it lies still (HUD-043).
void the_accelerometer_is_read_less_often_on_battery()
{
    CHECK(turn_poll_ms(true, false, false) == 100);
    CHECK(turn_poll_ms(true, true, true) == 100);
    CHECK(turn_poll_ms(false, true, true) == 100);
    CHECK(turn_poll_ms(false, false, false) == 500);
    CHECK(turn_poll_ms(false, false, true) == 2000);
}

// On battery the CPU may run slow only after 5 s without movement; never on the cable, nor before
// the accelerometer's first reading (HUD-043).
void the_cpu_slows_after_five_still_seconds_on_battery()
{
    Pace pace;
    CHECK(!pace.slow(false, 0));
    for (int64_t ms = 0; ms <= 6000; ms += 1000) pace.feed({0.0F, 0.0F, 1.0F}, ms);
    CHECK(!pace.slow(false, 4999));
    CHECK(pace.slow(false, 5000));
    CHECK(!pace.slow(true, 6000));
}

// A movement or an input makes it fast at once and restarts the 5 s; sensor noise does not.
void movement_or_input_makes_the_cpu_fast_at_once()
{
    Pace pace;
    pace.feed({0.0F, 0.0F, 1.0F}, 0);
    pace.feed({0.02F, 0.0F, 1.0F}, 1000);  // noise
    CHECK(pace.slow(false, 6000));
    pace.feed({0.12F, 0.0F, 1.0F}, 6000);  // picked up
    CHECK(!pace.slow(false, 6000));
    CHECK(!pace.slow(false, 10999));
    CHECK(pace.slow(false, 11000));
    pace.input(12000);
    CHECK(!pace.slow(false, 12000));
    CHECK(pace.slow(false, 17000));
}

// Active and still alternate in the log: still once 5 s pass without movement or input, active
// again with the cause, and how long it was active (HUD-043).
void the_pace_reports_each_change_between_active_and_still()
{
    Pace pace;
    for (int64_t ms = 0; ms <= 6000; ms += 1000) pace.feed({0.0F, 0.0F, 1.0F}, ms);
    CHECK(pace.take_change(false, 4000).empty());
    CHECK(pace.take_change(false, 5000) == "STILL AFTER 5S");
    CHECK(pace.take_change(false, 6000).empty());
    pace.feed({0.3F, 0.0F, 1.0F}, 7000);
    CHECK(pace.take_change(false, 7000) == "ACTIVE MOTION");
    pace.feed({0.3F, 0.0F, 1.0F}, 8000);
    CHECK(pace.take_change(false, 12000) == "STILL AFTER 5S");
    pace.input(13000);
    CHECK(pace.take_change(false, 13000) == "ACTIVE INPUT");
    pace.input(20000);
    CHECK(pace.take_change(false, 25000) == "STILL AFTER 12S");
    CHECK(pace.take_change(true, 26000) == "ACTIVE CABLE");
    CHECK(pace.take_change(true, 40000).empty());
}

// The probe's variants take turns of 4 minutes on battery; each is averaged after 90 s and logged
// once when its period ends (HUD-043).
void the_probe_turns_through_its_variants_and_logs_each_period()
{
    PowerProbe probe;
    CHECK(probe.line().empty());
    const int drawn[] = {-71, -59, -70, -72};
    std::vector<std::pair<int64_t, std::string>> cycles;
    for (int64_t ms = 0; ms <= 960000; ms += 1000) {
        const int expected = static_cast<int>((ms / 240000) % 4);
        const ProbeVariant variant = probe.update(ms, false, drawn[expected], 0, false);
        CHECK(static_cast<int>(variant) == expected);
        const std::string cycle = probe.take_cycle();
        if (!cycle.empty()) cycles.emplace_back(ms, cycle);
        CHECK(probe.take_cycle().empty());
    }
    CHECK(cycles.size() == 4);
    if (cycles.size() == 4) {
        CHECK(cycles[0].first == 240000 && cycles[0].second == "PROBE BASE -71MA 15 I0");
        CHECK(cycles[1].second == "PROBE TOUCH OFF -59MA 15 I0");
        CHECK(cycles[2].second == "PROBE SD ON -70MA 15 I0");
        CHECK(cycles[3].first == 960000 && cycles[3].second == "PROBE IMU 104HZ -72MA 15 I0");
    }
    CHECK(probe.line() == "PROBE B-71 T-59 S-70 I-72");
}

// A period's line counts the touch panel's interrupts in it and marks activity.
void the_probe_counts_interrupts_and_marks_activity()
{
    PowerProbe probe;
    for (int64_t ms = 0; ms < 240000; ms += 1000) probe.update(ms, false, -71, ms < 100000 ? 5 : 12, ms == 50000);
    probe.update(240000, false, -59, 12, false);
    CHECK(probe.take_cycle() == "PROBE BASE -71MA 15 I7 ACT");
    for (int64_t ms = 241000; ms <= 480000; ms += 1000) probe.update(ms, false, -59, 12, false);
    CHECK(probe.take_cycle() == "PROBE TOUCH OFF -59MA 15 I0");
}

// On the cable it is Base and nothing is sampled; back on battery the turns start again.
void the_probe_pauses_on_the_cable()
{
    PowerProbe probe;
    for (int64_t ms = 0; ms < 250000; ms += 1000) probe.update(ms, false, -71, 0, false);
    CHECK(probe.take_cycle() == "PROBE BASE -71MA 15 I0");
    CHECK(probe.update(250000, true, 0, 0, false) == ProbeVariant::Base);
    CHECK(probe.take_cycle().empty());  // the cut period had no sample
    CHECK(probe.update(260000, false, -80, 0, false) == ProbeVariant::Base);
    CHECK(probe.update(499000, false, -80, 0, false) == ProbeVariant::Base);
    CHECK(probe.update(500000, false, -80, 0, false) == ProbeVariant::TouchOff);
}

// GT911's INT trigger (Module_Switch1, 0x804D, bits 0-1) says which level a report shows: high for
// a rising edge or high level, low for a falling edge or low level; the other bits do not matter.
void the_touch_int_level_follows_the_gt911_trigger()
{
    CHECK(touch_int_active_high(0x00));
    CHECK(!touch_int_active_high(0x01));
    CHECK(!touch_int_active_high(0x02));
    CHECK(touch_int_active_high(0x03));
    CHECK(touch_int_active_high(0x0C));   // rising, with other bits set
    CHECK(!touch_int_active_high(0x3D));  // falling, with other bits set
}

// A short stroke is a tap where it ended, kTapLift higher (HUD-050); a long one from the bottom up
// goes Home, from the top down asks for fresh data (HUD-056); a long one to the left is the next page
// (as DOWN), to the right the previous one (as UP); anything else does nothing.
void strokes_are_taps_home_next_previous_or_nothing()
{
    const Gesture tap = classify({200, 300}, {210, 290});
    CHECK(tap.kind == GestureKind::Tap && tap.at.x == 210 && tap.at.y == 290 - kTapLift);
    CHECK(kTapLift > 0 && kTapLift < kTapRadius);  // a lift, smaller than a tap's own spread
    // Never above the page's top.
    CHECK(classify({50, 5}, {50, 5}).at.y == 0);
    CHECK(classify({200, 600}, {210, 300}).kind == GestureKind::Home);
    CHECK(classify({100, 200}, {400, 230}).kind == GestureKind::Previous);
    CHECK(classify({400, 200}, {100, 170}).kind == GestureKind::Next);
    CHECK(classify({200, 300}, {205, 600}).kind == GestureKind::Refresh);
    CHECK(classify({0, 0}, {0, kSwipeDistance}).kind == GestureKind::Refresh);
    CHECK(classify({0, 0}, {0, kSwipeDistance - 1}).kind == GestureKind::None);
    // A diagonal, and a move too long for a tap but too short for a swipe.
    CHECK(classify({100, 500}, {300, 300}).kind == GestureKind::None);
    CHECK(classify({200, 300}, {280, 300}).kind == GestureKind::None);
    // At the limits.
    CHECK(classify({0, 0}, {kTapRadius, 0}).kind == GestureKind::Tap);
    CHECK(classify({0, 0}, {kSwipeDistance, 0}).kind == GestureKind::Previous);
    CHECK(classify({kSwipeDistance, 0}, {0, 0}).kind == GestureKind::Next);
    CHECK(classify({0, 0}, {kSwipeDistance - 1, 0}).kind == GestureKind::None);
}

// A touch inside a Home tile names it; one in a gap or the status bar names none.
void a_touch_finds_the_home_tile_it_lands_on()
{
    for (Orientation orientation : {Orientation::Landscape, Orientation::Portrait}) {
        const Rect area{0, 0, frame_width(orientation), frame_height(orientation)};
        for (int i = 0; i < kTileCount; ++i) {
            const Rect t = home_tile(area, i);
            CHECK(home_tile_at(area, t.x + t.w / 2, t.y + t.h / 2) == i);
            CHECK(home_tile_at(area, t.x, t.y) == i);
            CHECK(home_tile_at(area, t.x - 2, t.y + t.h / 2) != i);
        }
        CHECK(home_tile_at(area, 5, 5) == -1);
    }
}

// A tap opens the tile it lands on from Home, acts on the row it hits on Settings, and elsewhere is
// a short OK; during a takeover it only acknowledges the wait.
void a_tap_opens_a_tile_on_home_and_is_ok_elsewhere()
{
    HudState state = with_data();
    Nav nav;
    CHECK(nav.tap(-1, state, kSettingItems) == Action::None);
    CHECK(nav.page() == Page::Home);
    CHECK(nav.tap(2, state, kSettingItems) == Action::None);
    CHECK(nav.page() == Page::Quota);
    CHECK(nav.tap(-1, state, kSettingItems) == Action::ChangeView);
    nav.go_home(state);
    CHECK(nav.page() == Page::Home && kTiles[nav.view(state).tile] == Page::Quota);
    nav.tap(kTileCount - 2, state, kSettingItems);
    CHECK(nav.page() == Page::Settings);
    // On Settings a tap acts on the row it hits (HUD-036).
    CHECK(nav.tap(kMascotsItem, state, kSettingItems) == Action::ChangeSetting);
    if (state.on_snapshot(fixture("sessions-and-quota.json"), kNow + 1'000)) nav.on_new_wait();
    CHECK(screen_for(state, nav.view(state)) == Screen::NeedsYou);
    CHECK(nav.tap(-1, state, kSettingItems) == Action::None);
    CHECK(screen_for(state, nav.view(state)) == Screen::Settings);
}

// A swipe up goes Home from anywhere; during a takeover it only acknowledges the wait.
void a_swipe_up_goes_home()
{
    HudState state = with_data();
    for (Page page : {Page::Agent, Page::Weather, Page::Settings}) {
        Nav nav;
        open_from_home(nav, state, page);
        CHECK(nav.page() == page);
        nav.go_home(state);
        CHECK(nav.page() == Page::Home && kTiles[nav.view(state).tile] == page);
    }
    Nav nav;
    open_from_home(nav, state, Page::Dashboard);
    if (state.on_snapshot(fixture("sessions-and-quota.json"), kNow + 1'000)) nav.on_new_wait();
    nav.go_home(state);
    CHECK(nav.page() == Page::Dashboard);
}

// A finger held still for as long as OK held is a long tap, taken while it still rests (HUD-056);
// one that moved further than a tap, or lifted sooner, is not.
void a_finger_held_still_is_a_long_tap()
{
    CHECK(held({200, 300}, {210, 290}, kLongPressMs));
    CHECK(held({200, 300}, {200 + kTapRadius, 300}, kLongPressMs + 500));
    CHECK(!held({200, 300}, {210, 290}, kLongPressMs - 1));
    CHECK(!held({200, 300}, {200 + kTapRadius + 1, 300}, kLongPressMs));
}

// A swipe down asks for fresh data on any page; during a takeover it only acknowledges the wait.
void a_swipe_down_asks_for_fresh_data()
{
    HudState state = with_data();
    for (Page page : {Page::Agent, Page::Quota, Page::Weather, Page::Dashboard, Page::Settings}) {
        Nav nav;
        open_from_home(nav, state, page);
        CHECK(nav.refresh(state) == Action::Refresh);
        CHECK(nav.page() == page);
    }
    Nav nav;
    open_from_home(nav, state, Page::Quota);
    if (state.on_snapshot(fixture("sessions-and-quota.json"), kNow + 1'000)) nav.on_new_wait();
    CHECK(nav.view(state).takeover);
    CHECK(nav.refresh(state) == Action::None);
    CHECK(!nav.view(state).takeover && nav.page() == Page::Quota);
}


// --- clock (HUD-013) --------------------------------------------------------------------------

// UTC seconds turn into the calendar and back, across leap days, centuries and before 1970.
void the_calendar_matches_known_dates()
{
    struct Case {
        int64_t seconds;
        CivilTime expected;
    };
    const Case cases[] = {
        {0, {1970, 1, 1, 0, 0, 0, 3}},
        {1764672000, {2025, 12, 2, 10, 40, 0, 1}},
        {1709212020, {2024, 2, 29, 13, 7, 0, 3}},
        {951782400, {2000, 2, 29, 0, 0, 0, 1}},
        {-1, {1969, 12, 31, 23, 59, 59, 2}},
    };
    for (const Case &c : cases) {
        const CivilTime t = civil_time(c.seconds);
        const CivilTime &e = c.expected;
        CHECK(t.year == e.year && t.month == e.month && t.day == e.day);
        CHECK(t.hour == e.hour && t.minute == e.minute && t.second == e.second);
        CHECK(t.weekday == e.weekday);
        CHECK(unix_seconds(t) == c.seconds);
    }
}

// The snapshot's utc_offset is read when it is a whole number of minutes in use on Earth; anything
// else leaves it absent and the snapshot still counts.
void a_snapshot_carries_the_host_utc_offset()
{
    CHECK(fixture("sessions-and-quota.json").utc_offset == std::optional<int>(60));
    CHECK(!fixture("empty.json").utc_offset);
    const std::string base = read_fixture("empty.json");
    const size_t end = base.rfind('}');
    for (const char *value : {"-720", "840", "330"}) {
        const Message m = parse_message(base.substr(0, end) + ",\"utc_offset\":" + value + "}");
        CHECK(m.kind == Kind::Snapshot && m.snapshot.utc_offset == std::optional<int>(std::stoi(value)));
    }
    for (const char *value : {"841", "-721", "1.5", "\"60\"", "null"}) {
        const Message m = parse_message(base.substr(0, end) + ",\"utc_offset\":" + value + "}");
        CHECK(m.kind == Kind::Snapshot && !m.snapshot.utc_offset);
    }
}

// The host's clock wins while there is a snapshot, with its offset or else the stored one; without
// a snapshot the RTC's time runs on; with neither there is no time.
void the_wall_time_comes_from_the_host_else_the_rtc()
{
    const HudState state = with_data();
    Clock rtc;
    rtc.set(1000, 5000);
    const auto host = wall_time(state, rtc, 120, kNow + 61'000);
    CHECK(host && host->utc == kHostNow + 61 && host->offset == std::optional<int>(60));

    HudState older;
    older.on_snapshot(fixture("empty.json"), kNow);
    const auto stored = wall_time(older, rtc, 120, kNow);
    CHECK(stored && stored->offset == std::optional<int>(120));

    const auto kept = wall_time(HudState{}, rtc, 120, 8000);
    CHECK(kept && kept->utc == 1003 && kept->offset == std::optional<int>(120));
    CHECK(!wall_time(HudState{}, Clock{}, 120, 8000));
    CHECK(!Clock{}.utc(0));
}

// The Clock tile shows the local time and the Weather tile the temperature and the weather, from
// the device's own clock and forecast; neither without them (HUD-026).
void home_tiles_show_the_time_and_the_weather()
{
    Device device;
    device.clock.set(kHostNow, 0);
    device.utc_offset = 60;
    device.weather.city = City{"WARSAW", "", "PL", 52.23, 21.01};
    Weather weather;
    weather.temperature = 6.4;
    weather.code = 45;
    device.weather.weather = weather;
    const std::vector<std::string> hints = home_hints(HudState{}, Transport::None, device, 0);
    CHECK(hints.size() == 8);
    if (hints.size() != 8) return;
    CHECK(hints[4] == "11:40");
    CHECK(hints[5] == std::string("6") + kDegree + "C FOG");
    const std::vector<std::string> none = home_hints(HudState{}, Transport::None, Device{}, 0);
    CHECK(none.size() == 8 && none[4].empty() && none[5].empty());
}

// The page writes the local time and the date, without the zone (HUD-021); without a time it says so.
void the_clock_shows_local_time_and_date()
{
    using Lines = std::vector<std::string>;
    CHECK((clock_lines(WallTime{kHostNow, 60}) == Lines{"11:40", "TUE 2 DEC 2025"}));
    CHECK((clock_lines(WallTime{kHostNow, 330}) == Lines{"16:10", "TUE 2 DEC 2025"}));
    CHECK((clock_lines(WallTime{kHostNow, -570}) == Lines{"01:10", "TUE 2 DEC 2025"}));
    CHECK((clock_lines(WallTime{1764633600, -60}) == Lines{"23:00", "MON 1 DEC 2025"}));
    CHECK((clock_lines(WallTime{kHostNow, std::nullopt}) == Lines{"10:40", "TUE 2 DEC 2025"}));
    CHECK((clock_lines(std::nullopt) == Lines{"--:--", "NO TIME YET"}));
    CHECK(ms_to_next_minute(kHostNow) == 60'000);
    CHECK(ms_to_next_minute(kHostNow + 59) == 1'000);
    CHECK(ms_to_next_minute(kHostNow - 1) == 1'000);
}

// The Clock page is drawn in its two views, digital and analog (HUD-022; the quota resets view
// went on 2026-12-04), in both orientations, from the device's own time too.
void the_clock_page_draws_in_its_two_views()
{
    const HudState state = with_data();
    CHECK(view_count(Page::Clock) == 2);
    for (Orientation orientation : {Orientation::Landscape, Orientation::Portrait}) {
        const int w = frame_width(orientation);
        const int h = frame_height(orientation);
        std::vector<Image> views;
        Device device;
        for (const char *name : {"clock-", "clock-analog-"}) {
            views.emplace_back(w, h);
            render(views.back().canvas, state, View{Page::Clock}, Transport::Usb, kNow, Power{}, device);
            views.back().save(name + std::to_string(w));
            CHECK(views.back().only_black_and_white());
            CHECK(views.back().black(0, kStatusBarHeight, w, h - kStatusBarHeight) > 2000);
            device.prefs = change_both(device.prefs, Page::Clock);
        }
        CHECK(device.prefs.view(Page::Clock, Stand::Landscape) == kDigitalView);
        CHECK(views[0].buffer != views[1].buffer);
        // Without data the RTC's time is shown, not the "no time" lines, on either face.
        for (int view : {kDigitalView, kAnalogView}) {
            Device rtc;
            rtc.clock.set(kHostNow, 0);
            Device none;
            for (int i = 0; i < view; ++i) {
                rtc.prefs = change_both(rtc.prefs, Page::Clock);
                none.prefs = change_both(none.prefs, Page::Clock);
            }
            Image c(w, h);
            Image d(w, h);
            render(c.canvas, HudState{}, View{Page::Clock}, Transport::Usb, 0, Power{}, rtc);
            render(d.canvas, HudState{}, View{Page::Clock}, Transport::Usb, 0, Power{}, none);
            CHECK(c.buffer != d.buffer);
        }
    }
}

// Whether the pixel at `distance` times the dial's radius from its centre, `degrees` clockwise from
// 12, is black.
bool ink_at(const Image &image, const Dial &dial, double degrees, double distance)
{
    const double a = degrees * 3.14159265358979323846 / 180;
    const int x = dial.cx + static_cast<int>(std::lround(dial.r * distance * std::sin(a)));
    const int y = dial.cy - static_cast<int>(std::lround(dial.r * distance * std::cos(a)));
    return image.pixel(x, y) == 0;
}

// The analog face: a circle, twelve ticks with the four at 12, 3, 6 and 9 longer, the centre, black
// and white only, the date under the dial (HUD-022).
void the_analog_face_has_twelve_ticks_four_longer()
{
    Image image(480, 600);
    image.canvas.clear(GrayLevel::White);
    const Dial dial = analog_face(image.canvas, Rect{0, 0, 480, 600}, std::nullopt, "FRI 4 DEC 2026");
    image.save("analog-face");
    CHECK(dial.r >= 150);
    CHECK(image.only_black_and_white());
    CHECK(image.pixel(dial.cx, dial.cy) == 0);
    for (int i = 0; i < 48; ++i) CHECK(ink_at(image, dial, i * 7.5, 0.99));
    for (int i = 0; i < 12; ++i) {
        CHECK(ink_at(image, dial, i * 30, 0.88));
        CHECK(!ink_at(image, dial, i * 30 + 15, 0.88));
        CHECK(ink_at(image, dial, i * 30, 0.80) == (i % 3 == 0));
    }
    // Nothing else inside the dial without a time: no hands.
    CHECK(!ink_at(image, dial, 0, 0.5) && !ink_at(image, dial, 90, 0.5));
    // The date under it.
    CHECK(dial.cy + dial.r < 600 - kFontHeight * 3);
    CHECK(image.black(0, dial.cy + dial.r + 2, 480, 600 - dial.cy - dial.r - 2) > 200);
}

// The hands point at the time: the minute hand longer, the hour hand between its hours.
void the_analog_face_points_its_hands()
{
    const auto at = [](int hour, int minute) {
        CivilTime t;
        t.hour = hour;
        t.minute = minute;
        return t;
    };
    Image three(480, 600);
    three.canvas.clear(GrayLevel::White);
    const Dial dial = analog_face(three.canvas, Rect{0, 0, 480, 600}, at(15, 0), "FRI 4 DEC 2026");
    three.save("analog-face-1500");
    CHECK(ink_at(three, dial, 0, 0.62));   // the minute hand at 12
    CHECK(!ink_at(three, dial, 0, 0.71));  // clear of the long tick (shortened on 2026-12-04)
    CHECK(ink_at(three, dial, 90, 0.4));   // the hour hand at 3
    CHECK(!ink_at(three, dial, 90, 0.7));  // and shorter
    CHECK(!ink_at(three, dial, 270, 0.4) && !ink_at(three, dial, 180, 0.4));
    Image half(480, 600);
    half.canvas.clear(GrayLevel::White);
    analog_face(half.canvas, Rect{0, 0, 480, 600}, at(9, 30), "FRI 4 DEC 2026");
    half.save("analog-face-0930");
    CHECK(ink_at(half, dial, 180, 0.62));   // the minute hand at 6
    CHECK(ink_at(half, dial, 285, 0.4));    // the hour hand half way from 9 to 10
    CHECK(!ink_at(half, dial, 270, 0.45) && !ink_at(half, dial, 300, 0.45));
    CHECK(!ink_at(half, dial, 0, 0.62) && !ink_at(half, dial, 90, 0.4));
}

// The Dashboard's clock block draws the face the Clock page chose in the same orientation: the dial
// standing tall and digits standing wide when so chosen (HUD-024).
void the_dashboard_clock_follows_the_clock_view_per_orientation()
{
    const HudState state = with_data();
    Device mixed;
    mixed.prefs = change_view(Prefs{}, Page::Clock, Stand::Portrait);
    Device dial;
    dial.prefs = change_both(Prefs{}, Page::Clock);
    for (Orientation orientation : {Orientation::Landscape, Orientation::Portrait}) {
        const int w = frame_width(orientation);
        const int h = frame_height(orientation);
        const Rect block = dashboard_layout(Rect{0, 0, w, h}).clock;
        Image a(w, h);
        Image b(w, h);
        render(a.canvas, state, View{Page::Dashboard}, Transport::Usb, kNow, Power{}, mixed);
        render(b.canvas, state, View{Page::Dashboard}, Transport::Usb, kNow, Power{},
               orientation == Orientation::Portrait ? dial : Device{});
        bool same = true;
        for (int y = block.y; y < block.y + block.h; ++y)
            for (int x = block.x; x < block.x + block.w; ++x) same = same && a.pixel(x, y) == b.pixel(x, y);
        CHECK(same);
    }
}

// The Dashboard's clock block draws the face the Clock page last chose (HUD-022).
void the_dashboard_clock_follows_the_clock_view()
{
    const HudState state = with_data();
    for (Orientation orientation : {Orientation::Landscape, Orientation::Portrait}) {
        const int w = frame_width(orientation);
        const int h = frame_height(orientation);
        const Rect block = dashboard_layout(Rect{0, 0, w, h}).clock;
        std::vector<Image> views;
        Device device;
        for (int view = 0; view < 2; ++view) {
            views.emplace_back(w, h);
            render(views.back().canvas, state, View{Page::Dashboard}, Transport::Usb, kNow, Power{}, device);
            device.prefs = change_both(device.prefs, Page::Clock);
        }
        views[1].save(std::string("dashboard-analog-") + std::to_string(w));
        const auto same_block = [&](const Image &a, const Image &b) {
            for (int y = block.y; y < block.y + block.h; ++y)
                for (int x = block.x; x < block.x + block.w; ++x)
                    if (a.pixel(x, y) != b.pixel(x, y)) return false;
            return true;
        };
        CHECK(!same_block(views[0], views[1]));
        bool grey = false;
        for (int y = block.y; y < block.y + block.h; ++y)
            for (int x = block.x; x < block.x + block.w; ++x) grey = grey || (views[1].pixel(x, y) % 3 != 0);
        CHECK(!grey);
    }
}

// Distinct x of the leftmost ink over the rows of `area`: a scaled bitmap has one per font column
// at most, a smooth outline many.
int left_edges(const Image &image, const Rect &area)
{
    std::vector<int> edges;
    for (int y = area.y; y < area.y + area.h; ++y)
        for (int x = area.x; x < area.x + area.w; ++x)
            if (image.pixel(x, y) == 0) {
                if (std::find(edges.begin(), edges.end(), x) == edges.end()) edges.push_back(x);
                break;
            }
    return static_cast<int>(edges.size());
}

// The large time is drawn with round strokes: every digit, ':' and '-' has ink, each its own shape,
// all within the box clock_digits_width gives; a curve has many left edges where the 5x7 font
// scaled up has at most five (HUD-017).
void the_clock_digits_are_drawn_smooth()
{
    const int height = 112;
    std::vector<std::vector<uint8_t>> shapes;
    for (const char c : std::string("0123456789:-")) {
        const std::string one(1, c);
        const int width = clock_digits_width(one, height);
        CHECK(width > 0 && width < height);
        Image image(width + 40, height + 40);
        image.canvas.clear(GrayLevel::White);
        clock_digits(image.canvas, 20, 20, one, height);
        CHECK(image.black(20, 20, width, height) > 100);
        CHECK(image.black(0, 0, image.w, image.h) == image.black(20, 20, width, height));
        CHECK(image.only_black_and_white());
        CHECK(std::find(shapes.begin(), shapes.end(), image.buffer) == shapes.end());
        shapes.push_back(image.buffer);
        if (c == '0' || c == '2' || c == '3' || c == '6' || c == '8' || c == '9')
            CHECK(left_edges(image, Rect{0, 0, image.w, image.h}) >= 12);
    }
    CHECK(clock_digits_width("14:05", height) ==
          clock_digits_width("1", height) + clock_digits_width("4", height) + clock_digits_width(":", height) +
              clock_digits_width("0", height) + clock_digits_width("5", height));
    CHECK(clock_digits_width("?", height) == 0);
}

// A stroke covers exactly the pixels whose centre lies within its radius of the segment, at any
// angle and length, from a fractional start, as a dot, and cut at the canvas's edges (HUD-020: it
// is filled by rows of spans instead of testing every pixel of its box).
void a_stroke_covers_the_pixels_within_its_radius()
{
    struct Case {
        float ax, ay, bx, by, r;
    };
    const Case cases[] = {
        {20, 20, 100, 20, 6.5f},      {20, 20, 20, 100, 6.5f},     {10.3f, 12.7f, 97.1f, 83.9f, 9.1f},
        {90, 10, 15, 95, 4.2f},       {50, 50, 50, 50, 8},         {50.5f, 50.5f, 50.5f, 50.5f, 3.7f},
        {-10, 60, 60, -10, 12},       {100, 100, 130, 105, 20},    {30, 70, 31, 20, 1.5f},
        {11.5f, 6.5f, 60.5f, 6.5f, 6.5f},
    };
    for (const Case &c : cases) {
        Image image(120, 120);
        image.canvas.clear(GrayLevel::White);
        stroke(image.canvas, c.ax, c.ay, c.bx, c.by, c.r, GrayLevel::Black);
        int wrong = 0;
        int ink = 0;
        for (int y = 0; y < image.h; ++y)
            for (int x = 0; x < image.w; ++x) {
                const double px = x + 0.5 - c.ax;
                const double py = y + 0.5 - c.ay;
                const double dx = double{c.bx} - c.ax;
                const double dy = double{c.by} - c.ay;
                const double length2 = dx * dx + dy * dy;
                const double t = length2 > 0 ? std::clamp((px * dx + py * dy) / length2, 0.0, 1.0) : 0.0;
                const double ex = px - t * dx;
                const double ey = py - t * dy;
                const bool inside = ex * ex + ey * ey <= double{c.r} * c.r;
                ink += inside;
                wrong += inside != (image.pixel(x, y) == 0);
            }
        CHECK(ink > 0);
        CHECK(wrong == 0);
        if (wrong != 0) std::printf("    stroke (%g,%g)-(%g,%g) r=%g: %d pixels differ\n", c.ax, c.ay, c.bx, c.by, c.r, wrong);
    }
}

// The bands of rows with ink in `image` from `top` to `bottom`: [first row, last row].
std::vector<std::pair<int, int>> row_bands(const Image &image, int top, int bottom)
{
    std::vector<std::pair<int, int>> bands;
    for (int y = top; y < bottom; ++y) {
        if (image.black(0, y, image.w, 1) == 0) continue;
        if (!bands.empty() && bands.back().second == y - 1) bands.back().second = y;
        else bands.emplace_back(y, y);
    }
    return bands;
}

// In a tall area the time goes on two lines, hours over minutes, each far taller than the one line
// would be; in a wide one it stays on one line (HUD-017).
void the_clock_face_stacks_the_time_when_tall()
{
    Image tall(480, 750);
    tall.canvas.clear(GrayLevel::White);
    clock_face(tall.canvas, Rect{0, 0, 480, 750}, {"07:10", "FRI 4 DEC 2026"});
    tall.save("clock-face-tall");
    const auto bands = row_bands(tall, 0, 750);
    CHECK(bands.size() == 3);
    if (bands.size() >= 2) {
        CHECK(bands[0].second - bands[0].first >= 200 && bands[1].second - bands[1].first >= 200);
        CHECK(bands[1].second < 750 - kMargin);
    }
    Image wide(800, 430);
    wide.canvas.clear(GrayLevel::White);
    clock_face(wide.canvas, Rect{0, 0, 800, 430}, {"07:10", "FRI 4 DEC 2026"});
    CHECK(row_bands(wide, 0, 430).size() == 2);
}

// The date is drawn under the time, whole, on one or two lines, and nothing follows it: the Clock
// page's body and the Dashboard's clock block, in both orientations (HUD-021).
void the_clock_face_draws_the_date_under_the_time()
{
    struct Case {
        Rect area;
        const char *name;
    };
    const Rect landscape{0, 0, frame_width(Orientation::Landscape), frame_height(Orientation::Landscape)};
    const Rect portrait{0, 0, frame_width(Orientation::Portrait), frame_height(Orientation::Portrait)};
    const auto body = [](const Rect &a) { return Rect{0, 0, a.w, a.h - kStatusBarHeight}; };
    const auto block = [](const Rect &a) {
        const Rect r = dashboard_layout(a).clock;
        return Rect{0, 0, r.w, r.h};
    };
    const Case cases[] = {
        {body(landscape), "clock-date-800"},
        {body(portrait), "clock-date-480"},
        {block(landscape), "clock-date-block-800"},
        {block(portrait), "clock-date-block-480"},
    };
    for (const Case &c : cases) {
        Image image(c.area.w, c.area.h);
        image.canvas.clear(GrayLevel::White);
        clock_face(image.canvas, c.area, {"07:10", "FRI 4 DEC 2026"});
        image.save(c.name);
        const auto bands = row_bands(image, 0, c.area.h);
        CHECK(bands.size() >= 2);
        if (bands.size() < 2) continue;
        // The date: the bands below the time (one, or two when it wraps), the time the tallest.
        size_t time = 0;
        for (size_t i = 0; i < bands.size(); ++i)
            if (bands[i].second - bands[i].first > bands[time].second - bands[time].first) time = i;
        CHECK(time + 1 < bands.size() && bands.size() - time - 1 <= 2);
        if (time + 1 >= bands.size()) continue;
        CHECK(bands.back().second < c.area.h - kMargin / 2);
    }
}

WeatherState warsaw_weather();

// The Weather page shows every line above the source, in either orientation and both views (HUD-017).
void the_weather_page_shows_every_line()
{
    for (Orientation orientation : {Orientation::Landscape, Orientation::Portrait}) {
        const int w = frame_width(orientation);
        const int h = frame_height(orientation);
        Device device;
        device.provisioned = true;
        device.weather = warsaw_weather();
        Image image(w, h);
        render(image.canvas, HudState{}, View{Page::Weather}, Transport::None, 1000, Power{}, device);
        image.save(std::string("weather-fill-") + std::to_string(w));
        const int source = h - kFontHeight * 2 - kMargin;
        const auto bands = row_bands(image, kStatusBarHeight + 1, h);
        // The title's rows, the symbol and temperature, each row of the lines under them, the source:
        // nothing left out (HUD-077).
        const auto lines = weather_lines(device.weather, true, 1000, 0);
        const int width = w - 2 * kMargin;
        size_t rows = break_line(lines[0], kTitleGap, static_cast<size_t>(chars_in(width, 4))).size() + 1;
        for (size_t i = 2; i + 1 < lines.size(); ++i)
            rows += break_line(lines[i], kPartGap, static_cast<size_t>(chars_in(width, 3))).size();
        CHECK(bands.size() == rows + 1);
        if (bands.size() != rows + 1) continue;
        CHECK(bands[rows - 1].second < source);
        // In the second view too: the city, the days, then the room apart.
        Device days = device;
        days.prefs = change_both(days.prefs, Page::Weather);
        Image second(w, h);
        render(second.canvas, HudState{}, View{Page::Weather}, Transport::None, 1000, Power{}, days);
        CHECK(row_bands(second, kStatusBarHeight + 1, h).size() == device.weather.weather->days.size() + 3);
    }
}

// The Clock page writes its time with those digits, centred, not with the scaled font (HUD-017).
void the_clock_face_uses_the_drawn_digits()
{
    Image image(800, 400);
    image.canvas.clear(GrayLevel::White);
    clock_face(image.canvas, Rect{0, 0, 800, 400}, {"10:00", "TUE 2 DEC 2025"});
    image.save("clock-face-digits");
    // The time's rows: from the first ink down to the first blank row after it.
    int top = 0;
    while (top < 400 && image.black(0, top, 800, 1) == 0) ++top;
    int bottom = top;
    while (bottom < 400 && image.black(0, bottom, 800, 1) > 0) ++bottom;
    CHECK(bottom - top >= 80);
    CHECK(left_edges(image, Rect{0, top, 800, bottom - top}) >= 12);
    int left = 0;
    while (left < 800 && image.black(left, top, 1, bottom - top) == 0) ++left;
    int right = 799;
    while (right > 0 && image.black(right, top, 1, bottom - top) == 0) --right;
    CHECK(std::abs((left + right) / 2 - 400) <= 8);
}

// --- About (HUD-023) -----------------------------------------------------------------------------

// Sizes in binary units, as the About page writes them.
void about_writes_sizes_in_binary_units()
{
    CHECK(format_size(0) == "0B");
    CHECK(format_size(512) == "512B");
    CHECK(format_size(1024) == "1K");
    CHECK(format_size(283360) == "277K");
    CHECK(format_size(1048575) == "1M");
    CHECK(format_size(1252640) == "1.2M");
    CHECK(format_size(1536000) == "1.5M");
    CHECK(format_size(2 * 1048576) == "2M");
}

// The page lists the version, the commit's date, the app partition's use and room, and how full
// NVS is; what is unknown says so or is left out.
void about_lists_the_firmware_and_its_flash()
{
    FirmwareInfo info;
    info.version = "0.2.0";
    info.date = "2026-12-04 09:32";
    info.app_size = 1252640;
    info.app_partition = 1536000;
    info.nvs_used = 37;
    info.nvs_total = 630;
    CHECK((about_lines(info) == std::vector<std::string>{"VERSION 0.2.0", "2026-12-04 09:32 UTC",
                                                         "APP 1.2M OF 1.5M", "277K FREE", "NVS 6% USED"}));
    CHECK(about_hint(info) == "0.2.0");
    CHECK((about_lines(FirmwareInfo{}) == std::vector<std::string>{"VERSION ?", "APP SIZE UNKNOWN", "NVS UNKNOWN"}));
    CHECK(about_hint(FirmwareInfo{}).empty());
}

// A run on battery (HUD-043) starts when the cable goes, with the RTC's time and the gauge's
// remaining charge, and ends when it comes back; nothing changes without both readings, and a run
// left open by a restart on battery goes on.
void a_battery_run_starts_without_the_cable_and_ends_with_it()
{
    std::optional<BatteryRun> run;
    CHECK(!battery_run_update(run, true, 1000, 1500));  // on the cable, nothing to record
    CHECK(!run);
    CHECK(!battery_run_update(run, false, std::nullopt, 1500));  // no time yet
    CHECK(!battery_run_update(run, false, 1000, std::nullopt));  // no gauge
    CHECK(!run);
    CHECK(battery_run_update(run, false, 1000, 1500));
    CHECK(run && run->start_utc == 1000 && run->start_mah == 1500 && !run->end_utc && !run->end_mah);
    CHECK(!battery_run_update(run, false, 2000, 1490));  // still on battery: the same run
    CHECK(run->start_utc == 1000 && !run->end_utc);
    CHECK(!battery_run_update(run, true, 8800, std::nullopt));  // no reading: still open
    CHECK(!run->end_utc);
    CHECK(battery_run_update(run, true, 8800, 1446));
    CHECK(run->end_utc == 8800 && run->end_mah == 1446);
    CHECK(!battery_run_update(run, true, 9000, 1460));  // charging: the run stays as it ended
    CHECK(run->end_utc == 8800 && run->end_mah == 1446);
    CHECK(battery_run_update(run, false, 9100, 1470));  // the cable goes again: a new run
    CHECK(run->start_utc == 9100 && run->start_mah == 1470 && !run->end_utc);
}

// The line for the run: how long, the charge used and the average current, "NOW" while it goes
// on and "LAST" once the cable is back; no average under a minute, no line without a run.
void about_shows_the_battery_run()
{
    BatteryRun run;
    run.start_utc = 1000;
    run.start_mah = 1500;
    CHECK(battery_run_line(std::nullopt, 9000, 1400).empty());
    // 2h10m and 54 mAh: 24.9 mA on average.
    CHECK(battery_run_line(run, 1000 + 7800, 1446) == "NOW 2H10M -54MAH -25MA");
    CHECK(battery_run_line(run, 1000 + 45, 1500) == "NOW 45S 0MAH");
    CHECK(battery_run_line(run, 1000 + 7800, std::nullopt) == "NOW 2H10M");
    run.end_utc = 1000 + 7800;
    run.end_mah = 1446;
    CHECK(battery_run_line(run, 99999, 1600) == "LAST 2H10M -54MAH -25MA");
}

// The run is kept in NVS across the restart that opening the USB port causes; anything else read
// back is no run.
void a_battery_run_survives_its_encoding()
{
    BatteryRun run;
    run.start_utc = 1764800000;
    run.start_mah = 1500;
    const auto open = decode_battery_run(encode_battery_run(run));
    CHECK(open && open->start_utc == run.start_utc && open->start_mah == 1500 && !open->end_utc &&
          !open->end_mah);
    run.end_utc = 1764807800;
    run.end_mah = 1446;
    const auto closed = decode_battery_run(encode_battery_run(run));
    CHECK(closed && closed->end_utc == 1764807800 && closed->end_mah == 1446);
    CHECK(!decode_battery_run({}));
    CHECK(!decode_battery_run(std::vector<uint8_t>(5, 0)));
}

// About opens from its tile, shows over any problem like Settings, and ignores UP and DOWN; OK
// held goes Home with its tile selected. It is not on the ring.
// A show request's view on About opens the screens its OK steps through, the problems' later
// screens after them, and the answer numbers them alike; other pages keep their views in Prefs
// (HUD-051, aHerald's AH-361).
void a_show_request_opens_about_views()
{
    HudState state;
    Nav nav;
    nav.show(Page::About);
    CHECK(nav.own_view() == 0);
    CHECK(nav.show_view(1));
    CHECK(nav.view(state).debug == 0 && nav.own_view() == 1);
    CHECK(nav.show_view(2));
    CHECK(nav.view(state).debug == 1 && nav.view(state).log == 0 && nav.own_view() == 2);
    CHECK(nav.show_view(5));
    CHECK(nav.view(state).debug == 1 && nav.view(state).log == 3 && nav.own_view() == 5);
    // As the buttons: DOWN steps on from the screen shown, OK goes back to About.
    nav.press(Button::Down, state, kSettingItems);
    CHECK(nav.view(state).log == 4 && nav.own_view() == 6);
    nav.press(Button::Ok, state, kSettingItems);
    CHECK(nav.view(state).debug == -1 && nav.own_view() == 0);
    CHECK(nav.show_view(1) && nav.show_view(0));
    CHECK(nav.view(state).debug == -1);
    CHECK(nav.show_view(-1) && nav.view(state).debug == -1);
    // Another page: Prefs keep its view.
    nav.show(Page::Clock);
    CHECK(!nav.show_view(1));
    CHECK(!nav.own_view().has_value());
    CHECK(nav.view(state).debug == -1);
}

void about_opens_from_its_tile_and_held_ok_goes_home()
{
    const HudState state = with_data();
    Nav nav;
    open_from_home(nav, state, Page::About);
    CHECK(nav.page() == Page::About);
    CHECK(screen_for(state, nav.view(state)) == Screen::About);
    CHECK(screen_for(HudState{}, nav.view(HudState{})) == Screen::About);
    for (Button button : {Button::Up, Button::Down}) {
        CHECK(nav.press(button, state, kSettingItems) == Action::None);
        CHECK(nav.page() == Page::About && nav.view(state).debug == -1);
    }
    nav.press(Button::LongOk, state, kSettingItems);
    CHECK(nav.page() == Page::Home && kTiles[nav.view(state).tile] == Page::About);
    open_from_home(nav, state, Page::Weather);
    for (int i = 0; i < 8; ++i) {
        nav.press(Button::Down, state, kSettingItems);
        CHECK(nav.page() != Page::About);
    }
}

// OK or a tap on About steps round its views over any problem, as on the other pages: About, then
// the three debug pages (HUD-046), then About again; UP and DOWN leave the view; OK held goes Home
// and About opens on its own view again.
void about_ok_steps_round_its_views()
{
    const HudState state = with_data();
    Nav nav;
    open_from_home(nav, state, Page::About);
    CHECK(nav.press(Button::Ok, state, kSettingItems) == Action::None);
    CHECK(nav.page() == Page::About && nav.view(state).debug == 0);
    CHECK(screen_for(state, nav.view(state)) == Screen::Debug);
    CHECK(screen_for(HudState{}, nav.view(HudState{})) == Screen::Debug);
    for (Button button : {Button::Up, Button::Down}) {
        nav.press(button, state, kSettingItems);
        CHECK(nav.page() == Page::About && nav.view(state).debug == 0);
    }
    nav.tap(-1, state, kSettingItems);
    CHECK(nav.view(state).debug == kDebugPages - 1);
    nav.press(Button::Ok, state, kSettingItems);
    CHECK(nav.page() == Page::About && nav.view(state).debug == -1);
    CHECK(screen_for(state, nav.view(state)) == Screen::About);
    nav.press(Button::Ok, state, kSettingItems);
    nav.press(Button::LongOk, state, kSettingItems);
    CHECK(nav.page() == Page::Home);
    open_from_home(nav, state, Page::About);
    CHECK(nav.view(state).debug == -1);
}

// On the problems' page DOWN steps to the next screen of older problems and UP to the one before,
// round the screens as UP and DOWN go round elsewhere; leaving the page starts it at the first
// again (HUD-046).
void up_and_down_step_the_problem_screens()
{
    const HudState state = with_data();
    Nav nav;
    open_from_home(nav, state, Page::About);
    for (int i = 0; i < kDebugPages; ++i) nav.press(Button::Ok, state, kSettingItems);
    CHECK(nav.view(state).debug == 1 && nav.view(state).log == 0);
    nav.press(Button::Up, state, kSettingItems);
    CHECK(nav.view(state).log == -1);  // the last screen
    nav.press(Button::Down, state, kSettingItems);
    nav.press(Button::Down, state, kSettingItems);
    CHECK(nav.view(state).log == 1);
    nav.press(Button::Ok, state, kSettingItems);
    for (int i = 0; i < kDebugPages; ++i) nav.press(Button::Ok, state, kSettingItems);
    CHECK(nav.view(state).debug == 1 && nav.view(state).log == 0);
    // The system page steps round its screens too, and OK leaves it at its first (HUD-052).
    nav.press(Button::Ok, state, kSettingItems);
    nav.press(Button::Ok, state, kSettingItems);
    CHECK(nav.view(state).debug == 0);
    nav.press(Button::Down, state, kSettingItems);
    CHECK(nav.view(state).log == 1);
    nav.press(Button::Ok, state, kSettingItems);
    CHECK(nav.view(state).debug == 1 && nav.view(state).log == 0);

    // The problems' page lists every problem kept; the screens split them.
    DebugInfo info;
    for (int i = 0; i < 40; ++i) info.problems.push_back({kNow - i * 60'000, "poll open: ESP_ERR_HTTP_CONNECT"});
    info.problems_total = 40;
    const auto lines = debug_lines(info, 1, {"LINK: USB"}, std::nullopt, kNow);
    CHECK(lines.size() == 41 && lines[0] == "LOG" && lines[40] == "39M AGO poll open: ESP_ERR_HTTP_CONNECT");
    for (Orientation orientation : {Orientation::Landscape, Orientation::Portrait}) {
        const int w = frame_width(orientation);
        const int h = frame_height(orientation);
        const Rect body{0, kStatusBarHeight, w, h - kStatusBarHeight};
        const auto starts = debug_screen_starts(lines, body);
        CHECK(starts.size() > 2 && starts.front() == 1);
        for (size_t i = 1; i < starts.size(); ++i) CHECK(starts[i] > starts[i - 1] && starts[i] < lines.size());
        CHECK((debug_screen_starts({"LOG", "NONE"}, body) == std::vector<size_t>{1}));
        // Each screen shows its own problems; stepping past the last comes round to the first.
        Device device;
        device.debug = info;
        View view{Page::About};
        view.debug = 2;
        const auto shot = [&](int log) {
            view.log = log;
            Image image(w, h);
            render(image.canvas, with_data(), view, Transport::Usb, kNow, Power{}, device);
            return image;
        };
        const int screens = static_cast<int>(starts.size());
        const Image first = shot(0);
        const Image second = shot(1);
        const Image round = shot(screens);
        const Image last = shot(screens - 1);
        const Image before = shot(-1);
        first.save(std::string("debug-problems-1-") + std::to_string(w));
        last.save(std::string("debug-problems-last-") + std::to_string(w));
        CHECK(!same(first, second, 0, kStatusBarHeight, w, h - kStatusBarHeight));
        CHECK(same(first, round, 0, 0, w, h) && same(last, before, 0, 0, w, h));
    }
}

// --- diagnostics (HUD-059) ----------------------------------------------------------------------

// The power log keeps the latest day of rows, the oldest first, through a restart of the store's
// owner; a store that does not hold a log (power lost, damaged) starts empty.
void the_power_log_keeps_a_day_through_restarts()
{
    static PowerStore store;
    std::memset(static_cast<void *>(&store), 0xA5, sizeof store);  // what RTC memory holds after a power loss
    {
        PowerLog log(store);
        CHECK(log.oldest_first().empty());
        for (uint32_t i = 0; i < kPowerRows + 2; ++i) {
            PowerRow row{};
            row.t = 1000 + i;
            log.add(row);
        }
    }
    PowerLog again(store);  // the next boot
    const auto rows = again.oldest_first();
    CHECK(rows.size() == kPowerRows);
    CHECK(!rows.empty() && rows.front().t == 1002 && rows.back().t == 1000 + kPowerRows + 1);
    reinterpret_cast<uint8_t *>(&store)[100] ^= 1;
    PowerLog damaged(store);
    CHECK(damaged.oldest_first().empty());
}

// Opening a store says why it started empty, so a log lost over deep sleep can be told from a
// power loss (HUD-059): nothing of ours, damaged, or kept.
void the_power_log_says_why_it_started_empty()
{
    static PowerStore store;
    std::memset(static_cast<void *>(&store), 0xA5, sizeof store);
    CHECK(std::string(PowerLog(store).cleared()) == "magic");
    {
        PowerLog log(store);
        CHECK(std::string(log.cleared()).empty());
        log.add(PowerRow{});
    }
    reinterpret_cast<uint8_t *>(&store)[100] ^= 1;
    CHECK(std::string(PowerLog(store).cleared()).rfind("crc", 0) == 0);
}

// A damaged store names the rows it lost, a part of 36 rows at a time, or the header, so the
// damage over deep sleep can be placed in RTC memory (HUD-059).
void the_power_log_says_where_it_was_damaged()
{
    static PowerStore store;
    std::memset(static_cast<void *>(&store), 0, sizeof store);
    {
        PowerLog log(store);
        for (int i = 0; i < 3; ++i) log.add(PowerRow{});
    }
    store.rows[40].mv ^= 1;
    store.rows[200].mv ^= 1;
    CHECK(std::string(PowerLog(store).cleared()) == "crc 1,5");
    {
        PowerLog log(store);
        log.add(PowerRow{});
    }
    store.count ^= 1;
    CHECK(std::string(PowerLog(store).cleared()) == "crc header");
}

// The stores live in memory the boot leaves alone (RTC_NOINIT_ATTR, EXT_RAM_NOINIT_ATTR), but a
// C++ object there is still default-initialised at boot. A store with a constructor (PowerRow's
// default member initialisers gave PowerStore one) has its rows zeroed at every start; on the
// Sticky the pattern test found exactly PowerStore::rows zeroed after deep sleep (HUD-059).
template <typename Store>
bool default_initialisation_keeps()
{
    alignas(Store) static uint8_t bytes[sizeof(Store)];
    fill_pattern(bytes, sizeof bytes);
    new (bytes) Store;  // what the start does to a static object
    return pattern_damage(bytes, sizeof bytes).bad_words == 0;
}

void a_boot_leaves_the_stores_as_they_were()
{
    CHECK(default_initialisation_keeps<PowerStore>());
    CHECK(default_initialisation_keeps<ProblemStore>());
    CHECK(default_initialisation_keeps<EventHead>());
    CHECK(default_initialisation_keeps<EventEntry>());
}

// A pattern laid over RTC memory before deep sleep shows after it which bytes changed and what
// they held (HUD-059).
void a_pattern_shows_which_bytes_changed()
{
    uint8_t bytes[64];
    fill_pattern(bytes, sizeof bytes);
    CHECK(bytes[0] == 1 && bytes[1] == 0 && bytes[2] == 2 && bytes[63] == 0);
    CHECK(pattern_damage(bytes, sizeof bytes).bad_words == 0);
    bytes[10] = 0;  // word 5
    bytes[12] = 0;  // word 6
    bytes[41] = 0xFF;  // word 20
    const PatternDamage damage = pattern_damage(bytes, sizeof bytes);
    CHECK(damage.bad_words == 3);
    CHECK(damage.runs.size() == 2);
    CHECK(damage.runs.size() == 2 && damage.runs[0].first == 10 && damage.runs[0].last == 13 &&
          damage.runs[0].found == 0);
    CHECK(damage.runs.size() == 2 && damage.runs[1].first == 40 && damage.runs[1].last == 41 &&
          damage.runs[1].found == 0xFF15);
}

// A period counts the display loop's wakes, the share of its time lying still and held awake, and
// what happened since the period before; the first row after a start and the last before deep
// sleep are marked.
void a_power_period_counts_wakes_stillness_and_what_happened()
{
    const int64_t boot = 10'000;
    PowerMeter meter(boot);
    meter.pass(boot, false);
    meter.pass(boot + 60'000, true);   // still from here
    meter.pass(boot + 240'000, true);
    CHECK(!meter.due(boot + kPowerPeriodMs - 1));
    CHECK(meter.due(boot + kPowerPeriodMs));
    PowerReading reading;
    reading.utc = 1'765'170'300;
    reading.ma = -82;
    reading.mah = 6120;
    reading.mv = 3990;
    reading.percent = 99;
    reading.external = false;
    reading.charging = true;
    reading.rssi = -74;
    reading.totals = {3000, 5, 1, 7, 0, 6};
    const PowerRow first = meter.take(boot + kPowerPeriodMs, reading);
    CHECK(first.t == 1'765'170'300 && first.up_min == 5);
    CHECK(first.ma == -82 && first.mah == 6120 && first.mv == 3990 && first.pct == 99);
    CHECK(first.flags == (kRowStart | kRowJoined));  // on battery nothing charges (HUD-064)
    CHECK(first.still == 80);  // 240 of 300 s
    CHECK(first.held == 1);    // 3 of 300 s
    CHECK(first.wakes == 3);
    CHECK(first.polls == 5 && first.failed == 1 && first.touch == 7 && first.full == 0 && first.partial == 6);
    CHECK(first.rssi == -74);
    // The next period: only what came since, no start mark; on the cable, not joined, no clock.
    meter.pass(boot + kPowerPeriodMs + 1000, false);
    PowerReading later;
    later.external = true;
    later.totals = {3000, 6, 1, 7, 2, 300};
    const PowerRow second = meter.take(boot + 2 * kPowerPeriodMs, later);
    CHECK(second.t == 0 && second.flags == kRowCable && second.rssi == 0);
    CHECK(second.still == 0 && second.wakes == 1);
    CHECK(second.polls == 1 && second.failed == 0 && second.full == 2 && second.partial == 255);
    CHECK(second.ma == 0 && second.mah == 0 && second.mv == 0);
    const PowerRow last = meter.take(boot + 2 * kPowerPeriodMs + 30'000, later, true);
    CHECK((last.flags & kRowSleep) != 0 && last.up_min == 10);
}

// The problem log keeps the latest kStoredProblems through restarts, counts all, folds and cuts
// each, and places each in time: on this boot's counter, by the clock for an earlier boot, and
// without a time when neither is known.
void the_problem_log_keeps_the_latest_through_restarts()
{
    static ProblemStore store;
    std::memset(&store, 0x5A, sizeof store);
    {
        ProblemLog log(store);
        CHECK(log.newest_first(std::nullopt, 0).empty() && log.total() == 0);
        log.add(std::nullopt, 2'000, "wifi start: ESP_FAIL");  // before the clock
        log.add(int64_t{1'765'170'000}, 50'000, "poll open: ESP_ERR_HTTP_CONNECT");
        const auto here = log.newest_first(int64_t{1'765'170'100}, 150'000);
        CHECK(here.size() == 2 && here[0].ms == 50'000 && here[1].ms == 2'000 && here[1].known);
        // Unix seconds for aHerald: the one before the clock from this boot's counter.
        const auto sent = log.oldest_first(int64_t{1'765'170'100}, 150'000);
        CHECK(sent.size() == 2 && sent[0].first == 1'765'170'100 - 148 && sent[1].first == 1'765'170'000);
        const auto unknown = log.oldest_first(std::nullopt, 150'000);
        CHECK(!unknown.empty() && unknown[0].first == 0);
    }
    ProblemLog next(store);  // after deep sleep
    const auto earlier = next.newest_first(int64_t{1'765'173'600}, 5'000);
    CHECK(earlier.size() == 2 && next.total() == 2);
    CHECK(earlier.size() == 2 && earlier[0].known && earlier[0].ms == 5'000 - 3'600'000);
    CHECK(earlier.size() == 2 && !earlier[1].known);
    for (int i = 0; i < static_cast<int>(kStoredProblems) + 3; ++i)
        next.add(std::nullopt, 6'000 + i, "STAGE " + std::to_string(i));
    const auto kept = next.newest_first(std::nullopt, 60'000);
    CHECK(kept.size() == kStoredProblems && next.total() == kStoredProblems + 5);
    CHECK(!kept.empty() && kept.front().what == "STAGE " + std::to_string(kStoredProblems + 2));
    next.add(std::nullopt, 70'000, "Wi-Fi: Сеть " + std::string(80, 'x'));
    const auto folded = next.newest_first(std::nullopt, 70'000);
    CHECK(!folded.empty() && folded[0].what.size() <= kProblemChars && folded[0].what.rfind("Wi-Fi: Set", 0) == 0);
    reinterpret_cast<uint8_t *>(&store)[40] ^= 1;
    ProblemLog damaged(store);
    CHECK(damaged.total() == 0 && damaged.newest_first(std::nullopt, 0).empty());
}

// A core dump's problem line fits a problem record whole, its cause and PC first to be kept: a
// task name of FreeRTOS's longest (15 characters) and the largest cause still leave both in it.
void a_core_dump_line_keeps_its_cause_and_pc_in_the_problem_log()
{
    static ProblemStore store;
    std::memset(&store, 0, sizeof store);
    ProblemLog log(store);
    log.add(std::nullopt, 1'000, core_dump_line("esp_timer", 0x420e0377, 29));
    log.add(std::nullopt, 2'000, core_dump_line("fifteen_chars_x", 0x420e0377, UINT32_MAX));
    const auto kept = log.newest_first(std::nullopt, 3'000);
    CHECK(kept.size() == 2);
    if (kept.size() != 2) return;
    CHECK(kept[1].what.find("cause 29") != std::string::npos);
    CHECK(kept[1].what.find("420e0377") != std::string::npos);
    CHECK(kept[1].what.find("esp_timer") != std::string::npos);
    CHECK(kept[0].what.find("cause 4294967295") != std::string::npos);
    CHECK(kept[0].what.find("420e0377") != std::string::npos);
}

DiagInput fixture_diag_input()
{
    DiagInput input;
    input.id = 5;
    input.fw = "0.36.0";
    input.reset = "deep_sleep";
    input.info.uptime_ms = 45'720'000;
    input.info.heap_k = 182;
    input.info.heap_min_k = 167;
    input.info.psram_k = 7616;
    input.info.full_refreshes = 13;
    input.info.partial_refreshes = 1202;
    input.info.percent = 84;
    input.info.mv = 3940;
    input.info.ma = 0;
    input.info.external = true;
    input.info.charging = false;
    input.info.run = "7H12M -1210MAH -168MA";
    input.info.rssi = -74;
    input.local_ms = 45'720'000;
    input.info.poll_ms = 45'660'000;
    input.link = "usb";
    input.token = true;
    input.problems = {{1'765'170'000, "poll open: ESP_ERR_HTTP_CONNECT"}};
    input.problems_total = 1;
    PowerRow a{};
    a.t = 1'765'170'300; a.up_min = 5; a.flags = 9; a.ma = -82; a.mah = 6120; a.mv = 3990; a.pct = 99;
    a.still = 95; a.held = 4; a.wakes = 12; a.full = 0; a.partial = 6; a.polls = 5; a.failed = 0;
    a.touch = 0; a.rssi = -74;
    PowerRow b = a;
    b.t = 1'765'170'600; b.up_min = 10; b.flags = 4; b.ma = -79; b.mah = 6113; b.mv = 3986;
    b.still = 100; b.held = 3; b.wakes = 10; b.partial = 5; b.rssi = -73;
    input.rows = {a, b};
    return input;
}

// On battery nothing charges, whatever eco charge allows: the power row and the diagnostics say
// charging only on the cable (HUD-064).
void charging_is_reported_only_on_the_cable()
{
    PowerMeter meter(0);
    PowerReading reading;
    reading.external = false;
    reading.charging = true;
    CHECK((meter.take(kPowerPeriodMs, reading).flags & kRowCharging) == 0);
    reading.external = true;
    CHECK((meter.take(2 * kPowerPeriodMs, reading).flags & kRowCharging) != 0);
    DiagInput input = fixture_diag_input();
    input.info.external = false;
    input.info.charging = true;
    CHECK(diag_records(input).front().find("\"charging\":false") != std::string::npos);
    input.info.external = true;
    CHECK(diag_records(input).front().find("\"charging\":true") != std::string::npos);
}

// A draw from 150 mA on battery starts a spike in the debug log, with the reading (HUD-064).
void a_current_spike_on_battery_is_logged_from_150_ma()
{
    CurrentWatch watch;
    CHECK(watch.update(0, false, -149, 7000).empty());
    CHECK(watch.update(60'000, false, -380, 6990) == "current high: -380 mA, 6990 mAh");
}

// While a spike lasts its readings are logged at most every 50 s, until the draw falls below
// 120 mA; its end says how long it took, its peak and the charge it used (HUD-064).
void a_current_spike_is_followed_until_it_ends()
{
    CurrentWatch watch;
    CHECK(watch.update(0, false, -380, 7000) == "current high: -380 mA, 7000 mAh");
    CHECK(watch.update(30'000, false, -600, 6996).empty());
    CHECK(watch.update(60'000, false, -636, 6990) == "current: -636 mA, 6990 mAh");
    CHECK(watch.update(120'000, false, -130, 6982) == "current: -130 mA, 6982 mAh");
    CHECK(watch.update(180'000, false, -72, 6980) == "current back: -72 mA after 3 min, peak -636, 20 mAh");
    CHECK(watch.update(240'000, false, -60, 6979).empty());
    CHECK(watch.update(300'000, false, -200, 6975) == "current high: -200 mA, 6975 mAh");
}

// On the cable nothing is watched, and plugging in ends a spike; a reading the gauge could not give
// changes nothing (HUD-064).
void a_current_spike_ignores_the_cable_and_unknown_readings()
{
    CurrentWatch watch;
    CHECK(watch.update(0, true, -500, 7000).empty());
    CHECK(watch.update(60'000, false, std::nullopt, std::nullopt).empty());
    CHECK(watch.update(120'000, false, -400, std::nullopt) == "current high: -400 mA, ? mAh");
    CHECK(watch.update(180'000, false, std::nullopt, 6990).empty());
    CHECK(watch.update(240'000, true, 500, 6991) == "current back: cable after 2 min, peak -400");
    CHECK(watch.update(300'000, true, -500, 6991).empty());
}

// The answer is aHerald's fixture, part by part (AH-367).
void the_diag_answer_matches_the_fixture()
{
    std::string lines;
    for (const std::string &record : diag_records(fixture_diag_input())) lines += make_frame(record);
    CHECK(lines == read_file("diag/reply.txt"));
}

// A day of rows at their widest goes in parts that each fit a line, all of one count, every row
// once and in order; nothing unknown is sent as a number.
// The system section carries the main task's stack when it is known (HUD-071, AH-371): the most
// used since the start and the size, in bytes, after psram_k.
void the_diag_answer_carries_the_stack()
{
    DiagInput input = fixture_diag_input();
    input.info.stack_used = 4344;
    input.info.stack_size = 16384;
    const std::vector<std::string> records = diag_records(input);
    CHECK(!records.empty() &&
          records.front().find("\"psram_k\":7616,\"stack_used\":4344,\"stack_size\":16384,") != std::string::npos);
}

void the_diag_answer_splits_a_day_into_parts()
{
    DiagInput input = fixture_diag_input();
    input.info.rssi.reset();
    input.info.poll_ms.reset();
    input.info.mv.reset();
    input.problems.assign(kStoredProblems, {4'294'967'295LL, std::string(kProblemChars, '"')});
    input.rows.clear();
    for (size_t i = 0; i < kPowerRows; ++i) {
        PowerRow row{};
        row.t = 4'000'000'000u + static_cast<uint32_t>(i);
        row.up_min = 65535; row.ma = -32768; row.mah = 65535; row.mv = 65535; row.wakes = 65535;
        row.flags = 255; row.pct = 255; row.still = 255; row.held = 255; row.full = 255;
        row.partial = 255; row.polls = 255; row.failed = 255; row.touch = 255; row.rssi = -128;
        input.rows.push_back(row);
    }
    const auto records = diag_records(input);
    CHECK(records.size() >= 2 && records.size() <= 32);
    std::vector<uint32_t> times;
    for (size_t i = 0; i < records.size(); ++i) {
        CHECK(records[i].size() <= kDiagRecordBytes);
        CHECK(make_frame(records[i]).size() <= 4096);
        cJSON *root = cJSON_Parse(records[i].c_str());
        CHECK(root != nullptr);
        if (root == nullptr) continue;
        const cJSON *diag = cJSON_GetObjectItemCaseSensitive(root, "diag");
        CHECK(cJSON_GetObjectItemCaseSensitive(diag, "id")->valueint == 5);
        CHECK(cJSON_GetObjectItemCaseSensitive(diag, "part")->valueint == static_cast<int>(i));
        CHECK(cJSON_GetObjectItemCaseSensitive(diag, "of")->valueint == static_cast<int>(records.size()));
        if (const cJSON *link = cJSON_GetObjectItemCaseSensitive(diag, "link")) {
            CHECK(cJSON_IsNull(cJSON_GetObjectItemCaseSensitive(link, "rssi")));
            CHECK(cJSON_IsNull(cJSON_GetObjectItemCaseSensitive(link, "poll_age_s")));
        }
        if (const cJSON *problems = cJSON_GetObjectItemCaseSensitive(diag, "problems")) {
            const cJSON *first = cJSON_GetArrayItem(problems, 0);
            CHECK(std::string(cJSON_GetArrayItem(first, 1)->valuestring) == std::string(kProblemChars, '"'));
        }
        const cJSON *row = nullptr;
        cJSON_ArrayForEach(row, cJSON_GetObjectItemCaseSensitive(diag, "power"))
        {
            CHECK(cJSON_GetArraySize(row) == 16);
            times.push_back(static_cast<uint32_t>(cJSON_GetArrayItem(row, 0)->valuedouble));
        }
        cJSON_Delete(root);
    }
    CHECK(times.size() == kPowerRows);
    for (size_t i = 0; i < times.size(); ++i) CHECK(times[i] == 4'000'000'000u + i);
}

// aHerald's request is read; a request needs a whole id and nothing else.
void the_diag_request_needs_an_id()
{
    const auto json = parse_frame(read_fixture("diag/request.txt"));
    CHECK(json.has_value());
    const Message m = parse_message(json.value_or(""));
    CHECK(m.kind == Kind::Diag && m.diag_id == 5);
    for (const char *bad : {"{\"diag\":{}}", "{\"diag\":{\"id\":0}}", "{\"diag\":{\"id\":\"5\"}}",
                            "{\"diag\":5}", "{\"diag\":{\"id\":5},\"hb\":1}", "{\"diag\":{\"id\":4294967296}}"}) {
        CHECK(parse_message(bad).kind == Kind::Invalid);
    }
}

// The debug log keeps the latest events with numbers that go on through restarts, pages from a
// number on, skips a damaged entry, and clears memory that does not hold it.
void the_debug_log_keeps_numbered_events_through_restarts()
{
    static EventHead head;
    static EventEntry entries[8];
    std::memset(&head, 0x77, sizeof head);
    std::memset(entries, 0x77, sizeof entries);
    {
        EventLog log(head, entries, 8);
        CHECK(log.page(0, 100).events.empty() && log.page(0, 100).next == 1);
        log.add(std::nullopt, 1'200, "start: power_on");
        log.add(int64_t{1'796'713'010}, 11'000, "wifi joined: -74 dBm after 3 s");
    }
    EventLog log(head, entries, 8);  // after a restart: kept, numbers go on
    log.add(int64_t{1'796'713'070}, 500, "poll: 204 in 120 ms");
    EventPage all = log.page(0, 100);
    CHECK(all.events.size() == 3 && all.first == 1 && all.next == 4 && !all.more);
    CHECK(all.events.size() == 3 && all.events[2].seq == 3 && all.events[2].t == 1'796'713'070 &&
          all.events[2].up_ms == 500 && all.events[2].boot == all.events[0].boot + 1);
    CHECK(all.events.size() == 3 && std::string(all.events[1].text) == "wifi joined: -74 dBm after 3 s");
    const EventPage some = log.page(2, 1);
    CHECK(some.events.size() == 1 && some.events[0].seq == 2 && some.next == 3 && some.more);
    for (int i = 0; i < 10; ++i) log.add(std::nullopt, 600 + i, "event " + std::to_string(i));
    const EventPage wrapped = log.page(0, 100);
    CHECK(wrapped.events.size() == 8 && wrapped.first == 6 && wrapped.next == 14);
    entries[3].text[0] ^= 1;
    CHECK(log.page(0, 100).events.size() == 7);
    log.add(std::nullopt, 700, "Сеть " + std::string(100, 'x'));
    const EventPage folded = log.page(14, 1);
    CHECK(folded.events.size() == 1 && std::strlen(folded.events[0].text) < kEventChars &&
          std::string(folded.events[0].text).rfind("Set", 0) == 0);
    head.capacity = 9;  // another build's log
    EventLog other(head, entries, 8);
    CHECK(other.page(0, 100).events.empty());
}

// A page is aHerald's fixture; a full page goes in parts that each fit a line.
void the_log_answer_matches_the_fixture_and_fits()
{
    EventPage page;
    page.first = 1;
    page.next = 4;
    const auto entry = [](uint32_t seq, uint32_t t, uint32_t up, const char *text) {
        EventEntry e{};
        e.seq = seq; e.t = t; e.up_ms = up; e.boot = 3;
        std::strncpy(e.text, text, kEventChars - 1);
        return e;
    };
    page.events = {entry(1, 1'796'713'000, 1'200, "start: power_on"),
                   entry(2, 1'796'713'010, 11'000, "wifi joined: -74 dBm after 3 s"),
                   entry(3, 1'796'713'070, 71'000, "poll: 204 in 120 ms")};
    std::vector<std::string> records = log_records(6, page);
    // The fixture splits after the second event; the device fills parts to their size.
    std::string lines;
    for (const std::string &record : records) lines += make_frame(record);
    const std::string fixture = read_file("log/reply.txt");
    CHECK(records.size() == 1);
    cJSON *mine = cJSON_Parse(records.empty() ? "" : records[0].c_str());
    std::vector<std::string> theirs;
    std::istringstream in(fixture);
    for (std::string line; std::getline(in, line);) theirs.push_back(*parse_frame(line));
    // Joined, the fixture's events are the same as ours.
    cJSON *events = cJSON_CreateArray();
    cJSON *head = nullptr;
    for (const std::string &part : theirs) {
        cJSON *root = cJSON_Parse(part.c_str());
        cJSON *log = cJSON_GetObjectItemCaseSensitive(root, "log");
        const cJSON *e = nullptr;
        cJSON_ArrayForEach(e, cJSON_GetObjectItemCaseSensitive(log, "events")) cJSON_AddItemToArray(events, cJSON_Duplicate(e, 1));
        if (head == nullptr) head = cJSON_Duplicate(log, 1);
        cJSON_Delete(root);
    }
    const cJSON *my_log = cJSON_GetObjectItemCaseSensitive(mine, "log");
    CHECK(cJSON_Compare(cJSON_GetObjectItemCaseSensitive(my_log, "events"), events, 1));
    for (const char *key : {"id", "first", "next", "more"})
        CHECK(cJSON_Compare(cJSON_GetObjectItemCaseSensitive(my_log, key), cJSON_GetObjectItemCaseSensitive(head, key), 1));
    cJSON_Delete(mine);
    cJSON_Delete(events);
    cJSON_Delete(head);
    // A full page of the longest events.
    EventPage full;
    full.first = 1;
    full.next = kLogPageEvents + 1;
    full.more = true;
    for (uint32_t i = 0; i < kLogPageEvents; ++i) {
        EventEntry e{};
        e.seq = 4'000'000'000u + i; e.t = 4'000'000'000u; e.up_ms = 4'000'000'000u; e.boot = 255;
        std::memset(e.text, '"', kEventChars - 1);
        full.events.push_back(e);
    }
    records = log_records(4'294'967'295u, full);
    CHECK(!records.empty() && records.size() <= kLogParts);
    size_t count = 0;
    for (size_t i = 0; i < records.size(); ++i) {
        CHECK(records[i].size() <= kDiagRecordBytes);
        cJSON *root = cJSON_Parse(records[i].c_str());
        CHECK(root != nullptr);
        const cJSON *log = cJSON_GetObjectItemCaseSensitive(root, "log");
        CHECK(cJSON_GetObjectItemCaseSensitive(log, "part")->valueint == static_cast<int>(i));
        count += static_cast<size_t>(cJSON_GetArraySize(cJSON_GetObjectItemCaseSensitive(log, "events")));
        cJSON_Delete(root);
    }
    CHECK(count == kLogPageEvents);
}

// aHerald's log request is read; it needs an id and a whole first number.
void the_log_request_needs_an_id_and_a_start()
{
    const auto json = parse_frame(read_fixture("log/request.txt"));
    const Message m = parse_message(json.value_or(""));
    CHECK(m.kind == Kind::Log && m.diag_id == 6 && m.log_from == 0);
    CHECK(parse_message("{\"log\":{\"id\":2,\"from\":4294967296}}").log_from == 4'294'967'296u);
    for (const char *bad : {"{\"log\":{\"id\":2}}", "{\"log\":{\"from\":1}}", "{\"log\":{\"id\":2,\"from\":-1}}",
                            "{\"log\":{\"id\":0,\"from\":1}}", "{\"log\":{\"id\":2,\"from\":1,\"x\":1}}"}) {
        CHECK(parse_message(bad).kind == Kind::Invalid);
    }
}

// A problem from an earlier boot whose time is not known says so; an empty log says NONE.
void the_log_page_marks_problems_of_an_earlier_boot()
{
    DebugInfo info;
    CHECK((debug_lines(info, 1, {}, std::nullopt, 0) == std::vector<std::string>{"LOG", "NONE"}));
    info.problems = {{9'500, "poll: HTTP 401", true}, {0, "wifi start: ESP_FAIL", false}};
    info.problems_total = 2;
    const auto lines = debug_lines(info, 1, {}, std::nullopt, 10'000);
    CHECK(lines.size() == 3 && lines[1] == "NOW poll: HTTP 401" && lines[2] == "EARLIER wifi start: ESP_FAIL");
}

// The debug pages' lines: the system page with the battery and the link under their headings
// (HUD-052; the links of HUD-048; unknown values as "--"), and the log of problems with their age,
// the newest first.
void the_debug_pages_list_the_system_the_link_and_the_problems()
{
    const std::string battery = std::string(1, kDebugHeading) + "BATTERY";
    const std::string link = std::string(1, kDebugHeading) + "LINK";
    DebugInfo info;
    info.reset = "PANIC";
    info.uptime_ms = 2 * 3600 * 1000 + 5 * 60 * 1000;
    info.heap_k = 191;
    info.heap_min_k = 150;
    info.psram_k = 7800;
    info.stack_used = 4344;
    info.stack_size = 16384;
    info.woke = "minute";
    info.full_refreshes = 12;
    info.partial_refreshes = 340;
    info.rssi = -55;
    info.poll_ms = 10'000'000 - 30'000;
    info.mv = 3950;
    info.ma = -25;
    info.percent = 78;
    info.external = true;
    info.charging = false;
    info.run = "LAST 2H24M -254MAH -105MA";
    const int64_t now = 10'000'000;
    const auto system = debug_lines(info, 0, {"LINK: WI-FI", "TOKEN: SET"}, 12'000, now);
    CHECK((system == std::vector<std::string>{"SYSTEM", "RESET: PANIC", "UP 2H05M", "HEAP 191K, MIN 150K",
                                             "PSRAM 7800K FREE", "STACK 4.2K OF 16K", "WOKE: MINUTE", "REFRESHES: 12 FULL, 340 PARTIAL",
                                             battery, "BATTERY: 78%, 3950 MV, -25 MA", "CHARGER: HELD BY ECO CHARGE",
                                             "LAST 2H24M -254MAH -105MA", link, "LINK: WI-FI", "TOKEN: SET",
                                             "WI-FI: -55 DBM", "DATA: 12S AGO", "POLL: 30S AGO"}));
    DebugInfo bare;
    const auto unknown = debug_lines(bare, 0, {"LINK: NONE", "TOKEN: NOT SET"}, std::nullopt, now);
    CHECK((std::vector<std::string>(unknown.begin() + 8, unknown.end()) ==
           std::vector<std::string>{battery, "BATTERY: --%, -- MV, -- MA", "CHARGER: ON BATTERY", link,
                                    "LINK: NONE", "TOKEN: NOT SET", "WI-FI: NOT JOINED", "DATA: NONE", "POLL: NONE"}));
    CHECK(unknown.size() > 5 && unknown[3] == "HEAP --K, MIN --K" && unknown[5] == "STACK --K OF --K");
    CHECK(debug_lines(bare, 1, {"LINK: USB"}, std::nullopt, now) ==
          (std::vector<std::string>{"LOG", "NONE"}));
    bare.problems = {{now - 90'000, "http: open ESP_FAIL"}, {now - 3 * 3600 * 1000, "INT unused"}};
    bare.problems_total = 2;
    CHECK(debug_lines(bare, 1, {"LINK: USB"}, std::nullopt, now) ==
          (std::vector<std::string>{"LOG", "1M AGO http: open ESP_FAIL", "3H AGO INT unused"}));
    bare.problems_total = 30;
    CHECK(debug_lines(bare, 0, {"LINK: USB"}, 0, now).back() != "DATA: NOW");
    CHECK(debug_lines(bare, 0, {"LINK: USB"}, 0, now).end()[-2] == "DATA: NOW");
    const auto many = debug_lines(bare, 1, {"LINK: USB"}, std::nullopt, now);
    CHECK(!many.empty() && many.front() == "LOG, LAST 2 OF 30");
    DebugInfo cable;
    cable.external = true;
    const auto charging = debug_lines(cable, 0, {"LINK: USB"}, std::nullopt, now);
    CHECK(charging.size() > 10 && charging[10] == "CHARGER: CHARGING");
}

// A debug page writes its lines inside the frame below the status bar, black and white, in both
// orientations (HUD-046).
void the_debug_page_writes_its_lines()
{
    for (Orientation orientation : {Orientation::Landscape, Orientation::Portrait}) {
        const int w = frame_width(orientation);
        const int h = frame_height(orientation);
        Device device;
        device.debug.reset = "POWER ON";
        device.debug.uptime_ms = 3'600'000;
        device.debug.heap_k = 191;
        device.debug.heap_min_k = 150;
        device.debug.psram_k = 7800;
        device.debug.woke = "button";
        device.debug.mv = 3950;
        device.debug.ma = -25;
        device.debug.percent = 78;
        device.debug.run = "NOW 2H10M -54MAH -25MA";
        for (int i = 0; i < 12; ++i)
            device.debug.problems.push_back({kNow - i * 60'000, "wifi: esp_wifi_connect ESP_ERR_WIFI_CONN"});
        device.debug.problems_total = 14;
        View view{Page::About};
        for (int page = 0; page < kDebugPages; ++page) {
            view.debug = page;
            Image image(w, h);
            render(image.canvas, with_data(), view, Transport::Usb, kNow, Power{}, device);
            image.save(std::string("debug-") + std::to_string(page) + "-" + std::to_string(w));
            CHECK(image.only_black_and_white());
            const auto bands = row_bands(image, kStatusBarHeight + 1, h);
            const size_t lines =
                debug_lines(device.debug, page, {"LINK: USB", "TOKEN: SET"}, std::nullopt, kNow).size();
            // Every line drawn (a long one wrapped standing tall), or as many problems as fit and at
            // least eight.
            const bool columns =
                debug_column_split(debug_lines(device.debug, page, {"LINK: USB", "TOKEN: SET"}, std::nullopt, kNow),
                                   Rect{0, kStatusBarHeight, w, h - kStatusBarHeight}) > 0;
            // Side by side, two columns share rows.
            CHECK(columns || bands.size() >= std::min<size_t>(lines, 9));
            CHECK(w < h || page == 1 || columns || bands.size() == lines);
            // The system page takes one screen in either orientation (HUD-052), in two columns
            // standing wide, both drawn.
            if (page == 0) {
                const auto all = debug_lines(device.debug, 0, {"LINK: USB", "TOKEN: SET"}, std::nullopt, kNow);
                CHECK(debug_screen_starts(all, Rect{0, kStatusBarHeight, w, h - kStatusBarHeight}).size() == 1);
                CHECK(image.black(0, kStatusBarHeight + 1, w / 2, h - kStatusBarHeight - 1) > 0);
                CHECK(w < h || image.black(w / 2, kStatusBarHeight + 1, w / 2, h - kStatusBarHeight - 1) > 0);
            }
            CHECK(image.black(0, h - 4, w, 4) == 0 && image.black(w - 4, kStatusBarHeight, 4, h - kStatusBarHeight) == 0);
        }
    }
}

// The About tile carries a mark at its top right while there is a problem (here no data yet), and
// none without one; the selected tile is another.
void the_about_tile_marks_a_problem()
{
    for (Orientation orientation : {Orientation::Landscape, Orientation::Portrait}) {
        const Rect area{0, 0, frame_width(orientation), frame_height(orientation)};
        const Rect tile = home_tile(area, kTileCount - 1);
        const Rect corner{tile.x + tile.w - 70, tile.y + 6, 60, 60};
        Device device;
        device.firmware.version = "0.2.0";
        Image problem(area.w, area.h);
        Image fine(area.w, area.h);
        render(problem.canvas, HudState{}, View{Page::Home}, Transport::Usb, kNow, Power{}, device);
        render(fine.canvas, with_data(), View{Page::Home}, Transport::Usb, kNow, Power{}, device);
        problem.save(std::string("home-about-problem-") + std::to_string(area.w));
        CHECK(problem.black(corner.x, corner.y, corner.w, corner.h) > 300);
        CHECK(fine.black(corner.x, corner.y, corner.w, corner.h) == 0);
        // The name and the version are on the tile either way.
        CHECK(fine.black(tile.x + 10, tile.y + tile.h / 2, tile.w - 30, tile.h / 2 - 10) > 200);
    }
}

// The About page writes its lines under the title, and the problem at the bottom when there is one.
void the_about_page_shows_its_lines_and_the_problem()
{
    for (Orientation orientation : {Orientation::Landscape, Orientation::Portrait}) {
        const int w = frame_width(orientation);
        const int h = frame_height(orientation);
        Device device;
        device.firmware.version = "0.2.0";
        device.firmware.date = "2026-12-04 09:32";
        device.firmware.app_size = 1252640;
        device.firmware.app_partition = 1536000;
        device.firmware.nvs_used = 37;
        device.firmware.nvs_total = 630;
        Image fine(w, h);
        Image problem(w, h);
        render(fine.canvas, with_data(), View{Page::About}, Transport::Usb, kNow, Power{}, device);
        render(problem.canvas, HudState{}, View{Page::About}, Transport::Usb, kNow, Power{}, device);
        fine.save(std::string("about-") + std::to_string(w));
        problem.save(std::string("about-problem-") + std::to_string(w));
        CHECK(fine.only_black_and_white());
        // The title, five lines about the firmware and the hint at what OK steps to (HUD-046).
        const auto bands = row_bands(fine, kStatusBarHeight + 1, h);
        CHECK(bands.size() == 7U);
        // The problem boxed at the bottom, which is empty without one.
        CHECK(fine.black(0, h - 56, w, 56) == 0);
        CHECK(problem.black(0, h - 56, w, 56) > 300);
    }
}

// --- weather (HUD-014) ------------------------------------------------------------------------

WeatherState warsaw_weather()
{
    WeatherState state;
    state.city = City{"WARSAW", "MAZOVIA", "PL", 52.22977, 21.01178};
    state.weather = parse_weather(read_fixture("weather/forecast-warsaw-full.json"));
    state.fetched_ms = 0;
    state.indoor = Indoor{22.36, 41.2};
    return state;
}

// Open-Meteo's forecast reply (a real one for Warsaw) is read field by field.
void the_forecast_reply_is_read_field_by_field()
{
    const auto weather = parse_weather(read_fixture("weather/forecast-warsaw.json"));
    CHECK(weather.has_value());
    if (!weather) return;
    CHECK(weather->temperature == 0.6 && weather->humidity == 99 && weather->code == 3);
    CHECK(weather->wind == 11.2);
    CHECK(weather->days.size() == 4);
    if (weather->days.size() != 4) return;
    CHECK(weather->days[0].date == "2026-12-03" && weather->days[0].code == 51);
    CHECK(weather->days[0].high == 1.8 && weather->days[0].low == -4.7);
    CHECK(weather->days[3].date == "2026-12-06" && weather->days[3].code == 51);
    CHECK(weather->days[3].high == 0.4 && weather->days[3].low == -1.1);
}

// The reply with what the now view shows (HUD-077; a real one for Warsaw) is read field by field;
// the older reply without those fields leaves them unknown.
void the_full_forecast_reply_is_read_field_by_field()
{
    const auto weather = parse_weather(read_fixture("weather/forecast-warsaw-full.json"));
    CHECK(weather.has_value());
    if (!weather) return;
    CHECK(weather->pressure == 1003.7 && weather->visibility == 50000);
    CHECK(weather->days.size() == 7);
    if (weather->days.size() != 7) return;
    const WeatherDay &today = weather->days[0];
    CHECK(today.feels_high && *today.feels_high == -0.4);
    CHECK(today.sunrise == "07:33" && today.sunset == "15:23" && today.daylight == 28160);
    CHECK(today.uv == 0.25 && today.precipitation == 3.0 && today.snowfall == 0 && today.chance == 100);
    CHECK(weather->days[2].snowfall == 0.91 && weather->days[2].chance == 70);

    const auto older = parse_weather(read_fixture("weather/forecast-warsaw.json"));
    CHECK(older && older->pressure == -1 && older->visibility == -1);
    if (!older || older->days.empty()) return;
    const WeatherDay &day = older->days[0];
    CHECK(!day.feels_high && day.sunrise.empty() && day.sunset.empty() && day.daylight == -1);
    CHECK(day.uv == -1 && day.precipitation == -1 && day.snowfall == -1 && day.chance == -1);
}

// A day's precipitation is a drop for rain, a flake for snow, both for a mix, with the sum and the
// chance; a dry day or an unknown sum says nothing (HUD-077).
void precipitation_says_its_kind_sum_and_chance()
{
    const auto day = [](double sum, double snow, int chance) {
        WeatherDay d;
        d.precipitation = sum;
        d.snowfall = snow;
        d.chance = chance;
        return d;
    };
    CHECK(precipitation_text(day(3.0, 0, 100)) == std::string(1, kDrop) + " 3MM 100%");
    CHECK((precipitation_text(day(1.98, 0.91, 70)) == std::string{kDrop, kFlake} + " 2MM 70%"));
    CHECK(precipitation_text(day(0.7, 1.0, 40)) == std::string(1, kFlake) + " 0.7MM 40%");
    CHECK(precipitation_text(day(10.1, 0, -1)) == std::string(1, kDrop) + " 10MM");
    CHECK(precipitation_text(day(2.0, -1, 55)) == std::string(1, kDrop) + " 2MM 55%");
    CHECK(precipitation_text(day(0.04, 0, 20)).empty());
    CHECK(precipitation_text(day(-1, -1, 90)).empty());
}

// The forecast view has a row per day: its name, symbol, word, high and low, and precipitation,
// none on a dry day (HUD-078).
void the_forecast_table_has_a_row_per_day()
{
    const auto weather = parse_weather(read_fixture("weather/forecast-warsaw-full.json"));
    CHECK(weather.has_value());
    if (!weather) return;
    const auto rows = forecast_rows(*weather);
    CHECK(rows.size() == 7);
    if (rows.size() != 7) return;
    const std::string deg(1, kDegree);
    CHECK(rows[0].day == "TODAY" && rows[0].code == 53 && rows[0].word == "DRIZZLE");
    CHECK(rows[0].range == "3" + deg + "/-1" + deg && rows[0].rain == std::string(1, kDrop) + " 3MM 100%");
    CHECK(rows[1].day == "FRI" && rows[1].word == "LIGHT SNOW");
    CHECK((rows[2].rain == std::string{kDrop, kFlake} + " 2MM 70%"));
    CHECK(rows[3].day == "SUN" && rows[3].range == "-1" + deg + "/-5" + deg && rows[3].rain.empty());
    CHECK(rows[6].day == "WED" && rows[6].word == "LIGHT DRIZZLE");
}

// The table keeps its larger size and leaves the words out before it gets smaller (HUD-078).
void the_forecast_table_leaves_the_words_out_before_shrinking()
{
    std::vector<ForecastRow> rows(2);
    rows[0] = ForecastRow{"TODAY", 3, "LIGHT DRIZZLE", "-1/-5", "x 10MM 100%"};  // 5, 13, 5, 11
    rows[1] = ForecastRow{"FRI", 0, "CLEAR", "2/1", ""};
    // With words: 5 + 3 + 13 + 5 + 11 characters and 4 between = 41; without: 27.
    const int at3 = (kFontWidth + kFontSpacing) * 3;
    const int at2 = (kFontWidth + kFontSpacing) * 2;
    const auto fits = [&](int width, int scale, bool words) {
        const ForecastFit fit = forecast_fit(rows, width);
        return fit.scale == scale && fit.words == words;
    };
    CHECK(fits(41 * at3, 3, true));
    CHECK(fits(41 * at3 - 1, 3, false));
    CHECK(fits(27 * at3, 3, false));
    CHECK(fits(27 * at3 - 1, 2, false));
    CHECK(fits(27 * at2, 2, false));
    CHECK(fits(27 * at2 - 1, 1, false));
    // A column empty in every row takes no room.
    rows[0].rain.clear();
    CHECK(fits(29 * at3, 3, true));
}

// A line too wide breaks between its parts, as many on a row as fit; a part wider than a row
// keeps a row to itself (HUD-077).
void a_line_breaks_between_its_parts()
{
    using Rows = std::vector<std::string>;
    CHECK((break_line("AB  CD  EF", "  ", 10) == Rows{"AB  CD  EF"}));
    CHECK((break_line("AB  CD  EF", "  ", 6) == Rows{"AB  CD", "EF"}));
    CHECK((break_line("AB  CD  EF", "  ", 3) == Rows{"AB", "CD", "EF"}));
    CHECK((break_line("ABCDEFGH  IJ  KL", "  ", 6) == Rows{"ABCDEFGH", "IJ  KL"}));
    CHECK((break_line("WARSAW, DRIZZLE, X 3MM", ", ", 16) == Rows{"WARSAW, DRIZZLE", "X 3MM"}));
    CHECK(break_line("", "  ", 6).empty());
}

// A line with groups is one row where it fits, else it breaks between groups first, a group too
// long for a row between its parts (the owner, 2026-12-10, HUD-077).
void a_line_breaks_between_its_groups_first()
{
    using Rows = std::vector<std::string>;
    CHECK((break_line("A  B   C  D", "  ", 10) == Rows{"A  B  C  D"}));
    CHECK((break_line("AB  CD   EF  GH", "  ", 8) == Rows{"AB  CD", "EF  GH"}));
    CHECK((break_line("AB  CD   EF   GH", "  ", 10) == Rows{"AB  CD  EF", "GH"}));
    CHECK((break_line("AB  CD  EF   G", "  ", 6) == Rows{"AB  CD", "EF", "G"}));
}

// A forecast reply that is an error, too large, not JSON or without the current temperature and
// code is refused; one with unequal daily arrays is cut to the shortest, one without them has no
// days.
void a_bad_forecast_reply_is_refused_and_a_partial_one_cut()
{
    CHECK(!parse_weather(read_fixture("weather/error.json")));
    CHECK(!parse_weather("not json"));
    std::string padded = read_fixture("weather/forecast-warsaw.json");
    padded.insert(padded.size() - 1, std::string(kMaxWeatherReply, ' '));
    CHECK(!parse_weather(padded));
    CHECK(!parse_weather(R"({"current":{"weather_code":3}})"));
    CHECK(!parse_weather(R"({"current":{"temperature_2m":6.4}})"));
    const auto partial = parse_weather(
        R"({"current":{"temperature_2m":-3.5,"weather_code":71},)"
        R"("daily":{"time":["2026-12-03","2026-12-04"],"weather_code":[71],)"
        R"("temperature_2m_max":[1,2],"temperature_2m_min":[-4,-5]}})");
    CHECK(partial && partial->temperature == -3.5 && partial->humidity == -1 && partial->wind == -1);
    CHECK(partial && partial->days.size() == 1);
    const auto bare = parse_weather(R"({"current":{"temperature_2m":1,"weather_code":0}})");
    CHECK(bare && bare->days.empty());
}

// The city search reply lists the cities in ASCII upper case with region, country and
// coordinates; nothing found is an empty list, an error or too large a reply is refused.
void the_city_search_reply_lists_the_cities()
{
    const auto cities = parse_cities(read_fixture("weather/search-wars.json"));
    CHECK(cities && cities->size() == 5);
    if (!cities || cities->size() != 5) return;
    const City &first = (*cities)[0];
    CHECK(first.name == "WARSAW" && first.region == "MAZOVIA" && first.country == "PL");
    CHECK(first.latitude == 52.22977 && first.longitude == 21.01178);
    CHECK((*cities)[1].region == "INDIANA" && (*cities)[1].country == "US");
    const auto none = parse_cities(read_fixture("weather/search-none.json"));
    CHECK(none && none->empty());
    CHECK(!parse_cities(read_fixture("weather/error.json")));
    CHECK(!parse_cities("[1,2"));
    std::string padded = read_fixture("weather/search-wars.json");
    padded.insert(padded.size() - 1, std::string(kMaxWeatherReply, ' '));
    CHECK(!parse_cities(padded));
    const auto partial = parse_cities(R"({"results":[{"name":"X"},{"name":"Krak\u00f3w","latitude":1,"longitude":2}]})");
    CHECK(partial && partial->size() == 1 && (*partial)[0].name == "KRAKOW");
}

// The requests ask for what the page shows, with the typed name encoded.
void the_requests_ask_for_what_the_page_shows()
{
    CHECK(search_url("NEW YORK") ==
          "http://geocoding-api.open-meteo.com/v1/search?name=NEW%20YORK&count=5&language=en&format=json");
    CHECK(search_url("A&B=C") ==
          "http://geocoding-api.open-meteo.com/v1/search?name=A%26B%3DC&count=5&language=en&format=json");
    CHECK(forecast_url(City{"WARSAW", "", "PL", 52.22977, 21.01178}) ==
          "http://api.open-meteo.com/v1/forecast?latitude=52.2298&longitude=21.0118"
          "&current=temperature_2m,relative_humidity_2m,weather_code,wind_speed_10m,pressure_msl,visibility"
          "&daily=weather_code,temperature_2m_max,temperature_2m_min,apparent_temperature_max,sunrise,sunset,"
          "daylight_duration,uv_index_max,precipitation_sum,snowfall_sum,precipitation_probability_max"
          "&forecast_days=7&timezone=auto");
    CHECK(forecast_url(City{"LIMA", "", "PE", -12.04318, -77.02824}).find("latitude=-12.0432&longitude=-77.0282") !=
          std::string::npos);
}

// The air quality request asks for the current European AQI at the city; its reply gives the
// number, an error, a reply without it or too large a one gives none (HUD-079).
void the_air_quality_is_asked_for_and_read()
{
    CHECK(air_quality_url(City{"WARSAW", "", "PL", 52.22977, 21.01178}) ==
          "http://air-quality-api.open-meteo.com/v1/air-quality?latitude=52.2298&longitude=21.0118"
          "&current=european_aqi&timezone=auto");
    CHECK(parse_air_quality(read_fixture("weather/air-warsaw.json")) == std::optional<int>(45));
    CHECK(!parse_air_quality(read_fixture("weather/error.json")));
    CHECK(!parse_air_quality(R"({"current":{"european_aqi":null}})"));
    CHECK(!parse_air_quality("not json"));
    std::string padded = read_fixture("weather/air-warsaw.json");
    padded.insert(padded.size() - 1, std::string(kMaxWeatherReply, ' '));
    CHECK(!parse_air_quality(padded));
}

// Today's air quality shows after a leaf: last on the now view's pressure line, before the room on
// the forecast view and in the Dashboard's block (HUD-079).
void the_air_quality_shows_with_today()
{
    WeatherState warsaw = warsaw_weather();
    warsaw.weather->air = 45;
    const std::string deg(1, kDegree);
    const std::string leaf = std::string(1, kLeaf) + " 45";
    const std::string room = std::string(1, kHouse) + " 22.4" + deg + "C 41%";
    const auto now = weather_lines(warsaw, true, 1000, 0);
    CHECK(now.size() > 3 && now[3] == kPressure + std::string(" 1004 HPA  ") + kEye + " 50 KM   " + kUv + " 0  " + leaf);
    const auto days = weather_lines(warsaw, true, 1000, 1);
    CHECK(days.size() > 2 && days[days.size() - 2] == leaf + "  " + room);
    const auto block = weather_block_lines(warsaw, true, 1000);
    CHECK(!block.empty() && block.back() == leaf + "  " + room);
}

// Every code Open-Meteo lists has a word; others are "?".
void every_listed_weather_code_has_a_word()
{
    for (int code : {0, 1, 2, 3, 45, 48, 51, 53, 55, 56, 57, 61, 63, 65, 66, 67, 71, 73, 75, 77, 80,
                     81, 82, 85, 86, 95, 96, 97, 99}) {
        const std::string word = weather_word(code);
        CHECK(!word.empty() && word != "?" && word.size() <= 16);
    }
    CHECK(weather_word(3) == "OVERCAST");
    CHECK(weather_word(61) == "LIGHT RAIN");
    CHECK(weather_word(4) == "?" && weather_word(-1) == "?");
}

// The forecast is asked for at once for a new city, then every 30 minutes; after a failure in
// 1 minute, doubling to an hour; never without a city.
void the_forecast_is_asked_for_on_a_schedule()
{
    constexpr int64_t kMinute = 60 * 1000;
    WeatherPoll poll;
    CHECK(!poll.due(false, 0));
    CHECK(poll.due(true, 0));
    poll.on_success(0);
    CHECK(!poll.due(true, 30 * kMinute - 1) && poll.due(true, 30 * kMinute));
    CHECK(!poll.due(false, 30 * kMinute));
    int64_t t = 30 * kMinute;
    const int64_t waits[] = {1, 2, 4, 8, 16, 32, 60, 60};
    for (int64_t wait : waits) {
        poll.on_failure(t);
        CHECK(!poll.due(true, t + wait * kMinute - 1) && poll.due(true, t + wait * kMinute));
        t += wait * kMinute;
    }
    poll.on_success(t);
    poll.on_failure(t + 30 * kMinute);
    CHECK(poll.due(true, t + 31 * kMinute));
    poll.on_success(t);
    poll.on_city_changed();
    CHECK(poll.due(true, t + 1));
}

// A swipe down asks for the forecast at once, unless one came within the last minute (HUD-056).
void a_refresh_asks_for_the_forecast()
{
    constexpr int64_t kMinute = 60 * 1000;
    WeatherPoll poll;
    poll.on_success(0);
    poll.on_refresh(kMinute - 1);
    CHECK(!poll.due(true, kMinute - 1));
    poll.on_refresh(kMinute);
    CHECK(poll.due(true, kMinute));
    CHECK(!poll.due(false, kMinute));
    poll.on_failure(kMinute);
    poll.on_failure(2 * kMinute);
    poll.on_refresh(3 * kMinute);
    CHECK(poll.due(true, 3 * kMinute));
}

// The now view writes the city with the word and today's precipitation, the temperature, the range
// with what the day feels like and the wind, the pressure and visibility apart from the UV index,
// sunrise, sunset and the day's length ("7:49") apart from the room, each part after its symbol
// (HUD-077); the second view one line per
// day; without a city or Wi-Fi it says what to do. A reply without the newer fields leaves their
// parts out.
void the_weather_page_says_what_it_knows()
{
    using Lines = std::vector<std::string>;
    const WeatherState warsaw = warsaw_weather();
    const std::string deg(1, kDegree);
    const std::string dot(1, kBullet);
    const std::string room = std::string(1, kHouse) + " 22.4" + deg + "C 41%";
    CHECK((weather_lines(warsaw, true, 1000, 0) ==
           Lines{"WARSAW, OVERCAST, " + std::string(1, kDrop) + " 3MM 100%", "1" + deg + "C",
                 kSun + std::string(" 3") + deg + " (0" + deg + ") " + dot + " " + kMoon + " -1" + deg + "  " + kWind +
                     " 12 KM/H",
                 kPressure + std::string(" 1004 HPA  ") + kEye + " 50 KM   " + kUv + " 0",
                 kSunrise + std::string(" 07:33  ") + kSunset + " 15:23  " + kDaylight + " 7:49   " + room,
                 "OPEN-METEO.COM"}));
    CHECK((weather_lines(warsaw, true, 1000, 1) ==
           Lines{"WARSAW", "TODAY DRIZZLE 3" + deg + "/-1" + deg, "FRI LIGHT SNOW 4" + deg + "/0" + deg,
                 "SAT SNOW 2" + deg + "/-1" + deg, "SUN OVERCAST -1" + deg + "/-5" + deg,
                 "MON OVERCAST 0" + deg + "/-5" + deg, "TUE LIGHT SNOW 5" + deg + "/-2" + deg,
                 "WED LIGHT DRIZZLE 7" + deg + "/3" + deg, room, "OPEN-METEO.COM"}));
    const int64_t old = kWeatherOldAfterMs + 60 * 1000;
    const Lines aged = weather_lines(warsaw, true, old, 0);
    CHECK(aged.size() == 7 && aged[5] == "UPDATED 3h01m AGO" && aged[6] == "OPEN-METEO.COM");

    WeatherState older = warsaw;
    older.weather = parse_weather(read_fixture("weather/forecast-warsaw.json"));
    CHECK((weather_lines(older, true, 1000, 0) ==
           Lines{"WARSAW, OVERCAST", "1" + deg + "C",
                 kSun + std::string(" 2") + deg + " " + dot + " " + kMoon + " -5" + deg + "  " + kWind + " 11 KM/H",
                 room, "OPEN-METEO.COM"}));

    WeatherState none;
    none.indoor = Indoor{19.04, 55.6};
    const std::string cool = std::string(1, kHouse) + " 19.0" + deg + "C 56%";
    CHECK((weather_lines(none, true, 0, 0) == Lines{"CHOOSE A CITY IN SETTINGS", cool}));
    CHECK((weather_lines(none, false, 0, 0) == Lines{"NO WI-FI: RUN AHERALD --HUD-PROVISION", cool}));
    CHECK((weather_lines(WeatherState{}, true, 0, 0) == Lines{"CHOOSE A CITY IN SETTINGS"}));

    WeatherState waiting;
    waiting.city = warsaw.city;
    CHECK((weather_lines(waiting, true, 0, 0) == Lines{"WARSAW", "NO FORECAST YET"}));
    waiting.problem = "HTTP 503";
    CHECK((weather_lines(waiting, true, 0, 0) == Lines{"WARSAW", "FORECAST FAILED: HTTP 503"}));
    CHECK(format_temperature(-0.4) == "0" + deg + "C" && format_temperature(-0.6) == "-1" + deg + "C" &&
          format_temperature(6.5) == "7" + deg + "C");
}

// The Dashboard's block keeps fewer parts than the page: the word with today's precipitation, the
// range without what it feels like and the wind, the room, the age when old; nothing without a
// forecast (HUD-077).
void the_dashboard_weather_block_keeps_fewer_parts()
{
    using Lines = std::vector<std::string>;
    const WeatherState warsaw = warsaw_weather();
    const std::string deg(1, kDegree);
    const std::string room = std::string(1, kHouse) + " 22.4" + deg + "C 41%";
    const std::string range = kSun + std::string(" 3") + deg + " " + kBullet + " " + kMoon + " -1" + deg;
    CHECK((weather_block_lines(warsaw, true, 1000) ==
           Lines{"1" + deg + "C", "OVERCAST, " + std::string(1, kDrop) + " 3MM 100%",
                 range + "  " + kWind + " 12 KM/H", room}));
    const Lines aged = weather_block_lines(warsaw, true, kWeatherOldAfterMs + 60 * 1000);
    CHECK(aged.size() == 5 && aged[4] == "UPDATED 3h01m AGO");
    WeatherState none;
    none.indoor = warsaw.indoor;
    CHECK(weather_block_lines(none, true, 1000).empty());
    CHECK(weather_block_lines(warsaw, false, 1000).empty());
}

// Each of the Weather page's symbols draws inside its cell at the page's sizes, and no two look
// alike (HUD-077).
void the_weather_symbols_draw_inside_their_cells_and_differ()
{
    const char symbols[] = {kWind, kPressure, kEye, kUv, kHouse, kSunrise, kSunset, kDaylight, kDrop, kFlake,
                            kLeaf, kSun, kMoon};
    for (const int scale : {2, 3, 4}) {
        const int cell = (kFontWidth + kFontSpacing) * scale;
        std::vector<std::vector<uint8_t>> seen;
        for (const char c : symbols) {
            // A margin of a cell round it: nothing may land there.
            Image image(cell * 3, kFontHeight * scale * 3);
            image.canvas.clear(GrayLevel::White);
            text(image.canvas, cell, kFontHeight * scale, std::string(1, c), scale);
            if (scale == 4) image.save(std::string("glyph-weather-") + std::to_string(static_cast<int>(c)));
            const int all = image.black(0, 0, image.w, image.h);
            CHECK(all >= scale * scale * 4);
            CHECK(image.black(cell, kFontHeight * scale, cell, kFontHeight * scale) == all);
            for (const auto &other : seen) CHECK(other != image.buffer);
            seen.push_back(image.buffer);
        }
    }
}

// Columns of `image` with ink between rows `y` and `y + h`, as runs [first, last].
std::vector<std::pair<int, int>> ink_runs(const Image &image, int y, int h)
{
    std::vector<std::pair<int, int>> runs;
    for (int x = 0; x < image.w; ++x) {
        if (image.black(x, y, 1, h) == 0) continue;
        if (!runs.empty() && runs.back().second == x - 1) runs.back().second = x;
        else runs.emplace_back(x, x);
    }
    return runs;
}

// The degree sign is a small ring at the top of the line, the bullet a dot in its middle, and the
// sun and moon stand for the day's high and the night's low; none is the '?' the font draws for
// what it lacks, and ascii_fold never lets any in from outside (HUD-017).
void the_degree_sign_and_bullet_have_glyphs()
{
    Image degree(12, 7);
    degree.canvas.clear(GrayLevel::White);
    text(degree.canvas, 0, 0, std::string(1, kDegree), 1);
    CHECK(degree.black(0, 4, 12, 3) == 0);  // nothing in the lower rows, where '?' has its dot
    CHECK(degree.black(0, 0, 6, 4) >= 8);   // a ring in the upper ones
    CHECK(degree.pixel(1, 1) == 3 || degree.pixel(2, 1) == 3);  // hollow
    Image bullet(12, 7);
    bullet.canvas.clear(GrayLevel::White);
    text(bullet.canvas, 0, 0, std::string(1, kBullet), 1);
    CHECK(bullet.black(0, 0, 6, 2) == 0 && bullet.black(0, 5, 6, 2) == 0);
    CHECK(bullet.black(1, 2, 3, 3) == 9);
    // The sun (the day's high) a disc with rays, the moon (the night's low) a crescent open to the
    // right; neither comes in from outside either.
    // At scale 4 a cell is 24 x 28 pixels, its middle at (12, 14).
    Image sun(24, 28);
    sun.canvas.clear(GrayLevel::White);
    text(sun.canvas, 0, 0, std::string(1, kSun), 4);
    sun.save("glyph-sun");
    CHECK(sun.black(10, 12, 4, 4) == 16);                       // the disc
    CHECK(sun.pixel(18, 11) == 3 && sun.pixel(6, 17) == 3);     // a gap between disc and rays
    CHECK(sun.pixel(22, 14) == 0 && sun.pixel(12, 2) == 0 && sun.pixel(19, 21) == 0);  // rays
    Image moon(24, 28);
    moon.canvas.clear(GrayLevel::White);
    text(moon.canvas, 0, 0, std::string(1, kMoon), 4);
    moon.save("glyph-moon");
    CHECK(moon.pixel(2, 14) == 0 && moon.pixel(14, 24) == 0);  // the crescent's back and lower tip
    CHECK(moon.pixel(12, 14) == 3 && moon.pixel(20, 14) == 3);  // open to the right
    CHECK(sun.buffer != moon.buffer);
    CHECK(ascii_fold(std::string("A\x7f\x1f\x1e\x1d\xc2\xb0" "B"), 10) == "A?B");
}

// The large temperature is drawn like the Clock's time, its characters spaced by their ink: no
// part stands more than a scale from the next ("-1°C" without the 5x7 minus's gap), and the C is a
// curve with many left edges (HUD-017).
void the_large_temperature_is_drawn_like_the_clock()
{
    const int scale = 14;
    for (const char *number : {"-1", "-12", "7"}) {
        const std::string value = std::string(number) + kDegree + "C";
        const int height = kFontHeight * scale;
        Image image(600, height + 20);
        image.canvas.clear(GrayLevel::White);
        big_temperature(image.canvas, 10, 10, value, scale);
        const auto runs = ink_runs(image, 0, image.h);
        CHECK(runs.size() >= 3);
        for (size_t i = 1; i < runs.size(); ++i) CHECK(runs[i].first - runs[i - 1].second - 1 <= scale);
        CHECK(runs.back().second - 10 < big_temperature_width(value, scale) + 1);
        const auto c = runs.back();
        CHECK(left_edges(image, Rect{c.first, 0, c.second - c.first + 1, image.h}) >= 12);
        CHECK(image.black(0, 0, image.w, 10) == 0 && image.black(0, height + 10, image.w, 10) == 0);
    }
}

// The large temperature keeps its ring next to the number and its C, without a gap (HUD-017).
void the_large_temperature_keeps_its_ring_close()
{
    const int scale = 10;
    for (const char *value : {"1", "-5", "20"}) {
        Image image(400, kFontHeight * scale);
        image.canvas.clear(GrayLevel::White);
        big_temperature(image.canvas, 0, 0, std::string(value) + kDegree + "C", scale);
        const auto runs = ink_runs(image, 0, 3 * scale);  // the ring is in the upper rows
        CHECK(runs.size() >= 3);
        if (runs.size() < 3) continue;
        // The run before the ring is the number's last digit; the ring follows within a scale.
        const auto ring = runs[runs.size() - 2];
        const auto digit = runs[runs.size() - 3];
        CHECK(ring.first - digit.second - 1 <= scale);
        CHECK(runs.back().first - ring.second - 1 <= scale);
    }
}

// The Weather page draws in both views and orientations, needs no data from aHerald, and differs
// without a city.
void the_weather_page_draws_in_both_views()
{
    CHECK(view_count(Page::Weather) == 2);
    CHECK(screen_for(HudState{}, View{Page::Weather}) == Screen::Weather);
    for (Orientation orientation : {Orientation::Landscape, Orientation::Portrait}) {
        const int w = frame_width(orientation);
        const int h = frame_height(orientation);
        Device first;
        first.provisioned = true;
        first.weather = warsaw_weather();
        Device second = first;
        second.prefs = change_both(second.prefs, Page::Weather);
        Device empty;
        empty.provisioned = true;
        Image a(w, h);
        Image b(w, h);
        Image c(w, h);
        render(a.canvas, HudState{}, View{Page::Weather}, Transport::None, 1000, Power{}, first);
        render(b.canvas, HudState{}, View{Page::Weather}, Transport::None, 1000, Power{}, second);
        render(c.canvas, HudState{}, View{Page::Weather}, Transport::None, 1000, Power{}, empty);
        a.save(std::string("weather-") + std::to_string(w));
        b.save(std::string("weather-days-") + std::to_string(w));
        c.save(std::string("weather-none-") + std::to_string(w));
        CHECK(a.only_black_and_white() && b.only_black_and_white() && c.only_black_and_white());
        CHECK(a.buffer != b.buffer && a.buffer != c.buffer);
        CHECK(a.black(0, kStatusBarHeight, w, h - kStatusBarHeight) > 2000);
    }
}

// Heights of the bands of rows with ink between `top` and `bottom`, in the leftmost `width` columns.
std::vector<int> ink_bands(const Image &image, int top, int bottom, int width = -1)
{
    if (width < 0) width = image.w;
    std::vector<int> bands;
    bool in = false;
    for (int y = top; y < bottom; ++y) {
        const bool ink = image.black(0, y, width, 1) > 0;
        if (ink && !in) bands.push_back(0);
        if (ink) ++bands.back();
        in = ink;
    }
    return bands;
}

// The days of the forecast view share one size: a line too long for the width makes them all
// smaller, not only itself (HUD-017, HUD-078).
void the_forecast_days_share_one_size()
{
    for (Orientation orientation : {Orientation::Landscape, Orientation::Portrait}) {
        const int w = frame_width(orientation);
        const int h = frame_height(orientation);
        Device device;
        device.provisioned = true;
        device.weather = warsaw_weather();
        device.weather.indoor.reset();
        device.prefs = change_both(device.prefs, Page::Weather);
        Image image(w, h);
        render(image.canvas, HudState{}, View{Page::Weather}, Transport::None, 1000, Power{}, device);
        image.save(std::string("weather-days-size-") + std::to_string(w));
        // Below the city (scale 4) and above the source line, in the left quarter where the days'
        // names are (the symbols beside them differ in height): a band per day.
        const std::vector<int> bands = ink_bands(image, kStatusBarHeight + 2 * kMargin + kFontHeight * 4 + 1,
                                                 h - kFontHeight * 2 - kMargin - 1, w / 4);
        CHECK(bands.size() == device.weather.weather->days.size());
        for (const int band : bands) CHECK(band == bands.front());
    }
}

// The Dashboard's weather block shows the symbol and temperature without the city, and the day's
// range, the wind and the room under the word, all at the small text size and inside the block, in
// either orientation; the range (sun and moon) on one line, and the room half a line apart (HUD-017).
void the_dashboard_weather_block_shows_the_day()
{
    for (Orientation orientation : {Orientation::Landscape, Orientation::Portrait}) {
        const int w = frame_width(orientation);
        const int h = frame_height(orientation);
        Device device;
        device.provisioned = true;
        device.weather = warsaw_weather();
        Image image(w, h);
        render(image.canvas, with_data(), View{Page::Dashboard}, Transport::Usb, kNow, Power{}, device);
        image.save(std::string("dashboard-weather-") + std::to_string(w));
        const Rect block = dashboard_layout(Rect{0, 0, w, h}).weather;
        std::vector<std::pair<int, int>> bands;
        for (int y = block.y; y < block.y + block.h; ++y) {
            if (image.black(block.x + 4, y, block.w - 8, 1) == 0) continue;
            if (!bands.empty() && bands.back().second == y - 1) bands.back().second = y;
            else bands.emplace_back(y, y);
        }
        // No city (the Weather page has it): the symbol and temperature, at least 40 px tall, then
        // the word and precipitation, the range and the wind (each on one line where it fits,
        // HUD-057, HUD-077), and the room set a little apart.
        CHECK(bands.size() >= 4 && bands.size() <= 6);
        if (bands.size() < 4) continue;
        CHECK(bands[0].second - bands[0].first + 1 >= 40);
        for (size_t i = 1; i < bands.size(); ++i) CHECK(bands[i].second - bands[i].first + 1 >= kFontHeight * 2 - 1);
        const size_t room = bands.size() - 1;
        const int line_gap = bands[2].first - bands[1].second;
        CHECK(bands[room].first - bands[room - 1].second >= line_gap + kFontHeight * 2 / 2);
        CHECK(bands.back().second < block.y + block.h - 4);
    }
}

// --- the city picker (HUD-014) ----------------------------------------------------------------

// Opens Settings, selects CITY and presses OK.
void open_city_picker(Nav &nav, const HudState &state)
{
    open_from_home(nav, state, Page::Settings);
    for (int i = 0; i < kCityItem; ++i) nav.press(Button::Down, state, kSettingItems);
    nav.press(Button::Ok, state, kSettingItems);
}

// The index of the picker's key that types `c`, of the first key of `kind`, or of CLEAR.
int city_entry(Nav &nav, const HudState &state, KeyKind kind, char c = 0, bool clear = false)
{
    const Keyboard kb = nav.view(state).keyboard;
    if (clear) return clear_index(kb);
    if (kind == KeyKind::Char && c == 0) return back_index(kb);
    const std::vector<Key> keys = keyboard_keys(kb);
    for (size_t i = 0; i < keys.size(); ++i) {
        if (keys[i].kind == kind && (kind != KeyKind::Char || keys[i].c == c)) return static_cast<int>(i);
    }
    return -1;
}

// Moves the picker's cursor to `entry` with DOWN and presses OK.
Action press_entry(Nav &nav, const HudState &state, int entry)
{
    CHECK(entry >= 0);
    for (int i = 0; i < 60 && nav.view(state).keyboard.key != entry; ++i) nav.press(Button::Down, state, kSettingItems);
    return nav.press(Button::Ok, state, kSettingItems);
}

Action press_city(Nav &nav, const HudState &state, KeyKind kind, char c = 0)
{
    return press_entry(nav, state, city_entry(nav, state, kind, c));
}

// Settings lists the city as one of its items; OK on it opens the picker on the keyboard of the
// Wi-Fi password, with SEARCH for JOIN (HUD-037); OK held closes it again.
void settings_has_a_city_item_that_opens_the_picker()
{
    CHECK(kCityItem < kSettingItems && kWifiItem < kSettingItems && kCityItem != kWifiItem);
    const HudState state = with_data();
    Device device;
    std::vector<std::string> lines = settings_lines(device, kCityItem);
    CHECK(int(lines.size()) == kSettingItems && lines[kCityItem] == "> CITY: NONE");
    device.weather.city = City{"WARSAW", "MAZOVIA", "PL", 52.22977, 21.01178};
    lines = settings_lines(device, 0);
    CHECK(lines[kCityItem] == "  CITY: WARSAW");
    CHECK(change_setting(Prefs{}, kCityItem).sound == Prefs{}.sound);

    Nav nav;
    open_city_picker(nav, state);
    const View view = nav.view(state);
    CHECK(view.city && screen_for(state, view) == Screen::City);
    CHECK(view.typed.empty() && view.keyboard.key == 0 && view.keyboard.search);
    const int join = city_entry(nav, state, KeyKind::Join);
    CHECK(join >= 0 && key_label(keyboard_keys(view.keyboard)[static_cast<size_t>(join)], view.keyboard) == "SEARCH");
    nav.press(Button::LongOk, state, kSettingItems);
    CHECK(!nav.view(state).city && screen_for(state, nav.view(state)) == Screen::Settings);
}

// The keys type letters and spaces, delete, stop at the longest name, and wrap round through
// CLEAR; SEARCH asks for two letters at least.
void the_picker_types_a_name_and_searches_it()
{
    const HudState state = with_data();
    Nav nav;
    open_city_picker(nav, state);
    nav.press(Button::Up, state, kSettingItems);
    CHECK(nav.view(state).keyboard.key == back_index(nav.view(state).keyboard));
    nav.press(Button::Down, state, kSettingItems);
    CHECK(nav.view(state).keyboard.key == 0);
    CHECK(press_city(nav, state, KeyKind::Char, 'w') == Action::None);
    CHECK(press_city(nav, state, KeyKind::Join) == Action::None);  // one letter is too short
    press_city(nav, state, KeyKind::Char, 'a');
    press_city(nav, state, KeyKind::Space);
    press_city(nav, state, KeyKind::Char, 'x');
    CHECK(nav.view(state).typed == "wa x");
    press_city(nav, state, KeyKind::Delete);
    press_city(nav, state, KeyKind::Delete);
    CHECK(nav.view(state).typed == "wa");
    CHECK(press_city(nav, state, KeyKind::Join) == Action::SearchCity);
    CHECK(nav.view(state).typed == "wa" && !nav.view(state).listing);
    for (size_t i = 0; i < kMaxCity + 5; ++i) press_city(nav, state, KeyKind::Char, 'z');
    CHECK(nav.view(state).typed.size() == kMaxCity);
}

// A search that found cities lists them: UP and DOWN pick one, OK chooses it and closes the
// picker, OK held goes back to the keys; one that found none keeps the keys.
void the_picker_lists_the_cities_found_and_chooses_one()
{
    const HudState state = with_data();
    Nav nav;
    open_city_picker(nav, state);
    press_city(nav, state, KeyKind::Char, 'w');
    press_city(nav, state, KeyKind::Char, 'a');
    press_city(nav, state, KeyKind::Join);
    nav.on_search_result(0);
    CHECK(!nav.view(state).listing);
    nav.on_search_result(5);
    CHECK(nav.view(state).listing && nav.view(state).choice == 0);
    nav.press(Button::Up, state, kSettingItems);
    CHECK(nav.view(state).choice == 4);
    nav.press(Button::Down, state, kSettingItems);
    nav.press(Button::Down, state, kSettingItems);
    CHECK(nav.view(state).choice == 1);
    nav.press(Button::LongOk, state, kSettingItems);
    CHECK(nav.view(state).city && !nav.view(state).listing && nav.view(state).typed == "wa");
    nav.on_search_result(5);
    nav.press(Button::Down, state, kSettingItems);
    CHECK(nav.press(Button::Ok, state, kSettingItems) == Action::ChooseCity);
    CHECK(nav.view(state).choice == 1);
    CHECK(!nav.view(state).city && nav.page() == Page::Settings);
    // A result that comes after the picker closed changes nothing.
    nav.on_search_result(3);
    CHECK(!nav.view(state).city);
}

// CLEAR beside the field turns the weather off and BACK leaves, both closing the picker.
void the_picker_clears_the_city_or_goes_back()
{
    const HudState state = with_data();
    Nav nav;
    open_city_picker(nav, state);
    CHECK(press_entry(nav, state, city_entry(nav, state, KeyKind::Char, 0, true)) == Action::ClearCity);
    CHECK(!nav.view(state).city && nav.page() == Page::Settings);
    open_city_picker(nav, state);
    CHECK(press_entry(nav, state, back_index(nav.view(state).keyboard)) == Action::None);
    CHECK(!nav.view(state).city && nav.page() == Page::Settings);
    // Swiping up goes Home from the picker.
    open_city_picker(nav, state);
    nav.go_home(state);
    CHECK(nav.page() == Page::Home && !nav.view(state).city);
}

// Taps hit the keys and the listed cities where they are drawn, in both orientations.
void taps_hit_the_picker_keys_and_cities()
{
    const HudState state = with_data();
    for (Orientation orientation : {Orientation::Landscape, Orientation::Portrait}) {
        const Rect area{0, 0, frame_width(orientation), frame_height(orientation)};
        Nav nav;
        open_city_picker(nav, state);
        View view = nav.view(state);
        for (int b = 0; b < 2; ++b) {
            const Rect button = keyboard_button(area, b);
            CHECK(button.w > 30 && button.h > 30 && inside(button, area) && button.y >= kStatusBarHeight);
            CHECK(tap_target(view, area, button.x + button.w / 2, button.y + button.h / 2) == clear_index(view.keyboard) + b);
        }
        CHECK(!overlaps(keyboard_button(area, 0), keyboard_button(area, 1)));
        const Rect w = keyboard_key(area, view.keyboard, city_entry(nav, state, KeyKind::Char, 'w'));
        nav.tap(tap_target(view, area, w.x + 2, w.y + 2), state, kSettingItems);
        const Rect a = keyboard_key(area, view.keyboard, city_entry(nav, state, KeyKind::Char, 'a'));
        nav.tap(tap_target(view, area, a.x + 2, a.y + 2), state, kSettingItems);
        CHECK(nav.view(state).typed == "wa");
        const Rect s = keyboard_key(area, view.keyboard, city_entry(nav, state, KeyKind::Join));
        CHECK(nav.tap(tap_target(view, area, s.x + 2, s.y + 2), state, kSettingItems) == Action::SearchCity);
        nav.on_search_result(5);
        view = nav.view(state);
        for (int i = 0; i < kCitiesListed; ++i) {
            const Rect r = city_row(area, i);
            CHECK(r.h > 30 && inside(r, area));
            CHECK(tap_target(view, area, r.x + r.w / 2, r.y + r.h / 2) == i);
        }
        const Rect third = city_row(area, 2);
        CHECK(nav.tap(tap_target(view, area, third.x + 4, third.y + 4), state, kSettingItems) == Action::ChooseCity);
        CHECK(nav.view(state).choice == 2);
        CHECK(tap_target(View{Page::Dashboard}, area, 10, 100) == -1);
    }
}

// The picker draws its keys with what was typed and the search's state, then the cities found.
void the_picker_draws_keys_and_cities()
{
    const HudState state = with_data();
    for (Orientation orientation : {Orientation::Landscape, Orientation::Portrait}) {
        const int w = frame_width(orientation);
        const int h = frame_height(orientation);
        Nav nav;
        open_city_picker(nav, state);
        Device device;
        device.provisioned = true;
        Image empty(w, h);
        render(empty.canvas, state, nav.view(state), Transport::Usb, kNow, Power{}, device);
        press_city(nav, state, KeyKind::Char, 'w');
        press_city(nav, state, KeyKind::Char, 'a');
        Image typed(w, h);
        render(typed.canvas, state, nav.view(state), Transport::Usb, kNow, Power{}, device);
        typed.save(std::string("city-keys-") + std::to_string(w));
        CHECK(typed.only_black_and_white() && typed.buffer != empty.buffer);
        device.weather.search = SearchStatus::Searching;
        Image searching(w, h);
        render(searching.canvas, state, nav.view(state), Transport::Usb, kNow, Power{}, device);
        CHECK(searching.buffer != typed.buffer);
        device.weather.search = SearchStatus::Found;
        device.weather.found = *parse_cities(read_fixture("weather/search-wars.json"));
        nav.on_search_result(static_cast<int>(device.weather.found.size()));
        Image list(w, h);
        render(list.canvas, state, nav.view(state), Transport::Usb, kNow, Power{}, device);
        list.save(std::string("city-list-") + std::to_string(w));
        CHECK(list.only_black_and_white() && list.buffer != typed.buffer);
        CHECK(list.black(0, kStatusBarHeight, w, h - kStatusBarHeight) > 2000);
    }
}

// The chosen city is kept in NVS as text and read back the same; a damaged text is no city.
void the_chosen_city_is_kept_and_read_back()
{
    const City warsaw{"WARSAW", "MAZOVIA", "PL", 52.22977, 21.01178};
    const std::string stored = encode_city(warsaw);
    CHECK(stored == "WARSAW|MAZOVIA|PL|52.22977|21.01178");
    const auto back = decode_city(stored);
    CHECK(back && back->name == "WARSAW" && back->region == "MAZOVIA" && back->country == "PL");
    CHECK(back && back->latitude == 52.22977 && back->longitude == 21.01178);
    const auto lima = decode_city(encode_city(City{"LIMA", "", "PE", -12.04318, -77.02824}));
    CHECK(lima && lima->region.empty() && lima->latitude == -12.04318 && lima->longitude == -77.02824);
    for (const char *bad : {"", "WARSAW", "WARSAW|MAZOVIA|PL|52.2", "WARSAW|MAZOVIA|PL|x|21",
                            "WARSAW|MAZOVIA|PL|91|21", "WARSAW|MAZOVIA|PL|52|181", "|MAZOVIA|PL|52|21"}) {
        CHECK(!decode_city(bad));
    }
}

// --- grey mascots and how a frame is refreshed (HUD-010) -------------------------------------------

// A mascot is drawn with its four grey levels, whether its rows start on a canvas byte or not.
void a_mascot_keeps_its_grey_levels()
{
    // Each row black, dark grey, light grey, white.
    static const uint8_t data[] = {0x1B, 0x1B, 0x1B, 0x1B};
    const Mascot mascot{4, data};
    for (int x : {8, 9}) {
        Image image(32, 8);
        image.canvas.fill_rect(0, 0, 32, 8, GrayLevel::White);
        draw_mascot(image.canvas, x, 2, mascot);
        for (int j = 0; j < 4; ++j)
            for (int i = 0; i < 4; ++i) CHECK(image.pixel(x + i, 2 + j) == i);
    }
}

// A frame and the one shown before it, white, for the refresh tests.
struct FramePair {
    Image shown{800, 480};
    Image next{800, 480};
    FramePair()
    {
        shown.canvas.fill_rect(0, 0, 800, 480, GrayLevel::White);
        next.canvas.fill_rect(0, 0, 800, 480, GrayLevel::White);
    }
    RefreshPlan plan(bool force_full = false) const
    {
        return plan_refresh(shown.buffer.data(), next.buffer.data(), 800, 480, 200, force_full);
    }
    // The same grey block, like a mascot, in both frames.
    void grey_mascot_in_both()
    {
        for (Image *image : {const_cast<Image *>(&shown), &next}) {
            image->canvas.fill_rect(40, 120, 240, 240, GrayLevel::LightGray);
            image->canvas.fill_rect(100, 180, 40, 40, GrayLevel::DarkGray);
        }
    }
};

// The same frame again needs no refresh.
void an_unchanged_frame_is_not_refreshed()
{
    FramePair frames;
    frames.grey_mascot_in_both();
    CHECK(frames.plan().kind == Refresh::None);
}

// Black-and-white frames refresh partly, as before grey mascots.
void a_black_and_white_change_refreshes_partly()
{
    FramePair frames;
    frames.next.canvas.fill_rect(300, 200, 50, 20, GrayLevel::Black);
    const RefreshPlan plan = frames.plan();
    CHECK(plan.kind == Refresh::Partial && !plan.grey);
}

// A label changing beside a grey mascot is a black-and-white partial refresh: the panel drives only
// the pixels that changed, so the mascot's greys stay.
void a_label_changing_beside_a_grey_mascot_refreshes_partly()
{
    FramePair frames;
    frames.grey_mascot_in_both();
    frames.next.canvas.fill_rect(291, 250, 30, 24, GrayLevel::Black);
    // A second change on the other side of the mascot does not matter either.
    frames.next.canvas.fill_rect(0, 20, 16, 16, GrayLevel::Black);
    const RefreshPlan plan = frames.plan();
    CHECK(plan.kind == Refresh::Partial && plan.grey);
}

// A pixel that is grey or turns grey, a changed or new mascot, needs the full greyscale refresh.
void a_change_of_a_grey_pixel_is_a_full_grey_refresh()
{
    FramePair frames;
    frames.grey_mascot_in_both();
    frames.next.canvas.fill_rect(150, 190, 10, 10, GrayLevel::Black);
    RefreshPlan plan = frames.plan();
    CHECK(plan.kind == Refresh::Full && plan.grey);
    FramePair appears;
    appears.next.canvas.fill_rect(400, 300, 8, 8, GrayLevel::DarkGray);
    plan = appears.plan();
    CHECK(plan.kind == Refresh::Full && plan.grey);
}

// Leaving a page with greys refreshes it fully in black and white, so no grey is left behind.
void leaving_a_grey_page_is_a_full_refresh()
{
    FramePair frames;
    frames.grey_mascot_in_both();
    frames.next.canvas.fill_rect(0, 0, 800, 480, GrayLevel::White);
    const RefreshPlan plan = frames.plan();
    CHECK(plan.kind == Refresh::Full && !plan.grey);
}

// A forced refresh is full, in grey when the frame has greys.
void a_forced_refresh_is_full_and_grey_with_greys()
{
    FramePair frames;
    CHECK(frames.plan(true).kind == Refresh::Full && !frames.plan(true).grey);
    frames.grey_mascot_in_both();
    CHECK(frames.plan(true).kind == Refresh::Full && frames.plan(true).grey);
}

// The status bar shows the time, HH:MM, in the middle of its free room on every page (HUD-015);
// nothing there while the time is unknown.
void the_status_bar_shows_the_time_in_the_middle()
{
    HudState state;
    state.on_snapshot(fixture("sessions-and-quota.json"), kNow);
    for (Orientation orientation : {Orientation::Landscape, Orientation::Portrait}) {
        const int w = frame_width(orientation);
        const int h = frame_height(orientation);
        const Rect middle{w / 2 - 60, 0, 120, kStatusBarHeight - 4};
        for (Page page : {Page::Home, Page::Dashboard, Page::Settings}) {
            Image image(w, h);
            render(image.canvas, state, View{page}, Transport::Usb, kNow, Power{}, Device{});
            CHECK(image.black(middle.x, middle.y, middle.w, middle.h) > 50);
        }
        // A minute later the time reads differently there.
        Image now(w, h);
        Image later(w, h);
        render(now.canvas, state, View{Page::Home}, Transport::Usb, kNow, Power{}, Device{});
        render(later.canvas, state, View{Page::Home}, Transport::Usb, kNow + 60'000, Power{}, Device{});
        int differ = 0;
        for (int y = middle.y; y < middle.y + middle.h; ++y)
            for (int x = middle.x; x < middle.x + middle.w; ++x) differ += now.pixel(x, y) != later.pixel(x, y);
        CHECK(differ > 10);
        Image unknown(w, h);
        render(unknown.canvas, HudState{}, View{Page::Home}, Transport::Usb, kNow, Power{}, Device{});
        CHECK(unknown.black(middle.x, middle.y, middle.w, middle.h) == 0);
    }
}

}  // namespace

// --- deep sleep (HUD-044) ----------------------------------------------------------------------

// No saved network is in reach once the reconnect delay reached its longest, the device waited it
// once and the round after it failed too; not before.
void out_of_reach_after_the_longest_wait_failed()
{
    int first_longest = -1;  // the failed rounds after which the device first waits the longest
    for (int rounds = 1; rounds < 20 && first_longest < 0; ++rounds) {
        if (reconnect_delay_ms(rounds - 1) == 60'000) first_longest = rounds;
    }
    CHECK(first_longest > 0);
    for (int rounds = 0; rounds <= first_longest; ++rounds) CHECK(!out_of_reach(rounds));
    CHECK(out_of_reach(first_longest + 1));
    CHECK(out_of_reach(first_longest + 10));
}

// The device sleeps on battery with no network in reach after three quiet minutes; none of these
// alone suffices, and any input or the cable starts the quiet minutes again.
void the_device_sleeps_on_battery_out_of_reach_after_quiet_minutes()
{
    const View home{Page::Home};
    const int64_t quiet = kSleepQuietMs;
    {
        SleepRule rule;  // the start counts as input
        CHECK(!rule.due(quiet - 1, false, true, home));
        CHECK(rule.due(quiet, false, true, home));
    }
    {
        SleepRule rule;
        CHECK(!rule.due(10 * quiet, true, true, home));    // on the cable
        CHECK(!rule.due(10 * quiet, false, false, home));  // a network in reach
    }
    {
        SleepRule rule;
        rule.input(quiet - 1'000);  // a press a second before
        CHECK(!rule.due(quiet, false, true, home));
        CHECK(!rule.due(2 * quiet - 1'001, false, true, home));
        CHECK(rule.due(2 * quiet - 1'000, false, true, home));
    }
    {
        SleepRule rule;
        CHECK(!rule.due(quiet, true, true, home));  // the cable is pulled at quiet
        CHECK(!rule.due(quiet + 1, false, true, home));
        CHECK(!rule.due(2 * quiet - 1, false, true, home));
        CHECK(rule.due(2 * quiet, false, true, home));
    }
}

// Never while the Wi-Fi screen waits for a scan or a join.
void the_device_does_not_sleep_while_the_wifi_screen_waits()
{
    SleepRule rule;
    View scanning{Page::Settings};
    scanning.wifi = WifiStep::List;
    scanning.scanning = true;
    View joining{Page::Settings};
    joining.wifi = WifiStep::Joining;
    View listed{Page::Settings};
    listed.wifi = WifiStep::List;
    CHECK(!rule.due(10 * kSleepQuietMs, false, true, scanning));
    CHECK(!rule.due(10 * kSleepQuietMs, false, true, joining));
    CHECK(rule.due(10 * kSleepQuietMs, false, true, listed));
}

void the_sleeping_label_names_the_time_it_fell_asleep()
{
    CHECK(sleeping_label(WallTime{12 * 3600 + 34 * 60 + 5, 0}) == "SLEEPING SINCE 12:34");
    CHECK(sleeping_label(WallTime{12 * 3600, 180}) == "SLEEPING SINCE 15:00");
    CHECK(sleeping_label(std::nullopt) == "SLEEPING");
}

// Asleep, the status bar says so in its middle, between the link (here a long STALE) and the
// battery without touching either, in both orientations.
void the_status_bar_says_sleeping_between_its_ends()
{
    HudState state;
    state.on_snapshot(fixture("empty.json"), kNow);
    const int64_t at = kNow + 59 * 60'000;  // "STALE 59M"
    for (Orientation orientation : {Orientation::Landscape, Orientation::Portrait}) {
        const int w = frame_width(orientation);
        const int h = frame_height(orientation);
        Device awake_device;
        Device asleep_device;
        asleep_device.asleep = true;
        Image awake(w, h);
        Image asleep(w, h);
        render(awake.canvas, state, View{Page::Home}, Transport::WiFi, at, Power{100, false}, awake_device);
        render(asleep.canvas, state, View{Page::Home}, Transport::WiFi, at, Power{100, false}, asleep_device);
        asleep.save(orientation == Orientation::Landscape ? "sleeping-landscape" : "sleeping-portrait");
        const int bar = kStatusBarHeight - 4;
        int left_end = 0;
        for (int x = 0; x < w / 2 - 40; ++x)
            if (awake.black(x, 0, 1, bar) > 0) left_end = x;
        int right_start = w;
        for (int x = w - 1; x > w / 2 + 40; --x)
            if (awake.black(x, 0, 1, bar) > 0) right_start = x;
        int inside = 0;
        int outside = 0;
        for (int y = 0; y < bar; ++y)
            for (int x = 0; x < w; ++x) {
                if (awake.pixel(x, y) == asleep.pixel(x, y)) continue;
                (x > left_end + 4 && x < right_start - 4 ? inside : outside) += 1;
            }
        CHECK(outside == 0);
        CHECK(inside > 200);
        CHECK(same(awake, asleep, 0, kStatusBarHeight, w, h - kStatusBarHeight));
    }
}

// --- SLEEP and POWER OFF on Settings (HUD-049) -------------------------------------------------

// Settings with item `item` selected, the local time at `now_ms`.
Nav settings_at(const HudState &state, int item, int64_t now_ms = 1'000)
{
    Nav nav;
    nav.tick(now_ms);
    open_from_home(nav, state, Page::Settings);
    for (int i = 0; i < item; ++i) nav.press(Button::Down, state, kSettingItems);
    return nav;
}

// UP and DOWN reach the buttons after Wi-Fi; a first OK arms one, a second acts.
void sleep_and_power_off_act_on_a_second_press()
{
    const HudState state = with_data();
    Nav nav = settings_at(state, kSleepItem);
    CHECK(nav.view(state).setting == kSleepItem && nav.view(state).armed == -1);
    CHECK(nav.press(Button::Ok, state, kSettingItems) == Action::None);
    CHECK(nav.view(state).armed == kSleepItem);
    CHECK(nav.press(Button::Ok, state, kSettingItems) == Action::Sleep);
    CHECK(nav.view(state).armed == -1);
    nav.press(Button::Down, state, kSettingItems);
    CHECK(nav.view(state).setting == kPowerOffItem);
    CHECK(nav.press(Button::Ok, state, kSettingItems) == Action::None);
    CHECK(nav.view(state).armed == kPowerOffItem);
    CHECK(nav.press(Button::Ok, state, kSettingItems) == Action::PowerOff);
    nav.press(Button::Down, state, kSettingItems);
    CHECK(nav.view(state).setting == 0);  // round to the first item
}

// Moving away, leaving Settings or kArmMs without the second press cancels the first.
void a_first_press_is_cancelled_by_moving_leaving_or_time()
{
    const HudState state = with_data();
    {
        Nav nav = settings_at(state, kPowerOffItem);
        nav.press(Button::Ok, state, kSettingItems);
        nav.press(Button::Up, state, kSettingItems);
        CHECK(nav.view(state).armed == -1 && nav.view(state).setting == kSleepItem);
        CHECK(nav.press(Button::Ok, state, kSettingItems) == Action::None);  // arms SLEEP only
    }
    {
        Nav nav = settings_at(state, kSleepItem);
        nav.press(Button::Ok, state, kSettingItems);
        nav.press(Button::LongOk, state, kSettingItems);
        CHECK(nav.page() == Page::Home);
        open_from_home(nav, state, Page::Settings);
        for (int i = 0; i < kSleepItem; ++i) nav.press(Button::Down, state, kSettingItems);
        CHECK(nav.view(state).armed == -1);
        CHECK(nav.press(Button::Ok, state, kSettingItems) == Action::None);
    }
    {
        Nav nav = settings_at(state, kSleepItem, 1'000);
        nav.press(Button::Ok, state, kSettingItems);
        CHECK(!nav.tick(1'000 + kArmMs - 1) && nav.view(state).armed == kSleepItem);
        CHECK(nav.tick(1'000 + kArmMs) && nav.view(state).armed == -1);
        CHECK(!nav.tick(1'000 + 2 * kArmMs));
        CHECK(nav.press(Button::Ok, state, kSettingItems) == Action::None);
    }
}

// On external power both do nothing, and the cable's coming cancels a first press.
void sleep_and_power_off_do_nothing_on_the_cable()
{
    const HudState state = with_data();
    Nav nav = settings_at(state, kSleepItem);
    nav.on_power(true);
    CHECK(nav.view(state).unplug);
    CHECK(nav.press(Button::Ok, state, kSettingItems) == Action::None);
    CHECK(nav.press(Button::Ok, state, kSettingItems) == Action::None);
    CHECK(nav.view(state).armed == -1);
    nav.on_power(false);
    CHECK(!nav.view(state).unplug);
    nav.press(Button::Ok, state, kSettingItems);
    nav.on_power(true);
    CHECK(nav.view(state).armed == -1);
}

// A tap on a button presses it as OK does; a tap on another item cancels a first press.
void taps_press_sleep_and_power_off()
{
    const HudState state = with_data();
    Nav nav = settings_at(state, 0);
    CHECK(nav.tap(kPowerOffItem, state, kSettingItems) == Action::None);
    CHECK(nav.view(state).armed == kPowerOffItem);
    CHECK(nav.tap(kPowerOffItem, state, kSettingItems) == Action::PowerOff);
    nav.tap(kSleepItem, state, kSettingItems);
    nav.tap(kPowerOffItem, state, kSettingItems);
    CHECK(nav.view(state).armed == kPowerOffItem);  // moved from SLEEP to POWER OFF
    nav.tap(0, state, kSettingItems);
    CHECK(nav.view(state).armed == -1);
}

// Line `i` of `lines`, empty past the end.
std::string line_at(const std::vector<std::string> &lines, int i)
{
    return i >= 0 && i < int(lines.size()) ? lines[static_cast<size_t>(i)] : std::string();
}

void settings_lines_name_the_buttons()
{
    const Device device;
    const std::vector<std::string> lines = settings_lines(device, kSleepItem);
    CHECK(int(lines.size()) == kSettingItems);
    CHECK(lines[kSleepItem] == "> SLEEP" && lines[kPowerOffItem] == "  POWER OFF");
    CHECK(settings_lines(device, kSleepItem, kSleepItem).back() == "  POWER OFF");
    CHECK(line_at(settings_lines(device, kSleepItem, kSleepItem), kSleepItem) == "> SLEEP? OK");
    CHECK(line_at(settings_lines(device, kPowerOffItem, kPowerOffItem), kPowerOffItem) == "> OFF? OK");
    const std::vector<std::string> unplug = settings_lines(device, 0, -1, true);
    CHECK(int(unplug.size()) == kSettingItems && unplug[kSleepItem] == "  UNPLUG FIRST" &&
          unplug[kPowerOffItem] == "  UNPLUG FIRST");
}

// --- the DEBUG screen of switches (HUD-065) ------------------------------------------------------

// Each switch changes alone; WI-FI SAVE steps AUTO, MIN, NONE and round; BACK changes nothing.
void the_debug_switches_change_one_at_a_time()
{
    const Switches on;
    CHECK(!change_switch(on, kPollsSwitch).polls && change_switch(on, kPollsSwitch).weather);
    CHECK(!change_switch(on, kWeatherSwitch).weather && change_switch(on, kWeatherSwitch).polls);
    CHECK(!change_switch(on, kWifiSwitch).wifi);
    CHECK(!change_switch(on, kImuSwitch).imu);
    CHECK(!change_switch(on, kMinuteSwitch).minute);
    CHECK(change_switch(change_switch(on, kMinuteSwitch), kMinuteSwitch).minute);
    Switches save = change_switch(on, kSaveSwitch);
    CHECK(save.save == WifiSave::Min);
    save = change_switch(save, kSaveSwitch);
    CHECK(save.save == WifiSave::None);
    CHECK(change_switch(save, kSaveSwitch).save == WifiSave::Auto);
    const Switches back = change_switch(on, kSwitchBack);
    CHECK(back.polls && back.weather && back.wifi && back.imu && back.minute && back.save == WifiSave::Auto);
}

// Each switch's mark follows it alone; WI-FI SAVE is half at MIN and off at NONE (HUD-076).
void the_debug_switches_have_a_mark_each()
{
    const Switches on;
    for (const SwitchMark mark : switch_marks(on)) CHECK(mark == SwitchMark::On);
    for (const int item : {kPollsSwitch, kWeatherSwitch, kWifiSwitch, kImuSwitch, kMinuteSwitch}) {
        const std::array<SwitchMark, kSwitchMarks> marks = switch_marks(change_switch(on, item));
        for (int i = 0; i < kSwitchMarks; ++i) CHECK(marks[i] == (i == item ? SwitchMark::Off : SwitchMark::On));
    }
    Switches save = on;
    save.save = WifiSave::Min;
    CHECK(switch_marks(save)[kSaveSwitch] == SwitchMark::Half && switch_marks(save)[kPollsSwitch] == SwitchMark::On);
    save.save = WifiSave::None;
    CHECK(switch_marks(save)[kSaveSwitch] == SwitchMark::Off);
}

// Pixels that differ between two images of one size, with the rectangle around them.
struct Difference {
    int count = 0;
    Rect bounds;
};
Difference difference(const Image &a, const Image &b, int w, int h)
{
    Difference d;
    int x0 = w, y0 = h, x1 = -1, y1 = -1;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            if (a.pixel(x, y) == b.pixel(x, y)) continue;
            ++d.count;
            x0 = std::min(x0, x);
            y0 = std::min(y0, y);
            x1 = std::max(x1, x);
            y1 = std::max(y1, y);
        }
    if (d.count > 0) d.bounds = Rect{x0, y0, x1 - x0 + 1, y1 - y0 + 1};
    return d;
}

// A debug build marks its switches in the status bar, right of the time and clear of it and of
// the ends; a switch changed changes only the bar; a release build draws none (HUD-076). The
// battery's end at its widest (100 %, on the cable) in both orientations.
void a_debug_build_marks_its_switches_in_the_status_bar()
{
    HudState state;
    state.on_snapshot(fixture("sessions-and-quota.json"), kNow);
    const Power power{100, true, false};
    Switches off;
    off.polls = off.weather = off.wifi = off.imu = off.minute = false;
    off.save = WifiSave::None;
    for (Orientation orientation : {Orientation::Landscape, Orientation::Portrait}) {
        const int w = frame_width(orientation);
        const int h = frame_height(orientation);
        const auto draw = [&](bool debug, const Switches &switches) {
            Device device;
            device.debug_menu = debug;
            device.switches = switches;
            Image image(w, h);
            render(image.canvas, state, View{Page::Home}, Transport::Usb, kNow, power, device);
            return image;
        };
        Switches changed;
        changed.polls = false;
        changed.save = WifiSave::Min;
        const Image release = draw(false, Switches{});
        const Image release_off = draw(false, off);
        const Image debug = draw(true, Switches{});
        const Image debug_changed = draw(true, changed);
        const Image debug_off = draw(true, off);
        debug_changed.save(orientation == Orientation::Landscape ? "status-switches-landscape"
                                                                 : "status-switches-portrait");
        CHECK(difference(release, release_off, w, h).count == 0);
        const Difference marked = difference(release, debug, w, h);
        CHECK(marked.count > 0);
        CHECK(marked.bounds.y + marked.bounds.h <= kStatusBarHeight - 2);
        const Difference switched = difference(debug, debug_changed, w, h);
        CHECK(switched.count > 0 && switched.bounds.y + switched.bounds.h <= kStatusBarHeight - 2);
        // The marks lie where turning every switch off changes the bar: clear of both ends.
        const Difference marks = difference(debug, debug_off, w, h);
        constexpr int kEnds = 128;  // the link's icon at the left, the battery's end at the right
        CHECK(marks.count > 0 && marks.bounds.x >= kEnds && marks.bounds.x + marks.bounds.w <= w - kEnds);
        // The time stays whole, at its size, left of them: as many black pixels there as the
        // release build's time has.
        const int bar = kStatusBarHeight - 2;
        const int time_release = release.black(kEnds / 2, 0, w - kEnds - kEnds / 2, bar);
        const int time_debug = debug.black(kEnds / 2, 0, marks.bounds.x - 4 - kEnds / 2, bar);
        CHECK(time_release > 50 && time_debug == time_release);
    }
}

// The screen names each switch and its state, the selected one marked, then BACK.
void the_debug_screen_lists_the_switches_and_back()
{
    const std::vector<std::string> lines = switch_lines(Switches{}, 0);
    const std::vector<std::string> expected = {"> POLLS: ON", "  WEATHER: ON", "  WI-FI: ON", "  WI-FI SAVE: AUTO",
                                               "  IMU: ON",   "  MINUTE: ON",  "  BACK"};
    CHECK(lines == expected);
    Switches off;
    off.wifi = false;
    off.save = WifiSave::None;
    const std::vector<std::string> changed = switch_lines(off, kSwitchBack);
    CHECK(line_at(changed, kWifiSwitch) == "  WI-FI: OFF");
    CHECK(line_at(changed, kSaveSwitch) == "  WI-FI SAVE: NONE");
    CHECK(line_at(changed, kSwitchBack) == "> BACK");
}

// --- the agents shown (HUD-080) -------------------------------------------------------------

Snapshot usage_of(std::initializer_list<const char *> agents)
{
    Snapshot snapshot;
    for (const char *agent : agents) {
        Quota quota;
        quota.agent = agent;
        snapshot.usage.push_back(quota);
    }
    return snapshot;
}

// By default Claude and Codex in both groups, as before; at most two on in a group: a third is
// refused and changes nothing; one turned off makes room. BACK and entries out of range do nothing.
void the_agent_choice_starts_as_before_and_keeps_two_at_most()
{
    using Names = std::vector<std::string>;
    AgentChoice choice;
    CHECK((chosen_events(choice) == Names{"claude", "codex"}));
    CHECK((chosen_usage(choice) == Names{"claude", "codex"}));
    CHECK((usage_agents(choice) == Names{"claude", "codex"}));
    CHECK(agent_entries(choice) == 10 && agents_back(choice) == 9);
    const int opencode = 2;
    CHECK(toggle_agent(choice, opencode) == Toggle::TooMany);
    CHECK((chosen_events(choice) == Names{"claude", "codex"}));
    CHECK(toggle_agent(choice, 1) == Toggle::Changed);
    CHECK(toggle_agent(choice, opencode) == Toggle::Changed);
    CHECK((chosen_events(choice) == Names{"claude", "opencode"}));
    const int codex_usage = static_cast<int>(kHarnesses.size()) + 1;
    CHECK(toggle_agent(choice, codex_usage) == Toggle::Changed);
    CHECK((chosen_usage(choice) == Names{"claude"}));
    CHECK(toggle_agent(choice, 0) == Toggle::Changed && toggle_agent(choice, opencode) == Toggle::Changed);
    CHECK(chosen_events(choice).empty());
    CHECK(toggle_agent(choice, agents_back(choice)) == Toggle::None);
    CHECK(toggle_agent(choice, -1) == Toggle::None && toggle_agent(choice, 99) == Toggle::None);
}

// The usage list learns the agents a snapshot brings besides Claude and Codex, once each, in the
// order seen, up to six in all.
void the_usage_list_learns_new_agents()
{
    using Names = std::vector<std::string>;
    AgentChoice choice;
    CHECK(!learn_usage(choice, usage_of({"claude", "codex"})));
    CHECK(learn_usage(choice, usage_of({"gemini", "claude"})));
    CHECK(!learn_usage(choice, usage_of({"gemini"})));
    CHECK((usage_agents(choice) == Names{"claude", "codex", "gemini"}));
    CHECK(agent_entries(choice) == 11);
    CHECK(learn_usage(choice, usage_of({"a", "b", "c", "d"})));
    CHECK((usage_agents(choice) == Names{"claude", "codex", "gemini", "a", "b", "c"}));
    CHECK(!learn_usage(choice, usage_of({"e"})));
    CHECK(!learn_usage(choice, usage_of({""})));
}

// The choice and the learnt agents come back from NVS; nothing stored, or a text that is not a
// choice (more than two on, bits beyond the list), reads as the default.
void the_agent_choice_is_kept()
{
    using Names = std::vector<std::string>;
    AgentChoice choice;
    learn_usage(choice, usage_of({"gemini"}));
    toggle_agent(choice, 1);
    toggle_agent(choice, 3);  // pi
    toggle_agent(choice, static_cast<int>(kHarnesses.size()) + 1);  // codex's usage off
    toggle_agent(choice, static_cast<int>(kHarnesses.size()) + 2);  // gemini's on
    const AgentChoice back = decode_agents(encode_agents(choice));
    CHECK((chosen_events(back) == Names{"claude", "pi"}));
    CHECK((chosen_usage(back) == Names{"claude", "gemini"}));
    CHECK((usage_agents(back) == Names{"claude", "codex", "gemini"}));
    for (const auto stored : {std::optional<std::string_view>{}, std::optional<std::string_view>{"junk"},
                              std::optional<std::string_view>{"7|3|"}, std::optional<std::string_view>{"3|4|"},
                              std::optional<std::string_view>{"3|3"}}) {
        const AgentChoice fallback = decode_agents(stored);
        CHECK((chosen_events(fallback) == Names{"claude", "codex"}));
        CHECK((chosen_usage(fallback) == Names{"claude", "codex"}));
    }
}

// The screen lists the harnesses, then the usage agents, ON or OFF, then BACK; Settings' first row
// names the harnesses chosen.
void the_agents_screen_lists_both_groups_and_back()
{
    AgentChoice choice;
    const std::vector<std::string> lines = agent_lines(choice, 1);
    CHECK(lines.size() == 10);
    if (lines.size() != 10) return;
    CHECK(lines[0] == "  CLAUDE: ON" && lines[1] == "> CODEX: ON" && lines[2] == "  OPENCODE: OFF");
    CHECK(lines[6] == "  OTHER: OFF" && lines[7] == "  CLAUDE: ON" && lines[8] == "  CODEX: ON");
    CHECK(lines[9] == "  BACK");
    CHECK(agents_summary(choice) == "CLAUDE+CODEX");
    toggle_agent(choice, 0);
    toggle_agent(choice, 1);
    CHECK(agents_summary(choice) == "NONE");
    Device device;
    CHECK(line_at(settings_lines(device, kAgentsItem), kAgentsItem) == "> AGENTS: CLAUDE+CODEX");
    CHECK(line_at(settings_lines(device, 0), kMascotsItem) == "  MASCOTS: ON");
}

// AGENTS, Settings' first item, opens the screen; UP and DOWN step its entries and BACK; OK asks to
// switch one; BACK or OK held returns to Settings at AGENTS; leaving Settings closes it.
void agents_on_settings_opens_the_screen_and_back_returns()
{
    const HudState state = with_data();
    Nav nav;
    nav.set_agent_entries(10);
    open_from_home(nav, state, Page::Settings);
    CHECK(nav.view(state).setting == kAgentsItem);
    CHECK(nav.press(Button::Ok, state, kSettingItems) == Action::None);
    CHECK(nav.view(state).agents && nav.view(state).agent_item == 0);
    CHECK(screen_for(state, nav.view(state)) == Screen::Agents);
    nav.press(Button::Down, state, kSettingItems);
    CHECK(nav.press(Button::Ok, state, kSettingItems) == Action::ChangeAgent);
    CHECK(nav.view(state).agent_item == 1 && nav.view(state).agents);
    nav.press(Button::Up, state, kSettingItems);
    nav.press(Button::Up, state, kSettingItems);
    CHECK(nav.view(state).agent_item == 9);
    CHECK(nav.press(Button::Ok, state, kSettingItems) == Action::None);
    CHECK(!nav.view(state).agents && nav.page() == Page::Settings && nav.view(state).setting == kAgentsItem);
    nav.press(Button::Ok, state, kSettingItems);
    nav.press(Button::LongOk, state, kSettingItems);
    CHECK(!nav.view(state).agents && nav.page() == Page::Settings);
    nav.press(Button::Ok, state, kSettingItems);
    nav.show(Page::Clock);
    nav.show(Page::Settings);
    CHECK(!nav.view(state).agents);
}

// The screen's rows lie inside the frame without overlapping, the usage column beside the
// harnesses' in landscape and below it in portrait, above BACK; a tap hits the entry it lands on,
// BACK its button, nothing elsewhere.
void the_agents_screen_takes_taps_where_drawn()
{
    const HudState state = with_data();
    for (Orientation orientation : {Orientation::Landscape, Orientation::Portrait}) {
        const int w = frame_width(orientation);
        const int h = frame_height(orientation);
        const Rect area{0, 0, w, h};
        for (const int usage : {2, 6}) {
            const int entries = static_cast<int>(kHarnesses.size()) + usage;
            View view{Page::Settings};
            view.agents = true;
            view.agent_entries = entries + 1;
            const Rect back = settings_button(area, 0, 1);
            for (int i = 0; i < entries; ++i) {
                const Rect row = agent_row(area, i, usage);
                CHECK(row.w > 0 && row.h >= kFontHeight * 3 && inside(row, area));
                CHECK(row.y >= kStatusBarHeight && row.y + row.h < back.y);
                CHECK(tap_target(view, area, row.x + row.w / 2, row.y + row.h / 2) == i);
                for (int j = 0; j < i; ++j) {
                    const Rect other = agent_row(area, j, usage);
                    CHECK(row.x >= other.x + other.w || other.x >= row.x + row.w || row.y >= other.y + other.h ||
                          other.y >= row.y + row.h);
                }
            }
            const Rect first_usage = agent_row(area, static_cast<int>(kHarnesses.size()), usage);
            const Rect first = agent_row(area, 0, usage);
            if (orientation == Orientation::Landscape) CHECK(first_usage.x > first.x + first.w);
            else CHECK(first_usage.y > agent_row(area, static_cast<int>(kHarnesses.size()) - 1, usage).y);
            CHECK(tap_target(view, area, back.x + back.w / 2, back.y + back.h / 2) == entries);
        }
    }
    Nav nav;
    nav.set_agent_entries(10);
    open_from_home(nav, state, Page::Settings);
    CHECK(nav.tap(kAgentsItem, state, kSettingItems) == Action::None && nav.view(state).agents);
    CHECK(nav.tap(3, state, kSettingItems) == Action::ChangeAgent && nav.view(state).agent_item == 3);
    CHECK(nav.tap(-1, state, kSettingItems) == Action::None && nav.tap(10, state, kSettingItems) == Action::None);
    CHECK(nav.tap(9, state, kSettingItems) == Action::None && !nav.view(state).agents);
}

// The screen draws in both orientations, black and white; a refused third adds the warning.
void the_agents_screen_draws_and_warns()
{
    HudState state;
    state.on_snapshot(fixture("sessions-and-quota.json"), kNow);
    for (Orientation orientation : {Orientation::Landscape, Orientation::Portrait}) {
        const int w = frame_width(orientation);
        const int h = frame_height(orientation);
        Device device;
        View view{Page::Settings};
        view.agents = true;
        view.agent_item = 2;
        Image plain(w, h);
        render(plain.canvas, state, view, Transport::Usb, kNow, Power{}, device);
        plain.save(std::string("agents-") + std::to_string(w));
        device.agents_refused = true;
        Image warned(w, h);
        render(warned.canvas, state, view, Transport::Usb, kNow, Power{}, device);
        warned.save(std::string("agents-warned-") + std::to_string(w));
        CHECK(plain.only_black_and_white() && warned.only_black_and_white());
        CHECK(plain.black(0, kStatusBarHeight, w, h - kStatusBarHeight) > 5000);
        CHECK(warned.buffer != plain.buffer);
    }
}

// The blocks pair the chosen in list order, the N-th harness with the N-th usage agent; a group with
// fewer leaves its part empty; nothing chosen still gives one block (HUD-081).
void the_agent_blocks_pair_the_chosen_in_order()
{
    const auto slots = [](const AgentChoice &choice) {
        std::vector<std::pair<std::string, std::string>> out;
        for (const AgentSlot &slot : agent_slots(choice)) out.emplace_back(slot.harness, slot.usage);
        return out;
    };
    using Pairs = std::vector<std::pair<std::string, std::string>>;
    AgentChoice choice;
    CHECK((slots(choice) == Pairs{{"claude", "claude"}, {"codex", "codex"}}));
    toggle_agent(choice, 1);  // codex off
    toggle_agent(choice, 2);  // opencode on
    toggle_agent(choice, static_cast<int>(kHarnesses.size()) + 1);  // codex's usage off
    CHECK((slots(choice) == Pairs{{"claude", "claude"}, {"opencode", ""}}));
    toggle_agent(choice, 0);
    CHECK((slots(choice) == Pairs{{"opencode", "claude"}}));
    toggle_agent(choice, 2);
    toggle_agent(choice, static_cast<int>(kHarnesses.size()));
    CHECK((slots(choice) == Pairs{{"", ""}}));
}

// The pages list only the chosen harnesses' sessions, in the snapshot's order (a harness the
// protocol does not name counts as "other"), and the chosen usage in the choice's order; a wait of
// any harness still takes the screen over (HUD-081).
void the_pages_show_only_the_chosen()
{
    const Snapshot snapshot = fixture("sessions-and-quota.json");  // claude, codex, goose, other
    AgentChoice choice;
    CHECK(shows_harness(choice, "claude") && !shows_harness(choice, "goose") && !shows_harness(choice, "zed"));
    toggle_agent(choice, 0);  // claude off
    toggle_agent(choice, 4);  // goose on
    toggle_agent(choice, static_cast<int>(kHarnesses.size()));  // claude's usage off
    const Snapshot shown = shown_snapshot(snapshot, choice);
    CHECK(shown.sessions.size() == 2);
    if (shown.sessions.size() == 2) CHECK(shown.sessions[0].harness == "codex" && shown.sessions[1].harness == "goose");
    CHECK(shown.usage.size() == 1 && shown.usage[0].agent == "codex");
    CHECK(shown.rev == snapshot.rev && shown.more == snapshot.more && shown.now == snapshot.now);
    AgentChoice others;
    toggle_agent(others, 1);
    toggle_agent(others, 6);  // other on
    CHECK(shows_harness(others, "zed") && shows_harness(others, "other"));
    // The usage in the choice's order, not the snapshot's: codex's first when it comes first.
    AgentChoice reversed;
    toggle_agent(reversed, static_cast<int>(kHarnesses.size()));
    learn_usage(reversed, usage_of({"gemini"}));
    toggle_agent(reversed, static_cast<int>(kHarnesses.size()) + 2);
    Snapshot three = snapshot;
    Quota gemini;
    gemini.agent = "gemini";
    three.usage.insert(three.usage.begin(), gemini);
    const Snapshot ordered = shown_snapshot(three, reversed);
    CHECK(ordered.usage.size() == 2);
    if (ordered.usage.size() == 2) CHECK(ordered.usage[0].agent == "codex" && ordered.usage[1].agent == "gemini");
    // The takeover reads the whole snapshot: Claude's wait, with Claude not chosen.
    HudState state;
    state.on_snapshot(snapshot, kNow);
    View view{Page::Dashboard, true};
    CHECK(screen_for(state, view) == Screen::NeedsYou);
}

// One agent block takes both blocks' room, in either orientation, and keeps clear of the clock and
// weather (HUD-081).
void one_agent_block_takes_both_blocks_room()
{
    for (Orientation orientation : {Orientation::Landscape, Orientation::Portrait}) {
        const Rect area{0, 0, frame_width(orientation), frame_height(orientation)};
        const DashboardLayout two = dashboard_layout(area, 2);
        const DashboardLayout one = dashboard_layout(area, 1);
        CHECK(one.second.w == 0 && one.second.h == 0);
        CHECK(one.first.x == two.first.x && one.first.y == two.first.y);
        CHECK(one.first.x + one.first.w == two.second.x + two.second.w);
        CHECK(one.first.y + one.first.h == two.second.y + two.second.h);
        CHECK(one.clock.x == two.clock.x && one.clock.y == two.clock.y && one.weather.w == two.weather.w);
    }
}

// The Dashboard, Agent's second view and Usage draw the chosen: Codex's and Goose's events with
// Claude's usage; and one block when one is chosen (HUD-081).
void the_pages_draw_the_chosen_agents()
{
    HudState state;
    state.on_snapshot(fixture("sessions-and-quota.json"), kNow);
    for (Orientation orientation : {Orientation::Landscape, Orientation::Portrait}) {
        const int w = frame_width(orientation);
        const int h = frame_height(orientation);
        Device device;
        toggle_agent(device.agents, 0);  // claude's events off
        toggle_agent(device.agents, 4);  // goose's on
        toggle_agent(device.agents, static_cast<int>(kHarnesses.size()) + 1);  // codex's usage off
        Device single = device;
        toggle_agent(single.agents, 4);
        Image two(w, h);
        Image one(w, h);
        render(two.canvas, state, View{Page::Dashboard}, Transport::Usb, kNow, Power{}, device);
        render(one.canvas, state, View{Page::Dashboard}, Transport::Usb, kNow, Power{}, single);
        two.save(std::string("dashboard-chosen-") + std::to_string(w));
        one.save(std::string("dashboard-one-") + std::to_string(w));
        CHECK(two.buffer != one.buffer);
        // One block: no divider between agent blocks across the top half (landscape) or between
        // the two agent rows (portrait).
        const DashboardLayout l = dashboard_layout(Rect{0, 0, w, h}, 2);
        if (w > h) {
            const int x = (l.first.x + l.first.w + l.second.x) / 2;
            CHECK(two.black(x, l.first.y + 20, 1, l.first.h - 40) > 0);
            CHECK(one.black(x - 1, l.first.y + 20, 3, l.first.h - 40) < l.first.h / 2);
        }
        Device halves = device;
        halves.prefs = change_both(halves.prefs, Page::Agent);
        Image agent(w, h);
        render(agent.canvas, state, View{Page::Agent}, Transport::Usb, kNow, Power{}, halves);
        agent.save(std::string("agent-chosen-") + std::to_string(w));
        CHECK(agent.black(0, kStatusBarHeight, w, h - kStatusBarHeight) > 1000);
    }
}

// Settings ends with DEBUG only in a debug build.
void settings_offers_debug_last_only_in_a_debug_build()
{
    Device device;
    CHECK(int(settings_lines(device, 0).size()) == kSettingItems);
    device.debug_menu = true;
    const std::vector<std::string> lines = settings_lines(device, kDebugItem);
    CHECK(int(lines.size()) == kSettingItems + 1);
    CHECK(line_at(lines, kDebugItem) == "> DEBUG" && line_at(lines, kPowerOffItem) == "  POWER OFF");
}

// DEBUG, the last item, opens the screen; UP and DOWN step its switches and BACK; OK changes one,
// BACK or OK held returns to Settings at DEBUG; leaving Settings closes it.
void debug_on_settings_opens_the_switches_and_back_returns()
{
    const HudState state = with_data();
    const int items = kSettingItems + 1;
    Nav nav;
    nav.set_debug_menu(true);
    open_from_home(nav, state, Page::Settings);
    nav.press(Button::Up, state, items);
    CHECK(nav.view(state).setting == kDebugItem && nav.view(state).debug_menu);
    CHECK(nav.press(Button::Ok, state, items) == Action::None);
    CHECK(nav.view(state).debug_screen && nav.view(state).switch_item == 0);
    CHECK(screen_for(state, nav.view(state)) == Screen::Switches);
    nav.press(Button::Down, state, items);
    CHECK(nav.press(Button::Ok, state, items) == Action::ChangeSwitch);
    CHECK(nav.view(state).switch_item == kWeatherSwitch && nav.view(state).debug_screen);
    nav.press(Button::Up, state, items);
    nav.press(Button::Up, state, items);
    CHECK(nav.view(state).switch_item == kSwitchBack);
    CHECK(nav.press(Button::Ok, state, items) == Action::None);
    CHECK(!nav.view(state).debug_screen && nav.page() == Page::Settings && nav.view(state).setting == kDebugItem);
    nav.press(Button::Ok, state, items);
    nav.press(Button::LongOk, state, items);
    CHECK(!nav.view(state).debug_screen && nav.page() == Page::Settings);
    nav.press(Button::Ok, state, items);
    nav.show(Page::Clock);
    nav.show(Page::Settings);
    CHECK(!nav.view(state).debug_screen);
}

// On the DEBUG screen a tap changes the switch it hits or goes BACK; elsewhere nothing.
void taps_on_the_debug_screen_change_a_switch_or_go_back()
{
    const HudState state = with_data();
    const int items = kSettingItems + 1;
    Nav nav;
    nav.set_debug_menu(true);
    open_from_home(nav, state, Page::Settings);
    CHECK(nav.tap(kDebugItem, state, items) == Action::None);
    CHECK(nav.view(state).debug_screen);
    CHECK(nav.tap(kSaveSwitch, state, items) == Action::ChangeSwitch);
    CHECK(nav.view(state).switch_item == kSaveSwitch);
    CHECK(nav.tap(-1, state, items) == Action::None && nav.tap(kSwitchEntries, state, items) == Action::None);
    CHECK(nav.tap(kSwitchBack, state, items) == Action::None);
    CHECK(!nav.view(state).debug_screen);
}

// In a debug build the bottom row holds three buttons, DEBUG at the right; the DEBUG screen draws
// its switches in Settings' rows and BACK below them; a tap hits what it lands on; inside the frame
// in both orientations.
void the_debug_button_and_screen_take_taps_where_drawn()
{
    HudState state;
    state.on_snapshot(fixture("sessions-and-quota.json"), kNow);
    Device device;
    device.debug_menu = true;
    for (Orientation orientation : {Orientation::Landscape, Orientation::Portrait}) {
        const int w = frame_width(orientation);
        const int h = frame_height(orientation);
        const Rect area{0, 0, w, h};
        View settings{Page::Settings, false, kDebugItem};
        settings.debug_menu = true;
        const Rect last = settings_row(area, kSettingRows - 1);
        for (int i = 0; i < 3; ++i) {
            const Rect button = settings_button(area, i, 3);
            CHECK(button.w > 0 && inside(button, area) && button.y > last.y + last.h);
            if (i > 0) CHECK(settings_button(area, i - 1, 3).x + settings_button(area, i - 1, 3).w < button.x);
            CHECK(tap_target(settings, area, button.x + button.w / 2, button.y + button.h / 2) == kSleepItem + i);
        }
        Image page(w, h);
        render(page.canvas, state, settings, Transport::Usb, kNow, {}, device);
        page.save(w > h ? "settings-debug" : "settings-debug-portrait");
        const Rect debug = settings_button(area, 2, 3);
        CHECK(page.black(debug.x, debug.y, debug.w, debug.h) > debug.w * debug.h / 2);  // selected: dark

        View screen = settings;
        screen.debug_screen = true;
        screen.switch_item = kSaveSwitch;
        CHECK(screen_for(state, screen) == Screen::Switches);
        for (int i = 0; i < kSwitchBack; ++i) {
            const Rect row = settings_row(area, i, kSwitchBack);
            CHECK(tap_target(screen, area, row.x + 4, row.y + row.h / 2) == i);
        }
        const Rect back = settings_button(area, 0, 1);
        CHECK(inside(back, area) && back.y > last.y + last.h);
        CHECK(tap_target(screen, area, back.x + back.w / 2, back.y + back.h / 2) == kSwitchBack);
        CHECK(tap_target(screen, area, back.x + 4, back.y - 1) == -1);  // within its border (HUD-070)
        CHECK(tap_target(screen, area, back.x + 4, back.y + back.h) == -1);
        Image switches(w, h);
        render(switches.canvas, state, screen, Transport::Usb, kNow, {}, device);
        switches.save(w > h ? "debug-switches" : "debug-switches-portrait");
        CHECK(switches.only_black_and_white());
        CHECK(switches.buffer != page.buffer);
        const Rect save = settings_row(area, kSaveSwitch, kSwitchBack);
        CHECK(switches.black(save.x, save.y, save.w, save.h) > save.w * save.h / 2);  // selected: dark
        CHECK(switches.black(back.x, back.y, back.w, back.h) > 0);
    }
}

// WI-FI SAVE overrides how the radio sleeps: AUTO by the power (HUD-043), MIN every beacon, NONE
// awake.
void wifi_save_overrides_the_radios_power_save()
{
    CHECK(wifi_sleep(true, WifiSave::Auto) == WifiSleep::EveryBeacon);
    CHECK(wifi_sleep(false, WifiSave::Auto) == WifiSleep::ListenInterval);
    CHECK(wifi_sleep(false, WifiSave::Min) == WifiSleep::EveryBeacon);
    CHECK(wifi_sleep(true, WifiSave::Min) == WifiSleep::EveryBeacon);
    CHECK(wifi_sleep(false, WifiSave::None) == WifiSleep::Awake);
    CHECK(wifi_sleep(true, WifiSave::None) == WifiSleep::Awake);
}

void the_off_label_names_the_time_it_switched_off()
{
    CHECK(off_label(WallTime{12 * 3600 + 34 * 60, 0}) == "OFF SINCE 12:34");
    CHECK(off_label(std::nullopt) == "OFF");
}

// The buttons share one row at the bottom, under the items, SLEEP at the left; a tap on each hits
// it; the one selected is dark; in both orientations.
void the_settings_buttons_sit_in_one_row_at_the_bottom()
{
    HudState state;
    state.on_snapshot(fixture("sessions-and-quota.json"), kNow);
    for (Orientation orientation : {Orientation::Landscape, Orientation::Portrait}) {
        const int w = frame_width(orientation);
        const int h = frame_height(orientation);
        const Rect area{0, 0, w, h};
        const Rect sleep = settings_button(area, 0);
        const Rect off = settings_button(area, 1);
        const Rect last = settings_row(area, kSettingRows - 1);
        CHECK(sleep.w > 0 && sleep.h > 0 && inside(sleep, area) && inside(off, area));
        CHECK(sleep.y == off.y && sleep.x + sleep.w < off.x);
        CHECK(sleep.y > last.y + last.h);
        const View view{Page::Settings};
        CHECK(tap_target(view, area, sleep.x + sleep.w / 2, sleep.y + sleep.h / 2) == kSleepItem);
        CHECK(tap_target(view, area, off.x + off.w / 2, off.y + off.h / 2) == kPowerOffItem);
        CHECK(tap_target(view, area, last.x + 4, last.y + last.h / 2) == kSettingRows - 1);
        // A button takes taps within its border only (HUD-070, replacing HUD-049's wider zones):
        // its corners count, a pixel outside on any side does not.
        for (const auto &[button, item] : {std::pair{sleep, kSleepItem}, std::pair{off, kPowerOffItem}}) {
            CHECK(tap_target(view, area, button.x, button.y) == item);
            CHECK(tap_target(view, area, button.x + button.w - 1, button.y + button.h - 1) == item);
            CHECK(tap_target(view, area, button.x + 4, button.y - 1) == -1);
            CHECK(tap_target(view, area, button.x + 4, button.y + button.h) == -1);
            CHECK(tap_target(view, area, button.x - 1, button.y + 4) == -1);
            CHECK(tap_target(view, area, button.x + button.w, button.y + 4) == -1);
        }
        CHECK(tap_target(view, area, sleep.x + 4, h - 1) == -1);
        Image plain(w, h);
        Image selected(w, h);
        render(plain.canvas, state, View{Page::Settings, false, 0}, Transport::Usb, kNow);
        render(selected.canvas, state, View{Page::Settings, false, kPowerOffItem}, Transport::Usb, kNow);
        selected.save(orientation == Orientation::Landscape ? "settings-buttons-landscape"
                                                            : "settings-buttons-portrait");
        CHECK(plain.black(off.x, off.y, off.w, off.h) > 0);
        CHECK(selected.black(off.x, off.y, off.w, off.h) > off.w * off.h / 2);
        CHECK(plain.black(sleep.x, sleep.y, sleep.w, sleep.h) == selected.black(sleep.x, sleep.y, sleep.w, sleep.h));
    }
}

// Switching off, the status bar says OFF SINCE where SLEEPING SINCE would be.
void the_status_bar_says_off_when_switching_off()
{
    HudState state;
    state.on_snapshot(fixture("empty.json"), kNow);
    Device asleep;
    asleep.asleep = true;
    Device off;
    off.off = true;
    Image a;
    Image b;
    Image awake;
    render(a.canvas, state, View{Page::Home}, Transport::WiFi, kNow, Power{80, false}, asleep);
    render(b.canvas, state, View{Page::Home}, Transport::WiFi, kNow, Power{80, false}, off);
    render(awake.canvas, state, View{Page::Home}, Transport::WiFi, kNow, Power{80, false}, Device{});
    CHECK(!same(a, b, kWidth / 2 - 120, 0, 240, kStatusBarHeight - 4));
    CHECK(!same(awake, b, kWidth / 2 - 120, 0, 240, kStatusBarHeight - 4));
    CHECK(same(a, b, 0, kStatusBarHeight, kWidth, kHeight - kStatusBarHeight));
}

// A wake from deep sleep resumes the page it fell asleep on (HUD-049); the orientation is the
// accelerometer's (HUD-074).
void a_wake_resumes_the_page()
{
    const Page pages[] = {Page::Home,  Page::Agent,   Page::Dashboard, Page::Sessions, Page::Quota,
                          Page::Clock, Page::Weather, Page::Settings,  Page::About};
    for (Page page : pages) {
        const auto back = decode_resume(encode_resume(Resume{page}));
        CHECK(back && back->page == page);
    }
    // RTC memory after a power cycle holds anything.
    CHECK(!decode_resume(0));
    CHECK(!decode_resume(0xFFFFFFFFu));
    CHECK(!decode_resume(encode_resume(Resume{Page::About}) + 0x10));
}

// --- joining a network from the device (HUD-035) ---------------------------------------------

// The index of the key that types `c`, or of the first key of `kind`; -1 when none.
int key_at(const Keyboard &keyboard, KeyKind kind, char c = 0)
{
    const std::vector<Key> keys = keyboard_keys(keyboard);
    for (size_t i = 0; i < keys.size(); ++i) {
        if (keys[i].kind == kind && (kind != KeyKind::Char || keys[i].c == c)) return static_cast<int>(i);
    }
    return -1;
}

KeyResult type_key(Keyboard &keyboard, KeyKind kind, char c = 0)
{
    const int at = key_at(keyboard, kind, c);
    CHECK(at >= 0);
    return at >= 0 ? press_key(keyboard, at) : KeyResult::None;
}

void the_keyboard_types_with_a_one_letter_shift_and_symbols()
{
    Keyboard kb;
    CHECK(keyboard_keys(kb).size() == 41);
    type_key(kb, KeyKind::Char, 'q');
    type_key(kb, KeyKind::Shift);
    const int a = key_at(kb, KeyKind::Char, 'a');
    CHECK(a >= 0 && key_label(keyboard_keys(kb)[static_cast<size_t>(a)], kb) == "A");
    type_key(kb, KeyKind::Char, 'a');
    type_key(kb, KeyKind::Char, 'b');
    type_key(kb, KeyKind::Char, '7');
    CHECK(kb.typed == "qAb7");
    type_key(kb, KeyKind::Symbols);
    // The selection stays on the key that switches back.
    CHECK(kb.key == key_at(kb, KeyKind::Symbols));
    CHECK(key_at(kb, KeyKind::Char, 'q') < 0);
    type_key(kb, KeyKind::Char, '!');
    type_key(kb, KeyKind::Char, '"');
    type_key(kb, KeyKind::Char, '`');
    type_key(kb, KeyKind::Space);
    type_key(kb, KeyKind::Delete);
    type_key(kb, KeyKind::Symbols);
    CHECK(kb.typed == "qAb7!\"`");
    CHECK(key_at(kb, KeyKind::Char, 'z') >= 0);
    CHECK(press_key(kb, back_index(kb)) == KeyResult::Back);
}

void every_printable_character_can_be_typed()
{
    std::string all;
    for (bool symbols : {false, true}) {
        Keyboard kb;
        kb.symbols = symbols;
        for (const Key &key : keyboard_keys(kb)) {
            if (key.kind == KeyKind::Char) all += key.c;
        }
    }
    for (char c = '!'; c <= '~'; ++c) {
        if (c >= 'A' && c <= 'Z') continue;  // with SHIFT
        CHECK(all.find(c) != std::string::npos);
    }
}

void join_takes_8_to_63_characters()
{
    Keyboard kb;
    for (int i = 0; i < 7; ++i) type_key(kb, KeyKind::Char, 'x');
    CHECK(type_key(kb, KeyKind::Join) == KeyResult::None);
    type_key(kb, KeyKind::Char, 'y');
    CHECK(type_key(kb, KeyKind::Join) == KeyResult::Join);
    for (int i = 0; i < 70; ++i) type_key(kb, KeyKind::Char, 'z');
    CHECK(kb.typed.size() == kMaxPassword);
    CHECK(type_key(kb, KeyKind::Join) == KeyResult::Join);
}

void the_password_shows_only_its_last_character_until_the_next_key()
{
    Keyboard kb;
    type_key(kb, KeyKind::Char, 'a');
    type_key(kb, KeyKind::Char, 'b');
    type_key(kb, KeyKind::Char, 'c');
    CHECK(masked(kb) == "**c");
    type_key(kb, KeyKind::Shift);
    CHECK(masked(kb) == "***");
    type_key(kb, KeyKind::Delete);
    CHECK(masked(kb) == "**");
    // Moving wraps both ways.
    kb.key = 0;
    move_key(kb, -1);
    CHECK(kb.key == back_index(kb));
    move_key(kb, 1);
    CHECK(kb.key == 0);
    // CLEAR beside the field empties it (HUD-037).
    CHECK(clear_index(kb) == static_cast<int>(keyboard_keys(kb).size()));
    CHECK(press_key(kb, clear_index(kb)) == KeyResult::Clear && kb.typed.empty());
}

void the_wifi_list_marks_saved_and_open_networks_strongest_first()
{
    Networks n;
    n.save("Home", "password1", kUrlA);
    const std::vector<Heard> heard = {{"Cafe", -70, true},  {"Home", -80, false}, {"", -20, true},
                                      {"Home", -50, false}, {"A", -90, false},    {"B", -91, false},
                                      {"C", -92, false},    {"D", -93, false},    {"E", -94, false}};
    const std::vector<Listed> list = wifi_list(n, heard);
    CHECK(list.size() == kMaxListed);
    if (list.size() < 2) return;
    CHECK(list[0].ssid == "Home" && list[0].rssi == -50 && list[0].saved && !list[0].open);
    CHECK(list[1].ssid == "Cafe" && list[1].open && !list[1].saved);
    CHECK(list.back().ssid == "D");
    CHECK(signal_bars(-50) == 4 && signal_bars(-60) == 3 && signal_bars(-70) == 2 &&
          signal_bars(-80) == 1 && signal_bars(-95) == 0);
}

// Opens the Wi-Fi screen from Settings.
Action open_wifi(Nav &nav, const HudState &state)
{
    open_from_home(nav, state, Page::Settings);
    for (int i = 0; i < kSettingItems && nav.view(state).setting != kWifiItem; ++i) {
        nav.press(Button::Down, state, kSettingItems);
    }
    return nav.press(Button::Ok, state, kSettingItems);
}

std::vector<Listed> some_networks()
{
    return {{"Home", -50, false, true}, {"Cafe", -60, true, false}, {"Office", -70, false, false}};
}

void ok_on_wifi_scans_and_a_saved_or_open_network_joins_at_once()
{
    const HudState state = with_data();
    Nav nav;
    CHECK(open_wifi(nav, state) == Action::ScanWifi);
    CHECK(nav.view(state).wifi == WifiStep::List && nav.view(state).scanning);
    nav.on_wifi_scan(some_networks());
    CHECK(!nav.view(state).scanning && nav.view(state).heard.size() == 3);
    CHECK(nav.press(Button::Ok, state, kSettingItems) == Action::JoinWifi);
    View v = nav.view(state);
    CHECK(v.wifi == WifiStep::Joining && v.wifi_ssid == "Home" && !v.with_password);
    nav.on_wifi_join(true);
    CHECK(nav.view(state).wifi == WifiStep::Result && nav.view(state).joined);
    nav.press(Button::Ok, state, kSettingItems);
    CHECK(nav.view(state).wifi == WifiStep::Off && nav.page() == Page::Settings);
    // An open network by a tap.
    open_wifi(nav, state);
    nav.on_wifi_scan(some_networks());
    CHECK(nav.tap(1, state, kSettingItems) == Action::JoinWifi);
    CHECK(nav.view(state).wifi_ssid == "Cafe" && !nav.view(state).with_password);
}

void a_locked_network_asks_for_its_password_and_a_failed_join_offers_the_way_back()
{
    const HudState state = with_data();
    Nav nav;
    open_wifi(nav, state);
    nav.on_wifi_scan(some_networks());
    nav.press(Button::Down, state, kSettingItems);
    nav.press(Button::Down, state, kSettingItems);
    CHECK(nav.press(Button::Ok, state, kSettingItems) == Action::None);
    CHECK(nav.view(state).wifi == WifiStep::Keys && nav.view(state).wifi_ssid == "Office");
    Keyboard kb = nav.view(state).keyboard;
    const int x = key_at(kb, KeyKind::Char, 'x');
    for (int i = 0; i < 8; ++i) CHECK(nav.tap(x, state, kSettingItems) == Action::None);
    CHECK(nav.tap(clear_index(kb), state, kSettingItems) == Action::None);
    CHECK(nav.view(state).wifi == WifiStep::Keys && nav.view(state).keyboard.typed.empty());
    for (int i = 0; i < 8; ++i) nav.tap(x, state, kSettingItems);
    CHECK(nav.tap(key_at(kb, KeyKind::Join), state, kSettingItems) == Action::JoinWifi);
    View v = nav.view(state);
    CHECK(v.wifi == WifiStep::Joining && v.with_password && v.keyboard.typed == "xxxxxxxx");
    // Buttons wait for the join.
    CHECK(nav.press(Button::Ok, state, kSettingItems) == Action::None);
    nav.on_wifi_join(false);
    CHECK(nav.view(state).wifi == WifiStep::Result && !nav.view(state).joined);
    CHECK(nav.tap(kTryAgain, state, kSettingItems) == Action::JoinWifi);
    nav.on_wifi_join(false);
    CHECK(nav.tap(kPassword, state, kSettingItems) == Action::None);
    CHECK(nav.view(state).wifi == WifiStep::Keys && nav.view(state).keyboard.typed.empty());
    // BACK beside the field goes back to the list, as OK held does.
    CHECK(nav.tap(back_index(kb), state, kSettingItems) == Action::None);
    CHECK(nav.view(state).wifi == WifiStep::List);
    // BACK and SCAN AGAIN follow the networks.
    CHECK(nav.tap(4, state, kSettingItems) == Action::ScanWifi);
    CHECK(nav.view(state).heard.empty() && nav.view(state).scanning);
    nav.on_wifi_scan(some_networks());
    CHECK(nav.tap(3, state, kSettingItems) == Action::None);
    CHECK(nav.view(state).wifi == WifiStep::Off && nav.page() == Page::Settings);
}

void the_wifi_item_names_the_network_joined()
{
    const HudState state = with_data();
    Device device;
    CHECK(settings_lines(device, 0)[kWifiItem] == "  WI-FI: NONE SAVED");
    device.provisioned = true;
    CHECK(settings_lines(device, 0)[kWifiItem] == "  WI-FI: NOT JOINED");
    device.wifi_joined = "Home";
    CHECK(settings_lines(device, kWifiItem)[kWifiItem] == "> WI-FI: Home");
}

// A tap on Settings acts on the item it hits, not on the one selected; a tap beside the items does
// nothing (HUD-036).
void a_tap_on_settings_acts_on_the_item_it_hits()
{
    const HudState state = with_data();
    for (Orientation orientation : {Orientation::Landscape, Orientation::Portrait}) {
        const Rect area{0, 0, frame_width(orientation), frame_height(orientation)};
        Nav nav;
        open_from_home(nav, state, Page::Settings);
        const View view = nav.view(state);
        for (int i = 0; i < kSettingRows; ++i) {
            const Rect r = settings_row(area, i);
            CHECK(r.h > 30 && inside(r, area) && r.y >= kStatusBarHeight);
            CHECK(tap_target(view, area, r.x + r.w / 2, r.y + r.h / 2) == i);
            for (int j = 0; j < i; ++j) CHECK(!overlaps(r, settings_row(area, j)));
            // The SLEEP and POWER OFF buttons below stay clear of every row (HUD-049).
            for (int j = 0; j < 2; ++j) CHECK(!overlaps(r, settings_button(area, j)));
        }
        const Rect mascots = settings_row(area, 1);
        CHECK(nav.tap(tap_target(view, area, mascots.x + 4, mascots.y + 4), state, kSettingItems) ==
              Action::ChangeSetting);
        CHECK(nav.view(state).setting == 1);
        CHECK(nav.tap(-1, state, kSettingItems) == Action::None);
        CHECK(nav.tap(kWifiItem, state, kSettingItems) == Action::ScanWifi);
    }
}

// The Wi-Fi screen's rows and keys stay inside the page, apart, and taps hit them, in both
// orientations and both layouts of the keyboard.
void taps_hit_the_wifi_rows_and_keys()
{
    const HudState state = with_data();
    for (Orientation orientation : {Orientation::Landscape, Orientation::Portrait}) {
        const Rect area{0, 0, frame_width(orientation), frame_height(orientation)};
        Nav nav;
        open_wifi(nav, state);
        nav.on_wifi_scan(some_networks());
        View view = nav.view(state);
        const int listed = static_cast<int>(view.heard.size());
        std::vector<Rect> placed;
        for (int i = 0; i < listed + kListExtra; ++i) {
            const Rect r = i < listed ? wifi_row(area, i) : wifi_button(area, i - listed);
            CHECK(r.h > 30 && inside(r, area) && r.y >= kStatusBarHeight);
            CHECK(tap_target(view, area, r.x + r.w / 2, r.y + r.h / 2) == i);
            for (const Rect &other : placed) CHECK(!overlaps(r, other));
            placed.push_back(r);
        }
        // Even a full list leaves the buttons apart.
        CHECK(!overlaps(wifi_row(area, static_cast<int>(kMaxListed) - 1), wifi_button(area, 0)));
        const Rect office = wifi_row(area, 2);
        nav.tap(tap_target(view, area, office.x + 4, office.y + 4), state, kSettingItems);
        CHECK(nav.view(state).wifi == WifiStep::Keys);
        for (bool symbols : {false, true}) {
            Keyboard kb;
            kb.symbols = symbols;
            view = nav.view(state);
            view.keyboard = kb;
            const int keys = static_cast<int>(keyboard_keys(kb).size());
            for (int i = 0; i < keys; ++i) {
                const Rect k = keyboard_key(area, kb, i);
                CHECK(k.w > 30 && k.h > 30 && inside(k, area) && k.y >= kStatusBarHeight + 100);
                CHECK(tap_target(view, area, k.x + k.w / 2, k.y + k.h / 2) == i);
                for (int j = 0; j < i; ++j) CHECK(!overlaps(k, keyboard_key(area, kb, j)));
                CHECK(!overlaps(k, keyboard_button(area, 0)) && !overlaps(k, keyboard_button(area, 1)));
            }
        }
        const Rect back = keyboard_button(area, 1);
        CHECK(tap_target(view, area, back.x + back.w / 2, back.y + back.h / 2) == back_index(view.keyboard));
    }
}

// Each step of the Wi-Fi screen draws in black and white; the password is drawn as stars only, so
// two passwords of one length look the same once the last character is hidden.
void the_wifi_screen_draws_each_step_without_the_password()
{
    const HudState state = with_data();
    for (Orientation orientation : {Orientation::Landscape, Orientation::Portrait}) {
        const int w = frame_width(orientation);
        const int h = frame_height(orientation);
        const std::string size = std::to_string(w);
        Device device;
        device.provisioned = true;
        Nav nav;
        open_wifi(nav, state);
        Image scanning(w, h);
        render(scanning.canvas, state, nav.view(state), Transport::Usb, kNow, Power{}, device);
        nav.on_wifi_scan(some_networks());
        Image list(w, h);
        render(list.canvas, state, nav.view(state), Transport::Usb, kNow, Power{}, device);
        list.save("wifi-list-" + size);
        CHECK(list.only_black_and_white() && list.buffer != scanning.buffer);
        View view = nav.view(state);
        view.wifi = WifiStep::Keys;
        view.wifi_ssid = "Office";
        view.keyboard.typed = "secret-one";
        Image one(w, h);
        render(one.canvas, state, view, Transport::Usb, kNow, Power{}, device);
        view.keyboard.typed = "public-two";
        Image two(w, h);
        render(two.canvas, state, view, Transport::Usb, kNow, Power{}, device);
        CHECK(one.buffer == two.buffer);
        view.keyboard.reveal = true;
        view.keyboard.shift = true;
        Image keys(w, h);
        render(keys.canvas, state, view, Transport::Usb, kNow, Power{}, device);
        keys.save("wifi-keys-" + size);
        CHECK(keys.only_black_and_white() && keys.buffer != two.buffer);
        view.keyboard.symbols = true;
        Image symbols(w, h);
        render(symbols.canvas, state, view, Transport::Usb, kNow, Power{}, device);
        symbols.save("wifi-symbols-" + size);
        view.wifi = WifiStep::Result;
        view.joined = false;
        Image failed(w, h);
        render(failed.canvas, state, view, Transport::Usb, kNow, Power{}, device);
        failed.save("wifi-failed-" + size);
        view.joined = true;
        Image joined(w, h);
        render(joined.canvas, state, view, Transport::Usb, kNow, Power{}, device);
        joined.save("wifi-joined-" + size);
        CHECK(failed.only_black_and_white() && joined.only_black_and_white() && failed.buffer != joined.buffer);
        Image settings(w, h);
        device.wifi_joined = "Office";
        render(settings.canvas, state, View{Page::Settings, false, kWifiItem}, Transport::Usb, kNow, Power{}, device);
        settings.save("wifi-settings-" + size);
    }
}

// The display loop's mark (HUD-066): after the watchdog restarts the device, the next start says
// in which stage the loop stood and since when, in the debug log's milliseconds.
void the_watchdog_line_names_the_stage_the_loop_stood_in()
{
    LoopMark mark{};
    mark_stage(mark, LoopStage::Wait, 1200);
    mark_stage(mark, LoopStage::Draw, 63021);
    CHECK(watchdog_line(mark) == "watchdog: stuck in draw at 63021 ms");
    mark_stage(mark, LoopStage::Power, 70000);
    CHECK(watchdog_line(mark) == "watchdog: stuck in power at 70000 ms");
}

// A mark that is not ours (RTC memory after a power loss), damaged, or cleared names no stage.
void a_missing_or_damaged_mark_names_no_stage()
{
    LoopMark garbage;
    std::memset(&garbage, 0xA5, sizeof garbage);
    CHECK(watchdog_line(garbage) == "watchdog: stage unknown");
    LoopMark mark{};
    mark_stage(mark, LoopStage::Event, 5000);
    mark.since_ms ^= 1;
    CHECK(watchdog_line(mark) == "watchdog: stage unknown");
    mark_stage(mark, LoopStage::Event, 5000);
    clear_mark(mark);
    CHECK(watchdog_line(mark) == "watchdog: stage unknown");
}

// Each new peak of the main task's stack goes into the debug log once; lower or equal readings
// add nothing (HUD-066).
void the_stack_peak_is_logged_only_when_it_rises()
{
    StackPeak peak(16384);
    CHECK(peak.take(3000) == "stack: main peak 3000 of 16384 bytes");
    CHECK(peak.take(3000).empty());
    CHECK(peak.take(2500).empty());
    CHECK(peak.take(5120) == "stack: main peak 5120 of 16384 bytes");
    CHECK(peak.take(4000).empty());
}

// After an event the loop redraws for at most one cause; when several hold, the later one in the
// tail's order wins, as each overwrote the one before: turn, room, minute, timer, power, disarm,
// sleep (HUD-068).
// The cause as text, "" for none.
std::string cause_of(const RedrawInput &input)
{
    const std::optional<const char *> cause = redraw_cause(input);
    return cause ? std::string(*cause) : std::string();
}

void the_redraw_cause_takes_the_latest_of_those_that_hold()
{
    RedrawInput quiet;
    quiet.utc = 600;
    quiet.minute_shown = 10;
    CHECK(cause_of(quiet).empty());
    RedrawInput all = quiet;
    all.turned = all.room_changed = all.cable_changed = all.disarmed = all.falls_asleep = true;
    all.utc = 660;
    all.since_drawn_ms = kTimerRedrawMs;
    CHECK(cause_of(all) == "sleep");
    all.falls_asleep = false;
    CHECK(cause_of(all) == "disarm");
    all.disarmed = false;
    CHECK(cause_of(all) == "power");
    all.cable_changed = false;
    all.utc.reset();  // without a clock the timer redraws
    CHECK(cause_of(all) == "timer");
    all.since_drawn_ms = 0;
    all.utc = 660;
    CHECK(cause_of(all) == "minute");
    all.minute_on = false;
    CHECK(cause_of(all) == "room");
    all.room_changed = false;
    CHECK(cause_of(all) == "turn");
}

// A new minute redraws only with a clock and the MINUTE switch on; the same minute does not.
void a_new_minute_redraws_only_with_a_clock_and_the_switch_on()
{
    RedrawInput input;
    input.utc = 659;
    input.minute_shown = 10;
    CHECK(cause_of(input).empty());
    input.utc = 660;
    CHECK(cause_of(input) == "minute");
    input.minute_on = false;
    CHECK(cause_of(input).empty());
}

// The room's reading changes the Weather page only as drawn: 0.1 degree, 1 % (HUD-068).
void the_room_reading_changes_only_as_the_page_shows_it()
{
    const Indoor was{21.04, 40.4};
    CHECK(indoor_changed(std::nullopt, was));
    CHECK(!indoor_changed(was, Indoor{21.0, 40.0}));
    CHECK(indoor_changed(was, Indoor{21.06, 40.4}));
    CHECK(indoor_changed(was, Indoor{21.04, 40.6}));
}

// The loop waits the accelerometer's poll with one, else the timer redraw, and with a clock and the
// MINUTE switch no later than 20 ms past the next minute (HUD-068).
void the_loop_waits_for_the_poll_or_the_next_minute()
{
    CHECK(loop_wait_ms(false, 100, std::nullopt, true) == kTimerRedrawMs);
    CHECK(loop_wait_ms(true, 500, std::nullopt, true) == 500);
    CHECK(loop_wait_ms(false, 100, 59, true) == 1'020);   // one second before the minute
    CHECK(loop_wait_ms(true, 2'000, 59, true) == 1'020);
    CHECK(loop_wait_ms(true, 100, 59, true) == 100);
    CHECK(loop_wait_ms(false, 100, 59, false) == kTimerRedrawMs);  // MINUTE off
    CHECK(loop_wait_ms(false, 100, 60, true) == kTimerRedrawMs);   // a minute away: the timer first
}

// The clock follows the host's: the RTC is written when the kept time is unknown or more than two
// seconds off, the UTC offset saved when it changed; nothing before a snapshot (HUD-068).
void the_clock_follows_the_host_beyond_two_seconds()
{
    const auto sync = [](std::optional<int64_t> kept, std::optional<int64_t> host, std::optional<int> offset,
                         std::optional<int> saved) {
        const ClockSync s = clock_sync(kept, host, offset, saved);
        return std::string(s.set_rtc ? "rtc" : "-") + (s.save_offset ? "+offset" : "");
    };
    CHECK(sync(1000, 1002, 60, 60) == "-");
    CHECK(sync(1000, 998, 60, 60) == "-");
    CHECK(sync(1000, 1003, 60, 60) == "rtc");
    CHECK(sync(1000, 997, 60, 60) == "rtc");
    CHECK(sync(std::nullopt, 1000, 60, 60) == "rtc");
    CHECK(sync(1000, 1000, 120, 60) == "-+offset");
    CHECK(sync(1000, 1000, 120, std::nullopt) == "-+offset");
    CHECK(sync(1000, 1000, std::nullopt, 60) == "-");
    CHECK(sync(1000, std::nullopt, 120, 60) == "-");  // no snapshot: nothing
}

// A city search: without Wi-Fi it fails at once, a busy worker turns it down, else it runs with the
// last cities cleared; its reply lists the cities or says why it failed (HUD-068).
void a_city_search_starts_fails_or_lists_cities()
{
    WeatherState state;
    on_search(state, SearchStart::NoWifi);
    CHECK(state.search == SearchStatus::Failed && state.search_problem == "NO WI-FI");
    on_search(state, SearchStart::Busy);
    CHECK(state.search == SearchStatus::Failed && state.search_problem == "BUSY, TRY AGAIN");
    state.found = {City{"OLD", "", "", 0, 0}};
    on_search(state, SearchStart::Started);
    CHECK(state.search == SearchStatus::Searching && state.found.empty());
    on_search_reply(state, true, {City{"WARSAW", "", "PL", 52.2, 21.0}}, "");
    CHECK(state.search == SearchStatus::Found && state.found.size() == 1);
    on_search_reply(state, false, {}, "NO NETWORK");
    CHECK(state.search == SearchStatus::Failed && state.found.empty() && state.search_problem == "NO NETWORK");
}

// Choosing a city sets it and drops the old forecast; a choice out of range sets nothing; either
// way the search is over. Clearing drops the city and its forecast (HUD-068).
void choosing_or_clearing_a_city_drops_the_old_forecast()
{
    WeatherState state;
    state.weather = Weather{};
    state.problem = "TIMEOUT";
    state.search = SearchStatus::Found;
    state.found = {City{"WARSAW", "", "PL", 52.2, 21.0}};
    CHECK(!choose_city(state, 1));
    CHECK(!state.city && state.weather && state.search == SearchStatus::Idle && state.found.empty());
    state.found = {City{"WARSAW", "", "PL", 52.2, 21.0}};
    const std::optional<City> chosen = choose_city(state, 0);
    CHECK(chosen && chosen->name == "WARSAW" && state.city && state.city->name == "WARSAW");
    CHECK(!state.weather && state.problem.empty() && state.found.empty());
    state.weather = Weather{};
    state.problem = "TIMEOUT";
    clear_city(state);
    CHECK(!state.city && !state.weather && state.problem.empty());
}

// A forecast replaces the one shown and clears the problem; a failure keeps it and says why.
void a_failed_forecast_keeps_the_one_shown()
{
    WeatherState state;
    Weather warm;
    warm.temperature = 21;
    on_forecast(state, true, warm, "", 5'000);
    CHECK(state.weather && state.weather->temperature == 21 && state.fetched_ms == 5'000 && state.problem.empty());
    on_forecast(state, false, std::nullopt, "TIMEOUT", 9'000);
    CHECK(state.weather && state.weather->temperature == 21 && state.fetched_ms == 5'000);
    CHECK(state.problem == "TIMEOUT");
}

// The page shown is kept by a stable code (HUD-072): each page has its own and comes back from it;
// a code this firmware does not know gives nothing, so the device opens Home.
void a_kept_page_comes_back_from_its_code()
{
    std::set<std::string> codes;
    for (Page page : {Page::Home, Page::Agent, Page::Dashboard, Page::Sessions, Page::Quota, Page::Clock,
                      Page::Weather, Page::Settings, Page::About}) {
        const std::string code = page_code(page);
        CHECK(!code.empty() && codes.insert(code).second);
        CHECK(page_from_code(code) == page);
    }
    CHECK(!page_from_code("") && !page_from_code("radar") && !page_from_code("0"));
}

// The page is written once it stayed 10 s and differs from the one written; paging on starts over.
void the_page_is_written_once_it_stayed()
{
    PageKeeper keeper(Page::Home);
    CHECK(!keeper.due(Page::Home, 0));
    CHECK(!keeper.due(Page::Weather, 1'000));
    CHECK(!keeper.due(Page::Weather, 10'999));
    CHECK(keeper.due(Page::Weather, 11'000) == Page::Weather);
    keeper.written(Page::Weather);
    CHECK(!keeper.due(Page::Weather, 30'000));
    CHECK(!keeper.due(Page::Clock, 31'000));
    CHECK(!keeper.due(Page::Weather, 35'000));  // back before 10 s: nothing to write
    CHECK(!keeper.due(Page::Weather, 60'000));
    CHECK(!keeper.due(Page::Clock, 61'000));
    CHECK(!keeper.due(Page::Dashboard, 65'000));
    CHECK(!keeper.due(Page::Dashboard, 74'999));
    CHECK(keeper.due(Page::Dashboard, 75'000) == Page::Dashboard);
}

// --- Weather station (HUD-087) ------------------------------------------------------------------

// The mode is off by default, OK switches it, NVS keeps it beside the others, and its item comes
// right after ECO CHARGE.
void the_weather_station_is_a_setting_off_by_default()
{
    const Prefs defaults = decode_prefs(std::nullopt);
    CHECK(!defaults.station && !Prefs{}.station);
    CHECK(kStationItem == kEcoItem + 1 && kCityItem == kStationItem + 1 && kWifiItem == kCityItem + 1);
    const Prefs on = change_setting(Prefs{}, kStationItem);
    CHECK(on.station && on.eco && on.mascots && !on.click && on.sound == Volume::High);
    CHECK(!change_setting(on, kStationItem).station);
    CHECK(!change_setting(Prefs{}, kEcoItem).station);
    Prefs mixed = on;
    mixed.eco = false;
    mixed.sound = Volume::Low;
    mixed.click = true;
    const Prefs back = decode_prefs(encode_prefs(mixed));
    CHECK(back.station && !back.eco && back.sound == Volume::Low && back.click && back.mascots);
    CHECK(!decode_prefs(encode_prefs(Prefs{})).station);
    Device device;
    device.prefs = on;
    const auto lines = settings_lines(device, kStationItem);
    CHECK(int(lines.size()) == kSettingItems);
    CHECK(lines[kStationItem] == "> WEATHER STATION: ON");
    CHECK(lines[kEcoItem] == "  ECO CHARGE: ON");
    CHECK(lines[kCityItem] == "  CITY: NONE");
    CHECK(lines[kSleepItem] == "  SLEEP" && lines[kPowerOffItem] == "  POWER OFF");
}

// Active only when chosen and on battery; the cable ends it at once.
void the_weather_station_is_active_only_on_battery()
{
    Prefs prefs;
    CHECK(!station_active(prefs, false) && !station_active(prefs, true));
    prefs.station = true;
    CHECK(station_active(prefs, false));
    CHECK(!station_active(prefs, true));
}

// In the mode the forecast is asked for every hour; a failure is retried after 15 minutes,
// doubling up to an hour.
void the_weather_station_asks_for_the_forecast_hourly()
{
    constexpr int64_t kMinute = 60 * 1000;
    WeatherPoll poll;
    poll.on_success(0, true);
    CHECK(!poll.due(true, 60 * kMinute - 1) && poll.due(true, 60 * kMinute));
    int64_t t = 60 * kMinute;
    const int64_t waits[] = {15, 30, 60, 60};
    for (int64_t wait : waits) {
        poll.on_failure(t, true);
        CHECK(!poll.due(true, t + wait * kMinute - 1) && poll.due(true, t + wait * kMinute));
        t += wait * kMinute;
    }
    // Outside the mode, as before.
    poll.on_success(t);
    CHECK(poll.due(true, t + 30 * kMinute));
}

// The radio runs only while a forecast is wanted; joining that takes too long gives up once, and
// a join in time does not.
void the_weather_station_runs_the_radio_only_for_a_forecast()
{
    StationRadio radio;
    CHECK(radio.step(0, false, false) == RadioCall::Off);
    CHECK(radio.step(1'000, true, false) == RadioCall::On);
    CHECK(radio.step(1'000 + StationRadio::kJoinLimitMs - 1, true, false) == RadioCall::On);
    CHECK(radio.step(1'000 + StationRadio::kJoinLimitMs, true, false) == RadioCall::GiveUp);
    CHECK(radio.step(1'000 + StationRadio::kJoinLimitMs + 1, false, false) == RadioCall::Off);
    // Joined in time: on while the forecast is fetched, off after.
    CHECK(radio.step(200'000, true, false) == RadioCall::On);
    CHECK(radio.step(230'000, true, true) == RadioCall::On);
    CHECK(radio.step(200'000 + StationRadio::kJoinLimitMs + 10'000, true, true) == RadioCall::On);
    CHECK(radio.step(400'000, false, true) == RadioCall::Off);
    // The next forecast counts its join afresh.
    CHECK(radio.step(500'000, true, false) == RadioCall::On);
    CHECK(radio.step(500'000 + StationRadio::kJoinLimitMs - 1, true, false) == RadioCall::On);
}

// In the mode only Clock is redrawn each minute; outside it every page is.
void the_weather_station_redraws_each_minute_only_on_clock()
{
    for (Page page : kTiles) CHECK(minute_redraw(false, page));
    CHECK(minute_redraw(false, Page::Home));
    CHECK(minute_redraw(true, Page::Clock));
    for (Page page : {Page::Home, Page::Weather, Page::Sessions, Page::Settings, Page::About})
        CHECK(!minute_redraw(true, page));
    CHECK(room_every_ms(false) == 60'000 && room_every_ms(true) == 15 * 60'000);
    // Off Clock the loop then waits no longer for the next minute.
    CHECK(loop_wait_ms(false, 1'000, 59, minute_redraw(true, Page::Weather)) == kTimerRedrawMs);
    CHECK(loop_wait_ms(false, 1'000, 59, minute_redraw(true, Page::Clock)) < kTimerRedrawMs);
}

// The mode never asks aHerald, so no link is no fault there; a try that found no network is.
void the_weather_station_says_no_wifi_instead_of_no_link()
{
    CHECK(no_link_label(false, "") == "NO LINK");
    CHECK(no_link_label(false, kNoWifiProblem) == "NO LINK");
    CHECK(no_link_label(true, "").empty());
    CHECK(no_link_label(true, "HTTP 500").empty());
    CHECK(no_link_label(true, kNoWifiProblem) == "NO WI-FI");
}

// The status bar names the forecast's time; the waiting notice says the mode is on.
void the_weather_station_says_so_on_the_page()
{
    CHECK(station_label(std::nullopt) == "WEATHER --:--");
    CHECK(station_label(WallTime{9 * 3600 + 5 * 60, 60}) == "WEATHER 10:05");
    const auto plain = waiting_lines(false);
    const auto station = waiting_lines(true);
    CHECK(station.size() == plain.size() + 1);
    for (const std::string &line : plain) CHECK(line.find("WEATHER STATION") == std::string::npos);
    CHECK(!station.empty() && station.back().find("WEATHER STATION") != std::string::npos);
}

// The mode keeps the radio off by choice: no network in reach is no reason to sleep.
void the_weather_station_does_not_sleep_for_no_network()
{
    const View home{Page::Home};
    SleepRule rule;
    CHECK(!rule.due(10 * kSleepQuietMs, false, true, home, true));
    CHECK(rule.due(10 * kSleepQuietMs, false, true, home, false));
}

// Home's Clock tile shows no time in the mode, since only Clock is redrawn each minute; outside it
// the time shows as before (HUD-026).
void the_weather_station_leaves_the_time_off_home()
{
    size_t clock = 0;
    while (kTiles[clock] != Page::Clock) ++clock;
    Device device;
    device.clock.set(1'700'000'000, kNow);
    CHECK(!home_hints(HudState{}, Transport::None, device, kNow)[clock].empty());
    device.station = true;
    CHECK(home_hints(HudState{}, Transport::None, device, kNow)[clock].empty());
}

// In the mode without a snapshot only Sessions, Agent, Quota and the Dashboard wait for aHerald;
// every page is drawn inside the frame in both orientations, the status bar with WEATHER and the
// forecast's time.
void the_weather_station_pages_render_in_both_orientations()
{
    const HudState nothing;
    Device device;
    device.station = true;
    device.prefs.station = true;
    device.provisioned = true;
    device.clock.set(1'700'000'000, kNow);
    device.weather.city = City{"WARSAW", "", "PL", 52.2298, 21.0118};
    device.weather.weather = parse_weather(read_fixture("weather/forecast-warsaw-full.json"));
    device.weather.fetched_ms = kNow;
    for (Orientation orientation : {Orientation::Landscape, Orientation::Portrait}) {
        const int w = frame_width(orientation);
        const int h = frame_height(orientation);
        for (Page page : {Page::Home, Page::Dashboard, Page::Agent, Page::Quota, Page::Sessions, Page::Clock,
                          Page::Weather, Page::Settings, Page::About}) {
            const bool waits = page == Page::Dashboard || page == Page::Agent || page == Page::Quota ||
                               page == Page::Sessions;
            CHECK((screen_for(nothing, View{page}) == Screen::Waiting) == waits);
            Image image(w, h);
            render(image.canvas, nothing, View{page}, Transport::None, kNow + 5'000, {}, device);
            CHECK(image.black(0, 0, w, kStatusBarHeight) > 0);
            if (page == Page::Sessions || page == Page::Weather)
                image.save(std::string("station-") + (page == Page::Sessions ? "waiting" : "weather") +
                           (w > h ? "" : "-portrait"));
            if (page == Page::Weather) {
                Device unjoined = device;
                unjoined.weather.problem = kNoWifiProblem;
                Image failed(w, h);
                render(failed.canvas, nothing, View{page}, Transport::None, kNow + 5'000, {}, unjoined);
                CHECK(failed.buffer != image.buffer);
                failed.save(std::string("station-no-wifi") + (w > h ? "" : "-portrait"));
            }
        }
    }
    // The waiting notice's line is drawn.
    Device plain = device;
    plain.station = false;
    Image with(frame_width(Orientation::Portrait), frame_height(Orientation::Portrait));
    Image without(frame_width(Orientation::Portrait), frame_height(Orientation::Portrait));
    render(with.canvas, nothing, View{Page::Sessions}, Transport::None, kNow, {}, device);
    render(without.canvas, nothing, View{Page::Sessions}, Transport::None, kNow, {}, plain);
    CHECK(with.buffer != without.buffer);
}

// --- The time from Open-Meteo (HUD-088) -------------------------------------------------------

// The reply's Date header reads as UTC seconds; any other form reads as nothing.
void an_http_date_reads_as_utc_seconds()
{
    CHECK(parse_http_date("Thu, 01 Jan 1970 00:00:00 GMT") == int64_t{0});
    CHECK(parse_http_date("Sun, 06 Nov 1994 08:49:37 GMT") == int64_t{784111777});
    CHECK(parse_http_date("Sun, 13 Dec 2026 21:13:05 GMT") ==
          unix_seconds(CivilTime{2026, 12, 13, 21, 13, 5}));
    for (const char *bad : {"", "garbage", "Sun, 06 Foo 1994 08:49:37 GMT", "Sun, 06 Nov 1994 08:49:37 CET",
                            "Sunday, 06-Nov-94 08:49:37 GMT", "Sun, 32 Nov 1994 08:49:37 GMT",
                            "Sun, 06 Nov 1994 25:49:37 GMT", "Sun, 06 Nov 1994 08:49 GMT"})
        CHECK(!parse_http_date(bad));
}

// The forecast brings the city's offset from UTC in minutes; a missing or absurd one is left out.
void the_forecast_brings_the_citys_utc_offset()
{
    const auto weather = parse_weather(read_fixture("weather/forecast-warsaw.json"));
    CHECK(weather && weather->utc_offset == 60);
    std::string json = read_fixture("weather/forecast-warsaw.json");
    const std::string field = "\"utc_offset_seconds\":3600";
    const size_t at = json.find(field);
    CHECK(at != std::string::npos);
    std::string absurd = json;
    absurd.replace(at, field.size(), "\"utc_offset_seconds\":99999999");
    const auto far = parse_weather(absurd);
    CHECK(far && !far->utc_offset);
    std::string gone = json;
    gone.replace(at, field.size(), "\"utc_offset_secs\":3600");
    const auto none = parse_weather(gone);
    CHECK(none && !none->utc_offset);
}

// --- The weather station's deep sleep (HUD-089) -----------------------------------------------

// Only on Weather in the mode, with nothing to fetch, nothing over the page and a quiet minute.
void the_weather_station_sleeps_deeply_only_on_weather()
{
    StationSleepInput input;
    input.station = true;
    input.page = Page::Weather;
    input.quiet_ms = kStationQuietMs;
    CHECK(station_sleep_due(input));
    StationSleepInput off = input;
    off.station = false;
    CHECK(!station_sleep_due(off));
    for (Page page : {Page::Home, Page::Clock, Page::Sessions, Page::Settings, Page::About}) {
        StationSleepInput other = input;
        other.page = page;
        CHECK(!station_sleep_due(other));
    }
    StationSleepInput covered = input;
    covered.covered = true;
    CHECK(!station_sleep_due(covered));
    StationSleepInput fetching = input;
    fetching.forecast_wanted = true;
    CHECK(!station_sleep_due(fetching));
    StationSleepInput touched = input;
    touched.quiet_ms = kStationQuietMs - 1;
    CHECK(!station_sleep_due(touched));
}

// It sleeps until the next forecast, a minute at least and an hour at most.
void the_weather_station_sleeps_until_the_next_forecast()
{
    constexpr int64_t kMinute = 60'000;
    CHECK(station_sleep_ms(std::nullopt) == 60 * kMinute);
    CHECK(station_sleep_ms(42 * kMinute) == 42 * kMinute);
    CHECK(station_sleep_ms(1'000) == kMinute);
    CHECK(station_sleep_ms(-5'000) == kMinute);
    CHECK(station_sleep_ms(3 * 60 * kMinute) == 60 * kMinute);
    WeatherPoll poll;
    CHECK(!poll.due_in(0));
    poll.on_success(0, true);
    CHECK(poll.due_in(10 * kMinute) == 50 * kMinute);
    CHECK(poll.due_in(70 * kMinute) == -10 * kMinute);
}

// A wake keeps the failures in a row, so the retries go on as if it had not slept.
void the_weather_station_keeps_its_failures_through_sleep()
{
    constexpr int64_t kMinute = 60'000;
    WeatherPoll before;
    before.on_failure(0, true);
    before.on_failure(15 * kMinute, true);
    CHECK(before.failures() == 2);
    const auto back = decode_resume(encode_resume(Resume{Page::Weather, before.failures()}));
    CHECK(back && back->page == Page::Weather && back->failures == 2);
    CHECK(decode_resume(encode_resume(Resume{Page::Weather, 99}))->failures == kResumeFailures);
    WeatherPoll after;
    after.restore_failures(back->failures);
    after.on_failure(0, true);
    CHECK(after.due_in(0) == 60 * kMinute);
    WeatherPoll once;
    once.restore_failures(1);
    once.on_failure(0, true);
    CHECK(once.due_in(0) == 30 * kMinute);
    once.on_success(0, true);
    CHECK(once.failures() == 0);
}

// The forecast kept through the deep sleep reads back as it was; anything else reads as nothing.
void the_weather_station_keeps_the_forecast_through_sleep()
{
    const std::string json = read_fixture("weather/forecast-warsaw-full.json");
    const KeptForecast kept{1'765'650'000, 42, json};
    const std::vector<uint8_t> bytes = encode_kept_forecast(kept);
    CHECK(!bytes.empty() && bytes.size() <= kKeptForecastBytes);
    const auto back = decode_kept_forecast(bytes.data(), bytes.size());
    CHECK(back && back->fetched_utc == kept.fetched_utc && back->air == 42 && back->json == json);
    // RTC memory is larger than the record: what follows it does not matter.
    std::vector<uint8_t> memory(kKeptForecastBytes, 0xA5);
    std::copy(bytes.begin(), bytes.end(), memory.begin());
    CHECK(decode_kept_forecast(memory.data(), memory.size()));
    CHECK(decode_kept_forecast(memory.data(), memory.size())->json == json);
    std::vector<uint8_t> damaged = bytes;
    CHECK(damaged.size() > 30);
    if (damaged.size() > 30) damaged[30] ^= 1;
    CHECK(!decode_kept_forecast(damaged.data(), damaged.size()));
    const std::vector<uint8_t> zeros(kKeptForecastBytes, 0);
    CHECK(!decode_kept_forecast(zeros.data(), zeros.size()));
    CHECK(!decode_kept_forecast(bytes.data(), 10));
    CHECK(encode_kept_forecast(KeptForecast{0, -1, std::string(kMaxWeatherReply + 1, 'x')}).empty());
}

// A wake with no failures leaves the usual retries as they were.
void a_wake_without_failures_keeps_the_usual_retries()
{
    constexpr int64_t kMinute = 60'000;
    WeatherPoll poll;
    poll.restore_failures(0);
    poll.on_failure(0, false);
    CHECK(poll.due_in(0) == kMinute);
}

void a_timer_wake_in_the_weather_station_fetches_at_once()
{
    // The timer fires a few seconds before the hour the kept forecast says (HUD-090).
    constexpr int64_t kNow = 10'000'000;
    WeatherPoll poll;
    poll.on_success(kNow - WeatherPoll::kStationInterval + 10'000, true);
    CHECK(!poll.due(true, kNow));
    station_wake(poll, station_wake_of("timer"), true, kNow);
    CHECK(poll.due(true, kNow));
}

void a_button_wake_in_the_weather_station_fetches_at_once()
{
    constexpr int64_t kNow = 10'000'000;
    for (const char *button : {"up", "down", "ok", "button"}) {
        WeatherPoll poll;
        poll.on_success(kNow - 30'000, true);
        station_wake(poll, station_wake_of(button), true, kNow);
        CHECK(poll.due(true, kNow));
    }
}

void a_wake_fetch_keeps_the_failures_retry()
{
    constexpr int64_t kMinute = 60'000;
    constexpr int64_t kNow = 10'000'000;
    WeatherPoll poll;
    poll.on_success(kNow - 40 * kMinute, true);
    poll.restore_failures(1);
    station_wake(poll, StationWake::Timer, true, kNow);
    poll.on_failure(kNow, true);
    CHECK(poll.due_in(kNow) == 30 * kMinute);
}

void a_cable_wake_or_no_station_leaves_the_forecast_schedule()
{
    constexpr int64_t kNow = 10'000'000;
    WeatherPoll cable;
    cable.on_success(kNow - 30'000, true);
    station_wake(cable, station_wake_of("cable"), true, kNow);
    CHECK(!cable.due(true, kNow));
    WeatherPoll off;
    off.on_success(kNow - 30'000, false);
    station_wake(off, StationWake::Button, false, kNow);
    CHECK(!off.due(true, kNow));
}

void a_join_by_hand_in_the_weather_station_fetches_at_once()
{
    // No network at work: the failures put the next try an hour off, then home's is joined (HUD-092).
    constexpr int64_t kMinute = 60'000;
    constexpr int64_t kNow = 10'000'000;
    WeatherPoll poll;
    for (int i = 0; i < 3; ++i) poll.on_failure(kNow, true);
    CHECK(poll.due_in(kNow) == 60 * kMinute);
    station_joined(poll, true, true, kNow + kMinute);
    CHECK(poll.due(true, kNow + kMinute));
    // The failures were the other place's: the next one waits as a first one does.
    poll.on_failure(kNow + kMinute, true);
    CHECK(poll.due_in(kNow + kMinute) == 15 * kMinute);
}

void a_failed_join_or_no_station_leaves_the_forecast_schedule()
{
    constexpr int64_t kNow = 10'000'000;
    WeatherPoll failed;
    failed.on_failure(kNow, true);
    station_joined(failed, false, true, kNow);
    CHECK(!failed.due(true, kNow));
    WeatherPoll off;
    off.on_failure(kNow, false);
    station_joined(off, true, false, kNow);
    CHECK(!off.due(true, kNow));
}

void a_touch_after_a_quiet_minute_retries_a_failed_forecast()
{
    // Failed at work, then touched at home without a deep sleep in between (HUD-092).
    constexpr int64_t kMinute = 60'000;
    constexpr int64_t kNow = 10'000'000;
    WeatherPoll poll;
    for (int i = 0; i < 3; ++i) poll.on_failure(kNow, true);
    station_input(poll, true, kStationQuietMs, kNow + 5 * kMinute);
    CHECK(poll.due(true, kNow + 5 * kMinute));
    // Still no network: the retry stays as long as it was.
    poll.on_failure(kNow + 5 * kMinute, true);
    CHECK(poll.due_in(kNow + 5 * kMinute) == 60 * kMinute);
}

void a_touch_leaves_a_good_forecast_and_further_touches_alone()
{
    constexpr int64_t kMinute = 60'000;
    constexpr int64_t kNow = 10'000'000;
    WeatherPoll good;
    good.on_success(kNow, true);
    station_input(good, true, kStationQuietMs, kNow + 5 * kMinute);
    CHECK(!good.due(true, kNow + 5 * kMinute));
    WeatherPoll again;
    again.on_failure(kNow, true);
    station_input(again, true, kStationQuietMs - 1, kNow + kMinute);
    CHECK(!again.due(true, kNow + kMinute));
    WeatherPoll off;
    off.on_failure(kNow, false);
    station_input(off, false, kStationQuietMs, kNow);
    CHECK(!off.due(true, kNow));
}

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
        {"the_screenshot_request_is_read_and_a_bad_one_refused",
         the_screenshot_request_is_read_and_a_bad_one_refused},
        {"the_request_fixture_is_a_valid_frame", the_request_fixture_is_a_valid_frame},
        {"rle1_packs_runs_and_literals_as_the_reference_does",
         rle1_packs_runs_and_literals_as_the_reference_does},
        {"base64_matches_the_rfc_vectors", base64_matches_the_rfc_vectors},
        {"the_reply_matches_aheralds_fixture_byte_for_byte",
         the_reply_matches_aheralds_fixture_byte_for_byte},
        {"a_whole_incompressible_screen_fits_the_line_limit",
         a_whole_incompressible_screen_fits_the_line_limit},
        {"a_refusal_names_the_request_and_the_reason", a_refusal_names_the_request_and_the_reason},
        {"the_hello_names_the_screenshot_cap", the_hello_names_the_screenshot_cap},
        {"saving_a_known_ssid_replaces_it_in_place", saving_a_known_ssid_replaces_it_in_place},
        {"a_full_list_drops_the_network_used_longest_ago",
         a_full_list_drops_the_network_used_longest_ago},
        {"a_forgotten_network_is_gone_and_an_unknown_one_is_refused",
         a_forgotten_network_is_gone_and_an_unknown_one_is_refused},
        {"a_network_saved_on_the_device_takes_the_address_used_last",
         a_network_saved_on_the_device_takes_the_address_used_last},
        {"the_strongest_saved_network_heard_comes_first",
         the_strongest_saved_network_heard_comes_first},
        {"the_networks_survive_the_blob_and_a_bad_blob_reads_as_nothing",
         the_networks_survive_the_blob_and_a_bad_blob_reads_as_nothing},
        {"the_networks_records_match_aheralds_fixtures", the_networks_records_match_aheralds_fixtures},
        {"the_keyboard_types_with_a_one_letter_shift_and_symbols",
         the_keyboard_types_with_a_one_letter_shift_and_symbols},
        {"every_printable_character_can_be_typed", every_printable_character_can_be_typed},
        {"join_takes_8_to_63_characters", join_takes_8_to_63_characters},
        {"the_password_shows_only_its_last_character_until_the_next_key",
         the_password_shows_only_its_last_character_until_the_next_key},
        {"the_wifi_list_marks_saved_and_open_networks_strongest_first",
         the_wifi_list_marks_saved_and_open_networks_strongest_first},
        {"ok_on_wifi_scans_and_a_saved_or_open_network_joins_at_once",
         ok_on_wifi_scans_and_a_saved_or_open_network_joins_at_once},
        {"a_locked_network_asks_for_its_password_and_a_failed_join_offers_the_way_back",
         a_locked_network_asks_for_its_password_and_a_failed_join_offers_the_way_back},
        {"the_wifi_item_names_the_network_joined", the_wifi_item_names_the_network_joined},
        {"a_tap_on_settings_acts_on_the_item_it_hits", a_tap_on_settings_acts_on_the_item_it_hits},
        {"taps_hit_the_wifi_rows_and_keys", taps_hit_the_wifi_rows_and_keys},
        {"the_wifi_screen_draws_each_step_without_the_password",
         the_wifi_screen_draws_each_step_without_the_password},
        {"the_show_request_fixture_is_read", the_show_request_fixture_is_read},
        {"a_show_request_takes_what_it_knows_and_needs_an_id",
         a_show_request_takes_what_it_knows_and_needs_an_id},
        {"every_page_has_its_protocol_name", every_page_has_its_protocol_name},
        {"the_usage_page_is_called_usage_and_quota_still_works", the_usage_page_is_called_usage_and_quota_still_works},
        {"a_held_orientation_wins_over_the_accelerometer_until_auto",
         a_held_orientation_wins_over_the_accelerometer_until_auto},
        {"a_requested_view_stays_within_the_page", a_requested_view_stays_within_the_page},
        {"a_show_request_moves_the_page_and_acknowledges_a_wait",
         a_show_request_moves_the_page_and_acknowledges_a_wait},
        {"the_shown_answer_matches_the_fixture", the_shown_answer_matches_the_fixture},
        {"another_version_or_a_broken_record_is_not_a_snapshot",
         another_version_or_a_broken_record_is_not_a_snapshot},
        {"a_session_in_an_unknown_state_is_left_out", a_session_in_an_unknown_state_is_left_out},
        {"data_goes_stale_without_a_heartbeat_and_a_heartbeat_keeps_it_fresh",
         data_goes_stale_without_a_heartbeat_and_a_heartbeat_keeps_it_fresh},
        {"the_buzzer_cue_fires_only_for_a_new_wait", the_buzzer_cue_fires_only_for_a_new_wait},
        {"text_is_folded_to_ascii_and_durations_are_compact",
         text_is_folded_to_ascii_and_durations_are_compact},
        {"cyrillic_is_transliterated", cyrillic_is_transliterated},
        {"the_waiting_page_shows_before_any_data", the_waiting_page_shows_before_any_data},
        {"the_needs_you_page_takes_over_and_lists_the_waiting_session",
         the_needs_you_page_takes_over_and_lists_the_waiting_session},
        {"the_sessions_page_draws_one_row_per_session", the_sessions_page_draws_one_row_per_session},
        {"a_dismissed_wait_is_read", a_dismissed_wait_is_read},
        {"a_dismissed_wait_does_not_cover_the_screen", a_dismissed_wait_does_not_cover_the_screen},
        {"the_sessions_page_says_how_many_more_there_are",
         the_sessions_page_says_how_many_more_there_are},
        {"the_quota_page_fills_each_bar_to_its_percentage",
         the_quota_page_fills_each_bar_to_its_percentage},
        {"stale_data_is_marked_in_the_status_bar", stale_data_is_marked_in_the_status_bar},
        {"stale_data_shows_no_link", stale_data_shows_no_link},
        {"the_status_bar_is_white_with_the_link_left_and_the_battery_right",
         the_status_bar_is_white_with_the_link_left_and_the_battery_right},
        {"the_link_icon_tells_usb_from_wifi_and_says_when_there_is_none",
         the_link_icon_tells_usb_from_wifi_and_says_when_there_is_none},
        {"the_battery_fills_with_its_charge_and_a_bolt_shows_on_external_power",
         the_battery_fills_with_its_charge_and_a_bolt_shows_on_external_power},
        {"the_spend_and_status_fixture_is_read_field_by_field",
         the_spend_and_status_fixture_is_read_field_by_field},
        {"without_the_new_fields_quota_reads_as_used", without_the_new_fields_quota_reads_as_used},
        {"with_remain_the_bar_shows_the_part_left", with_remain_the_bar_shows_the_part_left},
        {"without_mascots_the_quota_page_names_the_agents", without_mascots_the_quota_page_names_the_agents},
        {"an_account_billed_without_windows_shows_its_spend_line",
         an_account_billed_without_windows_shows_its_spend_line},
        {"a_quota_not_current_shows_its_status_instead_of_bars",
         a_quota_not_current_shows_its_status_instead_of_bars},
        {"a_problem_page_replaces_the_data", a_problem_page_replaces_the_data},
        {"a_core_dump_line_keeps_its_cause_and_pc_in_the_problem_log",
         a_core_dump_line_keeps_its_cause_and_pc_in_the_problem_log},
        {"standing_on_an_edge_picks_the_orientation_and_lying_flat_keeps_it",
         standing_on_an_edge_picks_the_orientation_and_lying_flat_keeps_it},
        {"a_turned_frame_keeps_every_pixel_and_its_top_left_goes_where_the_device_points",
         a_turned_frame_keeps_every_pixel_and_its_top_left_goes_where_the_device_points},
        {"a_window_burns_at_a_pace", a_window_burns_at_a_pace},
        {"the_burn_log_keeps_each_change_of_a_window", the_burn_log_keeps_each_change_of_a_window},
        {"the_state_logs_the_burn", the_state_logs_the_burn},
        {"a_sharp_rise_is_a_step", a_sharp_rise_is_a_step},
        {"a_break_in_the_data_leaves_a_gap", a_break_in_the_data_leaves_a_gap},
        {"the_quota_view_sets_the_dashboards_quota", the_quota_view_sets_the_dashboards_quota},
        {"the_side_down_follows_the_axis_that_carries_gravity",
         the_side_down_follows_the_axis_that_carries_gravity},
        {"the_side_down_counts_while_the_device_leans", the_side_down_counts_while_the_device_leans},
        {"a_new_orientation_shows_once_the_device_stood_still_in_it",
         a_new_orientation_shows_once_the_device_stood_still_in_it},
        {"turning_the_device_over_does_not_stop_at_the_sideways_layout",
         turning_the_device_over_does_not_stop_at_the_sideways_layout},
        {"a_hand_still_turning_holds_the_turn_back", a_hand_still_turning_holds_the_turn_back},
        {"jolts_along_gravity_do_not_hold_the_turn_back", jolts_along_gravity_do_not_hold_the_turn_back},
        {"a_walk_with_turns_shows_each_turn_once", a_walk_with_turns_shows_each_turn_once},
        {"a_walk_leaning_back_shows_each_turn_in_time", a_walk_leaning_back_shows_each_turn_in_time},
        {"fifo_samples_are_timed_at_the_sensors_rate", fifo_samples_are_timed_at_the_sensors_rate},
        {"fifo_sample_times_never_go_back", fifo_sample_times_never_go_back},
        {"a_hand_tremor_does_not_hold_the_turn_back", a_hand_tremor_does_not_hold_the_turn_back},
        {"lying_flat_keeps_what_is_shown_and_waits_for_nothing",
         lying_flat_keeps_what_is_shown_and_waits_for_nothing},
        {"every_page_stays_inside_its_area_in_either_orientation",
         every_page_stays_inside_its_area_in_either_orientation},
        {"sessions_rows_show_the_name_and_folder", sessions_rows_show_the_name_and_folder},
        {"a_session_status_reads_agent_state_and_time", a_session_status_reads_agent_state_and_time},
        {"two_labels_share_a_line", two_labels_share_a_line},
        {"a_long_name_and_folder_take_two_lines", a_long_name_and_folder_take_two_lines},
        {"a_long_session_label_draws_the_folder_on_a_second_line", a_long_session_label_draws_the_folder_on_a_second_line},
        {"the_agent_card_keeps_its_parts_inside_and_apart", the_agent_card_keeps_its_parts_inside_and_apart},
        {"the_second_sessions_view_draws_mascots", the_second_sessions_view_draws_mascots},
        {"long_names_wrap_at_their_separators", long_names_wrap_at_their_separators},
        {"names_keep_their_scale_while_two_lines_hold_them", names_keep_their_scale_while_two_lines_hold_them},
        {"agent_shows_the_name_and_folder", agent_shows_the_name_and_folder},
        {"agent_second_view_halves_claude_and_codex", agent_second_view_halves_claude_and_codex},
        {"usb_wins_while_fresh_and_wifi_takes_over_once_it_is_stale",
         usb_wins_while_fresh_and_wifi_takes_over_once_it_is_stale},
        {"a_pulled_cable_ends_usb_at_once", a_pulled_cable_ends_usb_at_once},
        {"the_device_says_hello_every_second_on_the_cable_without_usb_data",
         the_device_says_hello_every_second_on_the_cable_without_usb_data},
        {"a_pulled_cable_forgets_the_usb_data", a_pulled_cable_forgets_the_usb_data},
        {"a_heartbeat_counts_only_on_the_link_the_data_came_from",
         a_heartbeat_counts_only_on_the_link_the_data_came_from},
        {"a_wifi_poll_after_usb_went_stale_shows_wifi", a_wifi_poll_after_usb_went_stale_shows_wifi},
        {"wifi_takes_over_before_the_data_goes_stale", wifi_takes_over_before_the_data_goes_stale},
        {"the_quota_views_draw_inside_their_frame", the_quota_views_draw_inside_their_frame},
        {"a_budget_alone_draws_in_every_quota_view", a_budget_alone_draws_in_every_quota_view},
        {"drawing_never_writes_past_a_short_canvas", drawing_never_writes_past_a_short_canvas},
        {"turning_a_frame_never_reads_or_writes_past_a_short_buffer", turning_a_frame_never_reads_or_writes_past_a_short_buffer},
        {"a_wifi_poll_after_usb_asks_for_a_full_snapshot", a_wifi_poll_after_usb_asks_for_a_full_snapshot},
        {"a_wifi_204_does_not_confirm_usb_data_with_the_same_rev", a_wifi_204_does_not_confirm_usb_data_with_the_same_rev},
        {"after_the_handover_wifi_shows_and_its_204_keeps_the_data_fresh", after_the_handover_wifi_shows_and_its_204_keeps_the_data_fresh},
        {"a_late_401_while_usb_is_fresh_is_ignored", a_late_401_while_usb_is_fresh_is_ignored},
        {"a_current_401_stops_polling_until_provisioned_again", a_current_401_stops_polling_until_provisioned_again},
        {"reconnecting_backs_off_to_once_a_minute", reconnecting_backs_off_to_once_a_minute},
        {"the_radio_sleeps_longer_on_battery", the_radio_sleeps_longer_on_battery},
        {"polls_back_off_while_they_fail_on_battery", polls_back_off_while_they_fail_on_battery},
        {"a_refresh_ends_the_poll_backoff", a_refresh_ends_the_poll_backoff},
        {"on_settings_the_buttons_pick_and_change_items", on_settings_the_buttons_pick_and_change_items},
        {"a_new_wait_takes_over_once_and_any_button_returns", a_new_wait_takes_over_once_and_any_button_returns},
        {"a_takeover_whose_wait_ended_does_not_swallow_a_press", a_takeover_whose_wait_ended_does_not_swallow_a_press},
        {"each_harness_with_usage_gets_its_mascot_and_the_others_none", each_harness_with_usage_gets_its_mascot_and_the_others_none},
        {"the_mascot_images_are_scaled_from_their_sources", the_mascot_images_are_scaled_from_their_sources},
        {"agent_shows_the_first_session_with_its_mascot", agent_shows_the_first_session_with_its_mascot},
        {"agent_names_a_harness_without_a_mascot", agent_names_a_harness_without_a_mascot},
        {"agent_with_no_sessions_says_so", agent_with_no_sessions_says_so},
        {"agent_counts_the_other_waiting_sessions", agent_counts_the_other_waiting_sessions},
        {"agent_keeps_the_session_when_the_data_is_stale", agent_keeps_the_session_when_the_data_is_stale},
        {"the_dashboard_blocks_tile_the_page", the_dashboard_blocks_tile_the_page},
        {"quota_lines_leave_out_reset_in", quota_lines_leave_out_reset_in},
        {"quota_lines_show_spend_and_status", quota_lines_show_spend_and_status},
        {"the_dashboard_agent_block_shows_session_folder_and_bars", the_dashboard_agent_block_shows_session_folder_and_bars},
        {"a_dashboard_agent_without_a_session_says_so", a_dashboard_agent_without_a_session_says_so},
        {"the_agent_line_cuts_the_name_between_agent_and_state", the_agent_line_cuts_the_name_between_agent_and_state},
        {"the_dashboard_agent_line_stays_legible_with_a_long_name", the_dashboard_agent_line_stays_legible_with_a_long_name},
        {"the_dashboard_second_view_writes_agents_as_lines", the_dashboard_second_view_writes_agents_as_lines},
        {"preferences_default_on_and_read_back_as_stored", preferences_default_on_and_read_back_as_stored},
        {"ok_on_settings_switches_the_selected_item_only", ok_on_settings_switches_the_selected_item_only},
        {"ok_on_the_wait_sound_steps_it_round", ok_on_the_wait_sound_steps_it_round},
        {"eco_charge_is_a_setting_on_by_default", eco_charge_is_a_setting_on_by_default},
        {"eco_charge_holds_the_battery_between_60_and_80", eco_charge_holds_the_battery_between_60_and_80},
        {"a_missing_sensor_is_looked_for_again_with_a_growing_pause",
         a_missing_sensor_is_looked_for_again_with_a_growing_pause},
        {"a_sensor_present_is_not_looked_for", a_sensor_present_is_not_looked_for},
        {"the_watchdog_line_names_the_stage_the_loop_stood_in",
         the_watchdog_line_names_the_stage_the_loop_stood_in},
        {"a_missing_or_damaged_mark_names_no_stage", a_missing_or_damaged_mark_names_no_stage},
        {"the_stack_peak_is_logged_only_when_it_rises", the_stack_peak_is_logged_only_when_it_rises},
        {"the_redraw_cause_takes_the_latest_of_those_that_hold",
         the_redraw_cause_takes_the_latest_of_those_that_hold},
        {"a_new_minute_redraws_only_with_a_clock_and_the_switch_on",
         a_new_minute_redraws_only_with_a_clock_and_the_switch_on},
        {"the_room_reading_changes_only_as_the_page_shows_it",
         the_room_reading_changes_only_as_the_page_shows_it},
        {"the_loop_waits_for_the_poll_or_the_next_minute", the_loop_waits_for_the_poll_or_the_next_minute},
        {"the_clock_follows_the_host_beyond_two_seconds", the_clock_follows_the_host_beyond_two_seconds},
        {"a_city_search_starts_fails_or_lists_cities", a_city_search_starts_fails_or_lists_cities},
        {"a_kept_page_comes_back_from_its_code", a_kept_page_comes_back_from_its_code},
        {"the_page_is_written_once_it_stayed", the_page_is_written_once_it_stayed},
        {"choosing_or_clearing_a_city_drops_the_old_forecast", choosing_or_clearing_a_city_drops_the_old_forecast},
        {"a_failed_forecast_keeps_the_one_shown", a_failed_forecast_keeps_the_one_shown},
        {"the_timer_redraws_only_without_a_clock", the_timer_redraws_only_without_a_clock},
        {"a_sound_setting_plays_its_choice", a_sound_setting_plays_its_choice},
        {"the_wait_beep_follows_its_volume_and_clicks_stay_quiet", the_wait_beep_follows_its_volume_and_clicks_stay_quiet},
        {"settings_lists_the_items_and_the_link", settings_lists_the_items_and_the_link},
        {"settings_tells_why_wifi_is_off_and_when_there_is_no_data", settings_tells_why_wifi_is_off_and_when_there_is_no_data},
        {"with_the_sound_off_a_new_wait_takes_over_without_a_beep", with_the_sound_off_a_new_wait_takes_over_without_a_beep},
        {"with_mascots_off_agent_draws_none", with_mascots_off_agent_draws_none},
        {"the_settings_page_draws_its_lines", the_settings_page_draws_its_lines},
        {"a_mascot_draws_the_same_pixels_wherever_it_lands", a_mascot_draws_the_same_pixels_wherever_it_lands},
        {"ok_held_under_a_second_is_a_long_press", ok_held_under_a_second_is_a_long_press},
        {"presses_and_gestures_click_when_the_click_sound_is_on", presses_and_gestures_click_when_the_click_sound_is_on},
        {"on_home_the_buttons_pick_a_tile_and_ok_opens_it", on_home_the_buttons_pick_a_tile_and_ok_opens_it},
        {"the_ring_goes_round_the_four_pages_without_home_or_settings", the_ring_goes_round_the_four_pages_without_home_or_settings},
        {"ok_on_a_ring_page_switches_its_view_and_the_choice_is_kept", ok_on_a_ring_page_switches_its_view_and_the_choice_is_kept},
        {"home_and_settings_open_over_every_problem", home_and_settings_open_over_every_problem},
        {"home_lays_out_a_tile_per_page", home_lays_out_a_tile_per_page},
        {"home_tiles_carry_live_hints", home_tiles_carry_live_hints},
        {"home_tiles_show_the_time_and_the_weather", home_tiles_show_the_time_and_the_weather},
        {"home_marks_the_selected_tile", home_marks_the_selected_tile},
        {"each_ring_page_has_a_second_view", each_ring_page_has_a_second_view},
        {"a_touch_maps_back_to_the_upright_page_in_every_orientation", a_touch_maps_back_to_the_upright_page_in_every_orientation},
        {"strokes_are_taps_home_next_previous_or_nothing", strokes_are_taps_home_next_previous_or_nothing},
        {"a_touch_finds_the_home_tile_it_lands_on", a_touch_finds_the_home_tile_it_lands_on},
        {"a_tap_opens_a_tile_on_home_and_is_ok_elsewhere", a_tap_opens_a_tile_on_home_and_is_ok_elsewhere},
        {"a_swipe_up_goes_home", a_swipe_up_goes_home},
        {"a_finger_held_still_is_a_long_tap", a_finger_held_still_is_a_long_tap},
        {"a_swipe_down_asks_for_fresh_data", a_swipe_down_asks_for_fresh_data},
        {"the_calendar_matches_known_dates", the_calendar_matches_known_dates},
        {"a_snapshot_carries_the_host_utc_offset", a_snapshot_carries_the_host_utc_offset},
        {"the_wall_time_comes_from_the_host_else_the_rtc", the_wall_time_comes_from_the_host_else_the_rtc},
        {"the_clock_shows_local_time_and_date", the_clock_shows_local_time_and_date},
        {"the_clock_page_draws_in_its_two_views", the_clock_page_draws_in_its_two_views},
        {"the_analog_face_has_twelve_ticks_four_longer", the_analog_face_has_twelve_ticks_four_longer},
        {"the_analog_face_points_its_hands", the_analog_face_points_its_hands},
        {"the_dashboard_clock_follows_the_clock_view", the_dashboard_clock_follows_the_clock_view},
        {"the_dashboard_clock_follows_the_clock_view_per_orientation",
         the_dashboard_clock_follows_the_clock_view_per_orientation},
        {"views_are_kept_per_orientation", views_are_kept_per_orientation},
        {"about_writes_sizes_in_binary_units", about_writes_sizes_in_binary_units},
        {"about_lists_the_firmware_and_its_flash", about_lists_the_firmware_and_its_flash},
        {"the_cpu_slows_after_five_still_seconds_on_battery",
         the_cpu_slows_after_five_still_seconds_on_battery},
        {"movement_or_input_makes_the_cpu_fast_at_once", movement_or_input_makes_the_cpu_fast_at_once},
        {"the_pace_reports_each_change_between_active_and_still",
         the_pace_reports_each_change_between_active_and_still},
        {"the_probe_turns_through_its_variants_and_logs_each_period",
         the_probe_turns_through_its_variants_and_logs_each_period},
        {"the_probe_counts_interrupts_and_marks_activity", the_probe_counts_interrupts_and_marks_activity},
        {"the_probe_pauses_on_the_cable", the_probe_pauses_on_the_cable},
        {"the_accelerometer_is_read_less_often_on_battery", the_accelerometer_is_read_less_often_on_battery},
        {"the_touch_int_level_follows_the_gt911_trigger", the_touch_int_level_follows_the_gt911_trigger},
        {"a_battery_run_starts_without_the_cable_and_ends_with_it", a_battery_run_starts_without_the_cable_and_ends_with_it},
        {"about_shows_the_battery_run", about_shows_the_battery_run},
        {"about_ok_steps_round_its_views", about_ok_steps_round_its_views},
        {"the_power_log_keeps_a_day_through_restarts", the_power_log_keeps_a_day_through_restarts},
        {"the_power_log_says_why_it_started_empty", the_power_log_says_why_it_started_empty},
        {"the_power_log_says_where_it_was_damaged", the_power_log_says_where_it_was_damaged},
        {"a_pattern_shows_which_bytes_changed", a_pattern_shows_which_bytes_changed},
        {"a_boot_leaves_the_stores_as_they_were", a_boot_leaves_the_stores_as_they_were},
        {"a_power_period_counts_wakes_stillness_and_what_happened",
         a_power_period_counts_wakes_stillness_and_what_happened},
        {"charging_is_reported_only_on_the_cable", charging_is_reported_only_on_the_cable},
        {"a_current_spike_on_battery_is_logged_from_150_ma", a_current_spike_on_battery_is_logged_from_150_ma},
        {"a_current_spike_is_followed_until_it_ends", a_current_spike_is_followed_until_it_ends},
        {"a_current_spike_ignores_the_cable_and_unknown_readings",
         a_current_spike_ignores_the_cable_and_unknown_readings},
        {"the_problem_log_keeps_the_latest_through_restarts", the_problem_log_keeps_the_latest_through_restarts},
        {"the_diag_answer_matches_the_fixture", the_diag_answer_matches_the_fixture},
        {"the_diag_answer_carries_the_stack", the_diag_answer_carries_the_stack},
        {"the_diag_answer_splits_a_day_into_parts", the_diag_answer_splits_a_day_into_parts},
        {"the_diag_request_needs_an_id", the_diag_request_needs_an_id},
        {"the_log_page_marks_problems_of_an_earlier_boot", the_log_page_marks_problems_of_an_earlier_boot},
        {"the_debug_log_keeps_numbered_events_through_restarts", the_debug_log_keeps_numbered_events_through_restarts},
        {"the_log_answer_matches_the_fixture_and_fits", the_log_answer_matches_the_fixture_and_fits},
        {"the_log_request_needs_an_id_and_a_start", the_log_request_needs_an_id_and_a_start},
        {"up_and_down_step_the_problem_screens", up_and_down_step_the_problem_screens},
        {"the_debug_pages_list_the_system_the_link_and_the_problems", the_debug_pages_list_the_system_the_link_and_the_problems},
        {"the_debug_page_writes_its_lines", the_debug_page_writes_its_lines},
        {"a_battery_run_survives_its_encoding", a_battery_run_survives_its_encoding},
        {"about_opens_from_its_tile_and_held_ok_goes_home", about_opens_from_its_tile_and_held_ok_goes_home},
        {"a_show_request_opens_about_views", a_show_request_opens_about_views},
        {"the_about_tile_marks_a_problem", the_about_tile_marks_a_problem},
        {"the_about_page_shows_its_lines_and_the_problem", the_about_page_shows_its_lines_and_the_problem},
        {"the_clock_digits_are_drawn_smooth", the_clock_digits_are_drawn_smooth},
        {"a_stroke_covers_the_pixels_within_its_radius", a_stroke_covers_the_pixels_within_its_radius},
        {"the_clock_face_uses_the_drawn_digits", the_clock_face_uses_the_drawn_digits},
        {"the_clock_face_stacks_the_time_when_tall", the_clock_face_stacks_the_time_when_tall},
        {"the_clock_face_draws_the_date_under_the_time", the_clock_face_draws_the_date_under_the_time},
        {"the_weather_page_shows_every_line", the_weather_page_shows_every_line},
        {"the_dashboard_weather_block_shows_the_day", the_dashboard_weather_block_shows_the_day},
        {"the_forecast_reply_is_read_field_by_field", the_forecast_reply_is_read_field_by_field},
        {"a_bad_forecast_reply_is_refused_and_a_partial_one_cut", a_bad_forecast_reply_is_refused_and_a_partial_one_cut},
        {"the_city_search_reply_lists_the_cities", the_city_search_reply_lists_the_cities},
        {"the_requests_ask_for_what_the_page_shows", the_requests_ask_for_what_the_page_shows},
        {"the_air_quality_is_asked_for_and_read", the_air_quality_is_asked_for_and_read},
        {"the_air_quality_shows_with_today", the_air_quality_shows_with_today},
        {"every_listed_weather_code_has_a_word", every_listed_weather_code_has_a_word},
        {"the_forecast_is_asked_for_on_a_schedule", the_forecast_is_asked_for_on_a_schedule},
        {"a_refresh_asks_for_the_forecast", a_refresh_asks_for_the_forecast},
        {"the_weather_page_says_what_it_knows", the_weather_page_says_what_it_knows},
        {"the_agent_choice_starts_as_before_and_keeps_two_at_most", the_agent_choice_starts_as_before_and_keeps_two_at_most},
        {"the_usage_list_learns_new_agents", the_usage_list_learns_new_agents},
        {"the_agent_choice_is_kept", the_agent_choice_is_kept},
        {"the_agents_screen_lists_both_groups_and_back", the_agents_screen_lists_both_groups_and_back},
        {"agents_on_settings_opens_the_screen_and_back_returns", agents_on_settings_opens_the_screen_and_back_returns},
        {"the_agents_screen_takes_taps_where_drawn", the_agents_screen_takes_taps_where_drawn},
        {"the_agents_screen_draws_and_warns", the_agents_screen_draws_and_warns},
        {"the_agent_blocks_pair_the_chosen_in_order", the_agent_blocks_pair_the_chosen_in_order},
        {"the_pages_show_only_the_chosen", the_pages_show_only_the_chosen},
        {"one_agent_block_takes_both_blocks_room", one_agent_block_takes_both_blocks_room},
        {"the_pages_draw_the_chosen_agents", the_pages_draw_the_chosen_agents},
        {"the_full_forecast_reply_is_read_field_by_field", the_full_forecast_reply_is_read_field_by_field},
        {"precipitation_says_its_kind_sum_and_chance", precipitation_says_its_kind_sum_and_chance},
        {"a_line_breaks_between_its_parts", a_line_breaks_between_its_parts},
        {"a_line_breaks_between_its_groups_first", a_line_breaks_between_its_groups_first},
        {"the_forecast_table_has_a_row_per_day", the_forecast_table_has_a_row_per_day},
        {"the_forecast_table_leaves_the_words_out_before_shrinking", the_forecast_table_leaves_the_words_out_before_shrinking},
        {"the_dashboard_weather_block_keeps_fewer_parts", the_dashboard_weather_block_keeps_fewer_parts},
        {"the_weather_symbols_draw_inside_their_cells_and_differ", the_weather_symbols_draw_inside_their_cells_and_differ},
        {"the_weather_page_draws_in_both_views", the_weather_page_draws_in_both_views},
        {"the_forecast_days_share_one_size", the_forecast_days_share_one_size},
        {"the_degree_sign_and_bullet_have_glyphs", the_degree_sign_and_bullet_have_glyphs},
        {"the_large_temperature_keeps_its_ring_close", the_large_temperature_keeps_its_ring_close},
        {"the_large_temperature_is_drawn_like_the_clock", the_large_temperature_is_drawn_like_the_clock},
        {"settings_has_a_city_item_that_opens_the_picker", settings_has_a_city_item_that_opens_the_picker},
        {"the_picker_types_a_name_and_searches_it", the_picker_types_a_name_and_searches_it},
        {"the_picker_lists_the_cities_found_and_chooses_one", the_picker_lists_the_cities_found_and_chooses_one},
        {"the_picker_clears_the_city_or_goes_back", the_picker_clears_the_city_or_goes_back},
        {"taps_hit_the_picker_keys_and_cities", taps_hit_the_picker_keys_and_cities},
        {"the_picker_draws_keys_and_cities", the_picker_draws_keys_and_cities},
        {"the_chosen_city_is_kept_and_read_back", the_chosen_city_is_kept_and_read_back},
        {"a_mascot_keeps_its_grey_levels", a_mascot_keeps_its_grey_levels},
        {"an_unchanged_frame_is_not_refreshed", an_unchanged_frame_is_not_refreshed},
        {"a_black_and_white_change_refreshes_partly", a_black_and_white_change_refreshes_partly},
        {"a_label_changing_beside_a_grey_mascot_refreshes_partly", a_label_changing_beside_a_grey_mascot_refreshes_partly},
        {"a_change_of_a_grey_pixel_is_a_full_grey_refresh", a_change_of_a_grey_pixel_is_a_full_grey_refresh},
        {"leaving_a_grey_page_is_a_full_refresh", leaving_a_grey_page_is_a_full_refresh},
        {"a_forced_refresh_is_full_and_grey_with_greys", a_forced_refresh_is_full_and_grey_with_greys},
        {"the_status_bar_shows_the_time_in_the_middle", the_status_bar_shows_the_time_in_the_middle},
        {"out_of_reach_after_the_longest_wait_failed", out_of_reach_after_the_longest_wait_failed},
        {"the_device_sleeps_on_battery_out_of_reach_after_quiet_minutes",
         the_device_sleeps_on_battery_out_of_reach_after_quiet_minutes},
        {"the_device_does_not_sleep_while_the_wifi_screen_waits",
         the_device_does_not_sleep_while_the_wifi_screen_waits},
        {"the_sleeping_label_names_the_time_it_fell_asleep", the_sleeping_label_names_the_time_it_fell_asleep},
        {"the_status_bar_says_sleeping_between_its_ends", the_status_bar_says_sleeping_between_its_ends},
        {"sleep_and_power_off_act_on_a_second_press", sleep_and_power_off_act_on_a_second_press},
        {"a_first_press_is_cancelled_by_moving_leaving_or_time", a_first_press_is_cancelled_by_moving_leaving_or_time},
        {"sleep_and_power_off_do_nothing_on_the_cable", sleep_and_power_off_do_nothing_on_the_cable},
        {"taps_press_sleep_and_power_off", taps_press_sleep_and_power_off},
        {"settings_lines_name_the_buttons", settings_lines_name_the_buttons},
        {"the_debug_switches_change_one_at_a_time", the_debug_switches_change_one_at_a_time},
        {"the_debug_switches_have_a_mark_each", the_debug_switches_have_a_mark_each},
        {"a_debug_build_marks_its_switches_in_the_status_bar", a_debug_build_marks_its_switches_in_the_status_bar},
        {"the_debug_screen_lists_the_switches_and_back", the_debug_screen_lists_the_switches_and_back},
        {"settings_offers_debug_last_only_in_a_debug_build", settings_offers_debug_last_only_in_a_debug_build},
        {"debug_on_settings_opens_the_switches_and_back_returns", debug_on_settings_opens_the_switches_and_back_returns},
        {"taps_on_the_debug_screen_change_a_switch_or_go_back", taps_on_the_debug_screen_change_a_switch_or_go_back},
        {"the_debug_button_and_screen_take_taps_where_drawn", the_debug_button_and_screen_take_taps_where_drawn},
        {"wifi_save_overrides_the_radios_power_save", wifi_save_overrides_the_radios_power_save},
        {"the_off_label_names_the_time_it_switched_off", the_off_label_names_the_time_it_switched_off},
        {"the_settings_buttons_sit_in_one_row_at_the_bottom", the_settings_buttons_sit_in_one_row_at_the_bottom},
        {"the_status_bar_says_off_when_switching_off", the_status_bar_says_off_when_switching_off},
        {"a_wake_resumes_the_page", a_wake_resumes_the_page},
        {"the_weather_station_is_a_setting_off_by_default", the_weather_station_is_a_setting_off_by_default},
        {"the_weather_station_is_active_only_on_battery", the_weather_station_is_active_only_on_battery},
        {"the_weather_station_asks_for_the_forecast_hourly", the_weather_station_asks_for_the_forecast_hourly},
        {"the_weather_station_runs_the_radio_only_for_a_forecast", the_weather_station_runs_the_radio_only_for_a_forecast},
        {"the_weather_station_redraws_each_minute_only_on_clock", the_weather_station_redraws_each_minute_only_on_clock},
        {"the_weather_station_says_no_wifi_instead_of_no_link",
         the_weather_station_says_no_wifi_instead_of_no_link},
        {"the_weather_station_says_so_on_the_page", the_weather_station_says_so_on_the_page},
        {"the_weather_station_does_not_sleep_for_no_network", the_weather_station_does_not_sleep_for_no_network},
        {"the_weather_station_leaves_the_time_off_home", the_weather_station_leaves_the_time_off_home},
        {"the_weather_station_pages_render_in_both_orientations", the_weather_station_pages_render_in_both_orientations},
        {"an_http_date_reads_as_utc_seconds", an_http_date_reads_as_utc_seconds},
        {"the_forecast_brings_the_citys_utc_offset", the_forecast_brings_the_citys_utc_offset},
        {"the_weather_station_sleeps_deeply_only_on_weather", the_weather_station_sleeps_deeply_only_on_weather},
        {"the_weather_station_sleeps_until_the_next_forecast", the_weather_station_sleeps_until_the_next_forecast},
        {"the_weather_station_keeps_its_failures_through_sleep", the_weather_station_keeps_its_failures_through_sleep},
        {"the_weather_station_keeps_the_forecast_through_sleep", the_weather_station_keeps_the_forecast_through_sleep},
        {"a_wake_without_failures_keeps_the_usual_retries", a_wake_without_failures_keeps_the_usual_retries},
        {"a_timer_wake_in_the_weather_station_fetches_at_once", a_timer_wake_in_the_weather_station_fetches_at_once},
        {"a_button_wake_in_the_weather_station_fetches_at_once", a_button_wake_in_the_weather_station_fetches_at_once},
        {"a_wake_fetch_keeps_the_failures_retry", a_wake_fetch_keeps_the_failures_retry},
        {"a_cable_wake_or_no_station_leaves_the_forecast_schedule",
         a_cable_wake_or_no_station_leaves_the_forecast_schedule},
        {"a_join_by_hand_in_the_weather_station_fetches_at_once",
         a_join_by_hand_in_the_weather_station_fetches_at_once},
        {"a_failed_join_or_no_station_leaves_the_forecast_schedule",
         a_failed_join_or_no_station_leaves_the_forecast_schedule},
        {"a_touch_after_a_quiet_minute_retries_a_failed_forecast",
         a_touch_after_a_quiet_minute_retries_a_failed_forecast},
        {"a_touch_leaves_a_good_forecast_and_further_touches_alone",
         a_touch_leaves_a_good_forecast_and_further_touches_alone},
    };
    for (const auto &[name, test] : tests) {
        const int before = g_failures;
        test();
        std::printf("%s %s\n", g_failures == before ? "ok  " : "FAIL", name);
    }
    std::printf("%zu tests, %d checks, %d failed\n", tests.size(), g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
