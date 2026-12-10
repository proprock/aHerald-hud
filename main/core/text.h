#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include "message.h"

namespace hud {

// Characters the pages draw beyond printable ASCII, each one byte so widths stay a count of bytes:
// the degree sign (a small ring), the bullet (a dot in the middle of the line), a sun and a moon.
// ascii_fold never lets any in from outside (HUD-017).
constexpr char kDegree = '\x7f';
constexpr char kBullet = '\x1f';
// The sun and the moon before the day's high and the night's low (HUD-017).
constexpr char kSun = '\x1e';
constexpr char kMoon = '\x1d';
// The Weather page's symbols in place of words (HUD-077, HUD-079): the wind, the pressure (a gauge),
// the visibility (an eye), the UV index (a sun's outline), the room (a house), sunrise and sunset (a
// sun on the horizon with an arrow up or down), the day's length (an hourglass), rain (a drop),
// snow (a flake) and the air quality (a leaf).
constexpr char kWind = '\x1c';
constexpr char kPressure = '\x1b';
constexpr char kEye = '\x1a';
constexpr char kUv = '\x19';
constexpr char kHouse = '\x18';
constexpr char kSunrise = '\x17';
constexpr char kSunset = '\x16';
constexpr char kDaylight = '\x15';
constexpr char kDrop = '\x14';
constexpr char kFlake = '\x13';
constexpr char kLeaf = '\x12';

// The text the 5x7 ASCII font can draw: printable ASCII kept, each other UTF-8 character replaced
// by one '?', control characters dropped, at most `max_chars` characters.
std::string ascii_fold(std::string_view utf8, size_t max_chars);

// A compact elapsed time or countdown: "now", "45s", "12m", "3h05m", "2d4h". Negative is "now".
std::string format_duration(int64_t seconds);

// `head`, `middle` and `tail` joined by spaces in at most `max_chars`: `middle` is cut first, so the
// agent and its state stay whole (HUD-058); the end only when they alone do not fit.
std::string join_cut(const std::string &head, const std::string &middle, const std::string &tail, size_t max_chars);

// ASCII letters in upper case.
std::string upper(std::string value);

// The state as the pages write it: "WAITS", "WORKS", "DONE", "IDLE".
const char *state_word(State state);

// A percentage as the tray writes it: at most two decimals, none when whole ("0.74", "12.5",
// "100"); at most 9999.
std::string format_percent(double percent);

}  // namespace hud
