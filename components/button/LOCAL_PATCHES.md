# Local patches

This component is based on `espressif/button` 4.1.6.

Local changes:

- Make the GPIO power-save interrupt cache-safe. The ISR only defers work with
  `xTimerPendFunctionCallFromISR()`. Restarting the button timer and disabling
  GPIO wakeup are handled outside the ISR so button wakeups cannot execute flash
  code while the cache is disabled.
- Accept a GPIO ISR service that is already installed (`ESP_ERR_INVALID_STATE`
  from `gpio_install_isr_service()`): the Sticky's `board_init()` installs it
  before the buttons, and with power save on (HUD-043) the component's own
  install failed, and its error path then freed the button twice and the
  device restarted in a loop.
