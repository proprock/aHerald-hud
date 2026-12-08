#include "shot.h"

#include <algorithm>

#include "frame.h"

namespace hud {

size_t rle1_encode(const uint8_t *data, size_t size, uint8_t *out)
{
    size_t written = 0;
    size_t literal = 0;  // Bytes of the literal that ends at `i`.
    auto flush = [&](size_t end) {
        if (literal == 0) return;
        out[written++] = static_cast<uint8_t>(literal - 1);
        std::copy(data + end - literal, data + end, out + written);
        written += literal;
        literal = 0;
    };
    size_t i = 0;
    while (i < size) {
        size_t run = 1;
        while (i + run < size && run < 129 && data[i + run] == data[i]) ++run;
        if (run >= 3) {
            flush(i);
            out[written++] = static_cast<uint8_t>(0x80 + run - 2);
            out[written++] = data[i];
            i += run;
        } else {
            ++literal;
            ++i;
            if (literal == 128) flush(i);
        }
    }
    flush(i);
    return written;
}

std::string base64(const uint8_t *data, size_t size)
{
    static constexpr char kAlphabet[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve((size + 2) / 3 * 4);
    for (size_t i = 0; i < size; i += 3) {
        const size_t left = size - i;
        const uint32_t group = (static_cast<uint32_t>(data[i]) << 16) |
                               (left > 1 ? static_cast<uint32_t>(data[i + 1]) << 8 : 0) |
                               (left > 2 ? static_cast<uint32_t>(data[i + 2]) : 0);
        out += kAlphabet[(group >> 18) & 63];
        out += kAlphabet[(group >> 12) & 63];
        out += left > 1 ? kAlphabet[(group >> 6) & 63] : '=';
        out += left > 2 ? kAlphabet[group & 63] : '=';
    }
    return out;
}

std::string shot_chunk(const ShotReply &reply, size_t index)
{
    const size_t start = index * kShotChunkBytes;
    if (reply.encoded == nullptr || start >= reply.encoded_size) return "";
    const size_t size = std::min(kShotChunkBytes, reply.encoded_size - start);
    char crc[9];
    for (int i = 0; i < 8; ++i) {
        crc[i] = "0123456789abcdef"[(reply.crc >> (28 - 4 * i)) & 0xF];
    }
    crc[8] = '\0';
    std::string json = "{\"shot\":{\"id\":" + std::to_string(reply.id) +
                       ",\"w\":" + std::to_string(reply.width) +
                       ",\"h\":" + std::to_string(reply.height) + ",\"enc\":\"rle1\",\"crc\":\"" +
                       crc + "\",\"i\":" + std::to_string(index) +
                       ",\"n\":" + std::to_string(reply.chunks()) + ",\"d\":\"" +
                       base64(reply.encoded + start, size) + "\"}}";
    return make_frame(json);
}

std::string shot_refusal(uint32_t id, std::string_view error)
{
    return make_frame("{\"shot\":{\"id\":" + std::to_string(id) + ",\"error\":\"" +
                      std::string(error) + "\"}}");
}

std::string hello_record(std::string_view firmware, bool debug_log)
{
    return "{\"hello\":{\"fw\":\"" + std::string(firmware) +
           "\",\"proto\":[1],\"w\":800,\"h\":480,\"caps\":[\"shot\",\"show\",\"networks\",\"diag\"" +
           (debug_log ? ",\"log\"" : "") + "]}}";
}

}  // namespace hud
