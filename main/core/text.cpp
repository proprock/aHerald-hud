#include "text.h"

#include <cstdio>

namespace hud {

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
        // Skip the continuation bytes of one multi-byte character.
        size_t length = (c & 0xE0) == 0xC0 ? 2 : (c & 0xF0) == 0xE0 ? 3 : (c & 0xF8) == 0xF0 ? 4 : 1;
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

}  // namespace hud
