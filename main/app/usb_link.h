#pragma once

#include <string>

#include "esp_err.h"
#include "message.h"

namespace app {

// Reads frames from the USB-serial bridge (CH343P on UART0), says hello at boot and after three
// missed heartbeats, takes a provisioning record and the saved networks' list and forget requests
// (the only place they are accepted, HUD-034) and answers a screenshot request with the frame on
// the panel (HUD-018; only here, never over Wi-Fi).
esp_err_t usb_link_start();

// The latest request to show a page (HUD-019), once; false when none waits.
bool usb_link_take_show(hud::ShowRequest &request);

// The latest request for the diagnostics (HUD-059), once: its id; 0 when none waits.
uint32_t usb_link_take_diag();

// Sends one frame line to the host; safe from any task (the UART driver writes a line whole).
void usb_link_send(const std::string &line);

}  // namespace app
