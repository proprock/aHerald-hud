#include "frame.h"

#include <cstdio>

#include "crc32.h"

namespace hud {

namespace {

int hex_value(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

}  // namespace

std::optional<std::string> parse_frame(std::string_view line)
{
    if (line.substr(0, kFramePrefix.size()) != kFramePrefix) return std::nullopt;
    std::string_view rest = line.substr(kFramePrefix.size());
    if (rest.size() < 10 || rest[8] != ' ') return std::nullopt;
    uint32_t expected = 0;
    for (size_t i = 0; i < 8; ++i) {
        const int digit = hex_value(rest[i]);
        if (digit < 0) return std::nullopt;
        expected = (expected << 4) | static_cast<uint32_t>(digit);
    }
    const std::string_view json = rest.substr(9);
    const uint32_t actual =
        crc32(reinterpret_cast<const uint8_t *>(json.data()), json.size());
    if (actual != expected) return std::nullopt;
    return std::string(json);
}

std::string make_frame(std::string_view json)
{
    char crc[9];
    std::snprintf(crc, sizeof crc, "%08lx",
                  static_cast<unsigned long>(
                      crc32(reinterpret_cast<const uint8_t *>(json.data()), json.size())));
    std::string frame(kFramePrefix);
    frame += crc;
    frame += ' ';
    frame += json;
    frame += '\n';
    return frame;
}

void LineBuffer::push(const uint8_t *data, size_t size,
                      const std::function<void(std::string_view)> &line)
{
    for (size_t i = 0; i < size; ++i) {
        const char c = static_cast<char>(data[i]);
        if (c == '\n') {
            if (!overlong_) line(buffer_);
            buffer_.clear();
            overlong_ = false;
        } else if (c == '\r') {
            continue;
        } else if (buffer_.size() >= kMaxLine) {
            overlong_ = true;
            buffer_.clear();
        } else if (!overlong_) {
            buffer_.push_back(c);
        }
    }
}

}  // namespace hud
