#include "text.h"

#include <algorithm>
#include <cstdio>

namespace hud {

namespace {

// ASCII for U+00C0 to U+017F (Latin-1 Supplement letters and Latin Extended-A): the letter without
// its marks ("ó" is "o", "ł" is "l"), ligatures spelled out ("ß" is "ss").
const char *const kLatinFold[] = {"A", "A", "A", "A", "A", "A", "AE", "C", "E", "E", "E", "E", "I", "I", "I", "I", "D", "N", "O", "O", "O", "O", "O", "x", "O", "U", "U", "U", "U", "Y", "TH", "ss", "a", "a", "a", "a", "a", "a", "ae", "c", "e", "e", "e", "e", "i", "i", "i", "i", "d", "n", "o", "o", "o", "o", "o", "/", "o", "u", "u", "u", "u", "y", "th", "y", "A", "a", "A", "a", "A", "a", "C", "c", "C", "c", "C", "c", "C", "c", "D", "d", "D", "d", "E", "e", "E", "e", "E", "e", "E", "e", "E", "e", "G", "g", "G", "g", "G", "g", "G", "g", "H", "h", "H", "h", "I", "i", "I", "i", "I", "i", "I", "i", "I", "i", "IJ", "ij", "J", "j", "K", "k", "k", "L", "l", "L", "l", "L", "l", "L", "l", "L", "l", "N", "n", "N", "n", "N", "n", "n", "N", "n", "O", "o", "O", "o", "O", "o", "OE", "oe", "R", "r", "R", "r", "R", "r", "S", "s", "S", "s", "S", "s", "S", "s", "T", "t", "T", "t", "T", "t", "U", "u", "U", "u", "U", "u", "U", "u", "U", "u", "U", "u", "W", "w", "Y", "y", "Y", "Z", "z", "Z", "z", "Z", "z", "s"};

}  // namespace

std::string ascii_fold(std::string_view utf8, size_t max_chars)
{
    std::string out;
    for (size_t i = 0; i < utf8.size() && out.size() < max_chars;) {
        const unsigned char c = static_cast<unsigned char>(utf8[i]);
        if (c < 0x80) {
            if (c >= 0x20 && c < 0x7F) out.push_back(static_cast<char>(c));
            ++i;
            continue;
        }
        // One multi-byte character: a Latin letter loses its marks, anything else is '?'.
        size_t length = (c & 0xE0) == 0xC0 ? 2 : (c & 0xF0) == 0xE0 ? 3 : (c & 0xF8) == 0xF0 ? 4 : 1;
        if (length == 2 && i + 1 < utf8.size()) {
            const unsigned code = ((c & 0x1Fu) << 6) | (static_cast<unsigned char>(utf8[i + 1]) & 0x3Fu);
            if (code >= 0xC0 && code < 0x180) {
                const std::string_view folded = kLatinFold[code - 0xC0];
                out.append(folded.substr(0, max_chars - out.size()));
                i += length;
                continue;
            }
        }
        out.push_back('?');
        i += length;
    }
    return out;
}

std::string format_duration(int64_t seconds)
{
    char text[24];
    if (seconds <= 0) return "now";
    if (seconds < 60) {
        std::snprintf(text, sizeof text, "%llds", static_cast<long long>(seconds));
    } else if (seconds < 3600) {
        std::snprintf(text, sizeof text, "%lldm", static_cast<long long>(seconds / 60));
    } else if (seconds < 86400) {
        std::snprintf(text, sizeof text, "%lldh%02lldm", static_cast<long long>(seconds / 3600),
                      static_cast<long long>((seconds % 3600) / 60));
    } else {
        std::snprintf(text, sizeof text, "%lldd%lldh", static_cast<long long>(seconds / 86400),
                      static_cast<long long>((seconds % 86400) / 3600));
    }
    return text;
}

std::string upper(std::string value)
{
    for (char &c : value) {
        if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
    }
    return value;
}

const char *state_word(State state)
{
    switch (state) {
    case State::NeedsYou: return "WAITS";
    case State::Working: return "WORKS";
    case State::Done: return "DONE";
    case State::Idle: return "IDLE";
    }
    return "";
}

std::string format_percent(double percent)
{
    char number[24];
    std::snprintf(number, sizeof number, "%.2f", std::min(percent, 9999.0));
    std::string figure = number;
    while (figure.back() == '0') figure.pop_back();
    if (figure.back() == '.') figure.pop_back();
    return figure;
}

}  // namespace hud
