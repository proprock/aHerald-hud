#pragma once

// A screenshot over USB (HUD-018; aHerald's docs/hud-protocol.md, "Screenshot (USB only)"): the
// frame last sent to the panel goes back to the host on its `{"shot":<id>}` request, compressed with
// `rle1` and cut into base64 chunks that fit the 4096-byte line limit.

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace hud {

// Compressed bytes in every chunk but the last (3072 base64 characters).
constexpr size_t kShotChunkBytes = 2304;

// The most bytes rle1_encode makes of `size` bytes.
constexpr size_t rle1_bound(size_t size) { return size + size / 128 + 1; }

// `rle1` as aHerald's reference encoder writes it: 3 to 129 equal bytes are a run packet
// (0x80 + count - 2, byte), the rest literals of at most 128 bytes (count - 1, bytes). Writes into
// `out`, which holds at least rle1_bound(size) bytes; returns the bytes written.
size_t rle1_encode(const uint8_t *data, size_t size, uint8_t *out);

// Standard base64 (RFC 4648) with padding.
std::string base64(const uint8_t *data, size_t size);

// A reply ready to send: a frame of `width` x `height` (rows of (width + 3) / 4 bytes) whose raw
// bytes have CRC-32 `crc`, compressed into `encoded`, which it does not own.
struct ShotReply {
    uint32_t id = 0;
    int width = 0;
    int height = 0;
    uint32_t crc = 0;
    const uint8_t *encoded = nullptr;
    size_t encoded_size = 0;

    size_t chunks() const { return (encoded_size + kShotChunkBytes - 1) / kShotChunkBytes; }
};

// The frame line, newline included, of chunk `index` (below chunks()).
std::string shot_chunk(const ShotReply &reply, size_t index);

// The frame line refusing request `id`: `error` is "no_frame" or "busy".
std::string shot_refusal(uint32_t id, std::string_view error);

// The hello record for firmware version `firmware`, naming its caps: "log" only for a build with
// the debug log (`debug_log`, AHUD_DEBUG_LOG, HUD-059).
std::string hello_record(std::string_view firmware, bool debug_log);

}  // namespace hud
