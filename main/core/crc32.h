#pragma once

#include <cstddef>
#include <cstdint>

namespace hud {

// IEEE CRC-32 (reflected, polynomial 0xEDB88320), as aHerald's src/hud_link.rs computes it.
uint32_t crc32(const uint8_t *data, size_t size);

}  // namespace hud
