#pragma once

#include "esp_err.h"

namespace app {

// Reads frames from the USB-serial bridge (CH343P on UART0), says hello at boot and after three
// missed heartbeats, takes a provisioning record (the only place one is accepted) and answers a
// screenshot request with the frame on the panel (HUD-018; only here, never over Wi-Fi).
esp_err_t usb_link_start();

}  // namespace app
