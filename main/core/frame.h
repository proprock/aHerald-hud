#pragma once

// USB framing of the aHerald HUD protocol v1: one `AHUD1 <crc32> <json>\n` per line
// (docs/hud-protocol.md in the aHerald repository).

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>

namespace hud {

constexpr std::string_view kFramePrefix = "AHUD1 ";
// The longest line kept; a longer one is dropped whole.
constexpr size_t kMaxLine = 4096;

// The JSON of a valid frame line (without its newline), or nothing for a log line, a bad CRC or a
// malformed frame.
std::optional<std::string> parse_frame(std::string_view line);

// A frame for `json`, ending with a newline.
std::string make_frame(std::string_view json);

// Splits a byte stream into lines; strips `\r` and drops lines longer than kMaxLine.
class LineBuffer {
public:
    void push(const uint8_t *data, size_t size, const std::function<void(std::string_view)> &line);

private:
    std::string buffer_;
    bool overlong_ = false;
};

}  // namespace hud
