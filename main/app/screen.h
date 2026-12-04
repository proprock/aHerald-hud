#pragma once

// The upright frame last sent to the panel, kept for a screenshot over USB (HUD-018). The display
// loop owns the buffer and writes it only inside screen_update; the USB task reads it only inside
// screen_read, so it never sees half a frame.

#include <cstddef>
#include <cstdint>
#include <functional>

#include "esp_err.h"

namespace app {

// Registers the display loop's buffer of `size` bytes. Without it (no memory for the lock) the
// device works as before and answers a screenshot with "no_frame".
esp_err_t screen_init(const uint8_t *frame, size_t size);

// Runs `update`, which writes the frame, under the lock, and records its size: `width` x `height`,
// rows of (width + 3) / 4 bytes.
void screen_update(int width, int height, const std::function<void()> &update);

// Calls `read` with the frame under the lock; returns false, without calling it, before the first
// frame or without screen_init.
bool screen_read(const std::function<void(const uint8_t *data, int width, int height)> &read);

}  // namespace app
