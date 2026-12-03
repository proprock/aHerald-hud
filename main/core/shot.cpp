#include "shot.h"

namespace hud {

size_t rle1_encode(const uint8_t *, size_t, uint8_t *) { return 0; }

std::string base64(const uint8_t *, size_t) { return ""; }

std::string shot_chunk(const ShotReply &, size_t) { return ""; }

std::string shot_refusal(uint32_t, std::string_view) { return ""; }

std::string hello_record(std::string_view) { return ""; }

}  // namespace hud
