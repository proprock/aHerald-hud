#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include "message.h"

namespace hud {

// The text the 5x7 ASCII font can draw: printable ASCII kept, each other UTF-8 character replaced
// by one '?', control characters dropped, at most `max_chars` characters.
std::string ascii_fold(std::string_view utf8, size_t max_chars);

// A compact elapsed time or countdown: "now", "45s", "12m", "3h05m", "2d4h". Negative is "now".
std::string format_duration(int64_t seconds);

// ASCII letters in upper case.
std::string upper(std::string value);

// The state as the pages write it: "WAITS", "WORKS", "DONE", "IDLE".
const char *state_word(State state);

// A percentage as the tray writes it: at most two decimals, none when whole ("0.74", "12.5",
// "100"); at most 9999.
std::string format_percent(double percent);

}  // namespace hud
