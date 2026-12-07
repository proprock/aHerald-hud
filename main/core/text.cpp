#include "text.h"

#include <algorithm>
#include <cstdio>

namespace hud {

namespace {

// ASCII for U+00C0 to U+017F (Latin-1 Supplement letters and Latin Extended-A): the letter without
// its marks ("ó" is "o", "ł" is "l"), ligatures spelled out ("ß" is "ss").
const char *const kLatinFold[] = {"A", "A", "A", "A", "A", "A", "AE", "C", "E", "E", "E", "E", "I", "I", "I", "I", "D", "N", "O", "O", "O", "O", "O", "x", "O", "U", "U", "U", "U", "Y", "TH", "ss", "a", "a", "a", "a", "a", "a", "ae", "c", "e", "e", "e", "e", "i", "i", "i", "i", "d", "n", "o", "o", "o", "o", "o", "/", "o", "u", "u", "u", "u", "y", "th", "y", "A", "a", "A", "a", "A", "a", "C", "c", "C", "c", "C", "c", "C", "c", "D", "d", "D", "d", "E", "e", "E", "e", "E", "e", "E", "e", "E", "e", "G", "g", "G", "g", "G", "g", "G", "g", "H", "h", "H", "h", "I", "i", "I", "i", "I", "i", "I", "i", "I", "i", "IJ", "ij", "J", "j", "K", "k", "k", "L", "l", "L", "l", "L", "l", "L", "l", "L", "l", "N", "n", "N", "n", "N", "n", "n", "N", "n", "O", "o", "O", "o", "O", "o", "OE", "oe", "R", "r", "R", "r", "R", "r", "S", "s", "S", "s", "S", "s", "S", "s", "T", "t", "T", "t", "T", "t", "U", "u", "U", "u", "U", "u", "U", "u", "U", "u", "U", "u", "W", "w", "Y", "y", "Y", "Z", "z", "Z", "z", "Z", "z", "s"};

// Latin for the lower-case Cyrillic letters U+0430 to U+045F, Russian first; letters Russian and
// Ukrainian share read the Russian way, soft and hard signs drop (HUD-027).
const char *const kCyrillicFold[] = {
    "a", "b", "v", "g", "d", "e", "zh", "z", "i", "y", "k", "l", "m", "n", "o", "p",
    "r", "s", "t", "u", "f", "kh", "ts", "ch", "sh", "shch", "", "y", "", "e", "yu", "ya",
    "e", "e", "dj", "g", "ye", "dz", "i", "yi", "j", "lj", "nj", "c", "k", "i", "u", "dz"};

// The lower-case form of a Cyrillic letter, or 0 for none we spell.
unsigned cyrillic_lower(unsigned code)
{
    if (code >= 0x410 && code < 0x430) return code + 0x20;
    if (code >= 0x400 && code < 0x410) return code + 0x50;
    if (code >= 0x430 && code < 0x460) return code;
    if (code == 0x490 || code == 0x491) return 0x491;
    return 0;
}

// The code point of a two-byte UTF-8 character at `at`, or 0.
unsigned two_byte_code(std::string_view utf8, size_t at)
{
    if (at + 1 >= utf8.size()) return 0;
    const unsigned char c = static_cast<unsigned char>(utf8[at]);
    if ((c & 0xE0) != 0xC0) return 0;
    return ((c & 0x1Fu) << 6) | (static_cast<unsigned char>(utf8[at + 1]) & 0x3Fu);
}

// Whether the character at `at` is a letter, and an upper-case one.
bool letter_at(std::string_view utf8, size_t at, bool &upper)
{
    if (at >= utf8.size()) return false;
    const unsigned char c = static_cast<unsigned char>(utf8[at]);
    if (c < 0x80) {
        upper = c >= 'A' && c <= 'Z';
        return upper || (c >= 'a' && c <= 'z');
    }
    const unsigned code = two_byte_code(utf8, at);
    const unsigned lower = cyrillic_lower(code);
    upper = lower != 0 && lower != code;
    return lower != 0;
}

}  // namespace

std::string ascii_fold(std::string_view utf8, size_t max_chars)
{
    std::string out;
    bool last_upper = false;  // the last letter written was a capital
    for (size_t i = 0; i < utf8.size() && out.size() < max_chars;) {
        const unsigned char c = static_cast<unsigned char>(utf8[i]);
        if (c < 0x80) {
            if (c >= 0x20 && c < 0x7F) out.push_back(static_cast<char>(c));
            last_upper = c >= 'A' && c <= 'Z';
            ++i;
            continue;
        }
        // One multi-byte character: a Latin letter loses its marks, a Cyrillic one is spelled in
        // Latin, anything else is '?'.
        size_t length = (c & 0xE0) == 0xC0 ? 2 : (c & 0xF0) == 0xE0 ? 3 : (c & 0xF8) == 0xF0 ? 4 : 1;
        if (length == 2 && i + 1 < utf8.size()) {
            const unsigned code = two_byte_code(utf8, i);
            if (const unsigned lower = cyrillic_lower(code)) {
                std::string latin = kCyrillicFold[lower == 0x491 ? 3 : lower - 0x430];
                const bool upper = lower != code;
                if (upper && !latin.empty()) {
                    // All capitals within an upper-case word ("YULYA"), else only the first ("Yula").
                    bool next_upper = false;
                    const bool next_letter = letter_at(utf8, i + length, next_upper);
                    const bool word_upper = next_upper || (last_upper && !next_letter);
                    for (size_t k = 0; k < latin.size(); ++k) {
                        if (k == 0 || word_upper) latin[k] = static_cast<char>(latin[k] - 'a' + 'A');
                    }
                }
                if (!latin.empty()) last_upper = upper;
                out.append(latin.substr(0, max_chars - out.size()));
                i += length;
                continue;
            }
            last_upper = false;
            if (code >= 0xC0 && code < 0x180) {
                const std::string_view folded = kLatinFold[code - 0xC0];
                out.append(folded.substr(0, max_chars - out.size()));
                i += length;
                continue;
            }
        }
        out.push_back('?');
        last_upper = false;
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
        // A smaller unit of zero is left out: "2h", not "2h00m" (HUD-055).
        const long long minutes = (seconds % 3600) / 60;
        if (minutes == 0) std::snprintf(text, sizeof text, "%lldh", static_cast<long long>(seconds / 3600));
        else std::snprintf(text, sizeof text, "%lldh%02lldm", static_cast<long long>(seconds / 3600), minutes);
    } else {
        const long long hours = (seconds % 86400) / 3600;
        if (hours == 0) std::snprintf(text, sizeof text, "%lldd", static_cast<long long>(seconds / 86400));
        else std::snprintf(text, sizeof text, "%lldd%lldh", static_cast<long long>(seconds / 86400), hours);
    }
    return text;
}

std::string join_cut(const std::string &head, const std::string &middle, const std::string &tail, size_t max_chars)
{
    const std::string ends = head + " " + tail;
    if (!middle.empty() && ends.size() + 1 < max_chars) {
        std::string cut = middle.substr(0, max_chars - ends.size() - 1);
        while (!cut.empty() && cut.back() == ' ') cut.pop_back();
        if (!cut.empty()) return head + " " + cut + " " + tail;
    }
    return ends.substr(0, max_chars);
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
