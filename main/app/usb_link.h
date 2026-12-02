#pragma once

#include "esp_err.h"

namespace app {

// Reads frames from the USB-serial bridge (CH343P on UART0), says hello at boot and after three
// missed heartbeats, and takes a provisioning record (the only place one is accepted).
esp_err_t usb_link_start();

}  // namespace app
