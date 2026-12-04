#include "networks.h"

#include <algorithm>
#include <memory>

#include "cJSON.h"

namespace hud {

namespace {

constexpr char kBlobVersion = 1;
constexpr size_t kMaxSsid = 32;
constexpr size_t kMaxPsk = 64;
constexpr size_t kMaxUrl = 255;

uint32_t latest(const std::vector<Network> &list)
{
    uint32_t used = 0;
    for (const Network &network : list) used = std::max(used, network.used);
    return used;
}

void put_text(std::string &blob, const std::string &text)
{
    blob += static_cast<char>(text.size());
    blob += text;
}

bool take_text(std::string_view &blob, size_t limit, std::string &text)
{
    if (blob.empty()) return false;
    const size_t size = static_cast<unsigned char>(blob[0]);
    if (size > limit || blob.size() < 1 + size) return false;
    text.assign(blob.substr(1, size));
    blob.remove_prefix(1 + size);
    return true;
}

}  // namespace

void Networks::save(const std::string &ssid, const std::string &psk, std::optional<std::string> url)
{
    const uint32_t now = latest(list) + 1;
    for (Network &network : list) {
        if (network.ssid != ssid) continue;
        network.psk = psk;
        if (url) network.url = *url;
        network.used = now;
        return;
    }
    Network added{ssid, psk, url.value_or(""), now};
    if (!url) {
        const auto last = std::max_element(list.begin(), list.end(), [](const Network &a, const Network &b) {
            return a.used < b.used;
        });
        if (last != list.end()) added.url = last->url;
    }
    if (list.size() >= kMaxNetworks) {
        list.erase(std::min_element(list.begin(), list.end(), [](const Network &a, const Network &b) {
            return a.used < b.used;
        }));
    }
    list.push_back(std::move(added));
}

bool Networks::forget(std::string_view ssid)
{
    const auto found = std::find_if(list.begin(), list.end(), [&](const Network &n) { return n.ssid == ssid; });
    if (found == list.end()) return false;
    list.erase(found);
    return true;
}

void Networks::mark_used(std::string_view ssid)
{
    const uint32_t now = latest(list) + 1;
    for (Network &network : list) {
        if (network.ssid == ssid) network.used = now;
    }
}

const Network *Networks::find(std::string_view ssid) const
{
    for (const Network &network : list) {
        if (network.ssid == ssid) return &network;
    }
    return nullptr;
}

std::vector<Network> choose(const Networks &networks, const std::vector<Heard> &heard)
{
    std::vector<std::pair<int, Network>> found;
    for (const Network &network : networks.list) {
        int best = 0;
        bool any = false;
        for (const Heard &one : heard) {
            if (one.ssid != network.ssid) continue;
            best = any ? std::max(best, one.rssi) : one.rssi;
            any = true;
        }
        if (any) found.emplace_back(best, network);
    }
    std::stable_sort(found.begin(), found.end(), [](const auto &a, const auto &b) {
        return a.first != b.first ? a.first > b.first : a.second.used > b.second.used;
    });
    std::vector<Network> order;
    for (auto &one : found) order.push_back(std::move(one.second));
    return order;
}

std::vector<Listed> wifi_list(const Networks &networks, const std::vector<Heard> &heard)
{
    std::vector<Listed> list;
    for (const Heard &one : heard) {
        if (one.ssid.empty()) continue;
        const auto same = std::find_if(list.begin(), list.end(), [&](const Listed &l) { return l.ssid == one.ssid; });
        if (same == list.end()) {
            list.push_back({one.ssid, one.rssi, one.open, networks.find(one.ssid) != nullptr});
        } else if (one.rssi > same->rssi) {
            same->rssi = one.rssi;
            same->open = one.open;
        }
    }
    std::stable_sort(list.begin(), list.end(), [](const Listed &a, const Listed &b) { return a.rssi > b.rssi; });
    if (list.size() > kMaxListed) list.resize(kMaxListed);
    return list;
}

int signal_bars(int rssi)
{
    if (rssi >= -55) return 4;
    if (rssi >= -65) return 3;
    if (rssi >= -75) return 2;
    if (rssi >= -85) return 1;
    return 0;
}

std::string encode_networks(const Networks &networks)
{
    std::string blob;
    blob += kBlobVersion;
    blob += static_cast<char>(networks.list.size());
    for (const Network &network : networks.list) {
        put_text(blob, network.ssid);
        put_text(blob, network.psk);
        put_text(blob, network.url);
        for (int shift = 0; shift < 32; shift += 8) blob += static_cast<char>((network.used >> shift) & 0xFF);
    }
    return blob;
}

std::optional<Networks> decode_networks(std::string_view blob)
{
    if (blob.size() < 2 || blob[0] != kBlobVersion) return std::nullopt;
    const size_t count = static_cast<unsigned char>(blob[1]);
    if (count > kMaxNetworks) return std::nullopt;
    blob.remove_prefix(2);
    Networks networks;
    for (size_t i = 0; i < count; ++i) {
        Network network;
        if (!take_text(blob, kMaxSsid, network.ssid) || network.ssid.empty() ||
            !take_text(blob, kMaxPsk, network.psk) || !take_text(blob, kMaxUrl, network.url) ||
            blob.size() < 4) {
            return std::nullopt;
        }
        for (int byte = 0; byte < 4; ++byte) {
            network.used |= static_cast<uint32_t>(static_cast<unsigned char>(blob[byte])) << (byte * 8);
        }
        blob.remove_prefix(4);
        networks.list.push_back(std::move(network));
    }
    if (!blob.empty()) return std::nullopt;
    return networks;
}

std::string networks_record(const Networks &networks)
{
    std::unique_ptr<cJSON, decltype(&cJSON_Delete)> root(cJSON_CreateObject(), cJSON_Delete);
    cJSON *list = cJSON_AddArrayToObject(root.get(), "networks");
    for (const Network &network : networks.list) {
        cJSON *item = cJSON_CreateObject();
        cJSON_AddStringToObject(item, "ssid", network.ssid.c_str());
        cJSON_AddStringToObject(item, "url", network.url.c_str());
        cJSON_AddBoolToObject(item, "open", network.psk.empty());
        cJSON_AddItemToArray(list, item);
    }
    std::unique_ptr<char, decltype(&cJSON_free)> text(cJSON_PrintUnformatted(root.get()), cJSON_free);
    return text ? std::string(text.get()) : std::string("{\"networks\":[]}");
}

std::string forgotten_record(bool forgotten)
{
    return forgotten ? "{\"forgotten\":true}" : "{\"forgotten\":false,\"reason\":\"unknown network\"}";
}

}  // namespace hud
