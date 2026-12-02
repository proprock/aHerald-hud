#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace hud {

// The text the 5x7 ASCII font can draw: printable ASCII kept, each other UTF-8 character replaced
// by one '?', control characters dropped, at most `max_chars` characters.
std::string ascii_fold(std::string_view utf8, size_t max_chars);

// A compact elapsed time or countdown: "now", "45s", "12m", "3h05m", "2d4h". Negative is "now".
std::string format_duration(int64_t seconds);

}  // namespace hud
