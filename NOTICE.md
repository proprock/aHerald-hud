# Third-party code

From [Seeed-Projects/OSHW-reTerminal-Sticky](https://github.com/Seeed-Projects/OSHW-reTerminal-Sticky)
at commit `53b67d8` (MIT License, Copyright (c) 2026 Seeed Studio):

- `components/seeed_epaper`: unchanged, except that `driver/ssd1677.c` skips the standby command
  after a partial refresh that already powered the controller down (it timed out after 8 s).
- `components/debug_logging`: unchanged.
- `components/gt911` (GT911 touch controller driver): unchanged.
- `components/pcf8563` (PCF8563 real-time clock driver): unchanged. `main/app/rtc.cpp` attaches it
  to the sensor bus as `examples/esp-idf/dashboard/main/devices/sticky_rtc.cpp` does.
- `main/app/touch_panel.cpp`: adapted from `examples/esp-idf/dashboard/main/devices/sticky_touch.cpp`
  (power-up, bus, 30 ms polling and the coordinate transform); finished strokes go to a queue for
  the display loop instead of being classified there.
- `components/button` (Espressif's button component as shipped there; Apache-2.0, see its
  `license.txt`): unchanged.
- `main/seeed/`: `board`, `canvas`, `font`, `pin_config.h`, `sticky_buttons`, `sticky_buzzer`,
  `sticky_charger`, `sticky_display`, `sticky_imu` and `sticky_sht40` from
  `examples/esp-idf/dashboard/main`, unchanged except that `canvas.h` exposes the buffer's
  `capacity()`; `sticky_buttons` and `sticky_imu` post to this
  project's `main/app/app_event.h`.

The MIT License text of that repository:

```
MIT License

Copyright (c) 2026 Seeed Studio

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```
