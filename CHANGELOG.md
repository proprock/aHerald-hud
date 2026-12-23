# Changelog

Notable changes to the aHerald HUD firmware for the Seeed reTerminal Sticky. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/); versions follow the rule in
`RELEASE.md` (0.N.M becomes 0.(N+F).(M+B) for F features and B bug fixes). Each release names the aHerald version it needs.

## [Unreleased]

## [0.53.13] - 2026-12-23

Needs aHerald 0.21.0 or newer; aHerald 0.27.3 or newer for the screenshot, the show request,
dismissed waits and the networks' list and forget; aHerald 0.30.5 or newer for the diagnostics, the
debug log and `--hud-show usage`.

### Added

- WEATHER STATION in Settings, off by default: on battery the device asks aHerald nothing and turns the
  radio on only for the forecast, once an hour; the status bar shows the forecast's time, `WEATHER
  HH:MM`, and says `NO WI-FI` once the last try found no network. The cable ends the mode at once
  (HUD-087, HUD-092).
- In that mode the clock and the offset from UTC, summer time included, come from the forecast's reply
  (HUD-088).
- In that mode the Weather page sleeps deeply between forecasts and a timer wakes it; the last forecast
  stays on the panel. A button's wake fetches a fresh one at once, as do a network joined on the Wi-Fi
  screen and, after a failed try, the first press or touch in a minute (HUD-089, HUD-090, HUD-092).
- AGENTS in Settings: which harnesses' events and which agents' usage the pages show, two of each at
  most; the Dashboard, Agent, Usage and Home follow (HUD-080, HUD-081).
- The Weather page shows the pressure, visibility, UV index, sunrise, sunset and day length, what the
  day feels like and its precipitation, with symbols (HUD-077), seven days in the forecast view
  (HUD-078) and today's air quality, from one more Open-Meteo request (HUD-079).
- A debug build marks its six DEBUG switches in the status bar, right of the time on every page:
  a square each in the DEBUG screen's order, filled while on, empty while off, WI-FI SAVE half
  filled at MIN (HUD-076). Release builds are unchanged.
- A debug build writes a core dump to flash on a panic and logs its task, PC and backtrace at the
  next start; read it with `idf.py coredump-info` (HUD-082). The partition table gains a 256 KB
  `coredump` partition at 0x810000: a Sticky flashed before needs `idf.py partition-table-flash`
  once. Release builds write no dump.

### Changed

- Settings shows its items in two columns when the device lies wide (HUD-086).
- The debug log, with DEBUG in Settings and the current's spikes, is on in every build but an
  official release: a plain `idf.py build` keeps it, the `Release` workflow leaves it out with
  `-DAHUD_DEBUG_LOG=OFF` (HUD-075). Released images are unchanged.

### Fixed

- After a restart the fuel gauge, the RTC and the accelerometer could stay unanswered until the
  next one: an empty battery, no clock, charging to full. Boot frees the sensor bus if a sensor
  holds it, and a gauge or RTC missing at boot is looked for again, a minute after boot and then
  up to every 15 minutes (HUD-083).

### Known limitations

- Putting the cable in while the weather station sleeps deeply has once crashed the device; it restarted
  by itself, but showed an empty battery for over a minute (HUD-091).
- The first diagnostics request after the device starts may go unanswered; asking again answers (HUD-061).

## [0.42.12] - 2026-12-09

Needs aHerald 0.21.0 or newer; aHerald 0.27.3 or newer for the screenshot, the show request,
dismissed waits and the networks' list and forget; aHerald 0.30.5 or newer for the diagnostics, the
debug log and `--hud-show usage`. Known limitation: the first diagnostics request after the device
starts may go unanswered; asking again answers (HUD-061).

### Added

- In a debug build Settings ends with DEBUG, a screen of switches for measuring the draw on
  battery: aHerald's polls, the weather, the Wi-Fi radio, its power save, the accelerometer and the
  minute redraw, each turned off by hand until the next start (HUD-065).

- The debug log follows spikes of the gauge's current on battery from 150 mA: their start, a
  reading every 50 s while they last and their end with its length, peak and the charge used
  (HUD-064). Debug builds only.

- The device opens the page it last showed after any start: a firmware update, RST, a power loss,
  POWER OFF and on, a wake from deep sleep; the page is kept in NVS once it stayed 10 s (HUD-072).
  The first frame stands as the device does: a start waits up to half a second for the
  accelerometer instead of drawing in landscape and turning (HUD-074).

- About's SYSTEM view shows the main task's stack, the most used since the start of its size
  (`STACK 4.2K OF 16K`), and the diagnostics send `stack_used` and `stack_size` (HUD-071).

- Settings' SLEEP, POWER OFF, DEBUG and BACK take taps only within their borders (HUD-070).

- A task watchdog on the display loop: a loop stuck for 60 s restarts the device and the problem
  log names the stage it was in; a debug build logs each new peak of the main task's stack, and
  every build stops at the first write past the stack's end (HUD-066).

### Fixed

- The diagnostics' `charging` and the power log's charging mark no longer hold on battery, where
  nothing charges; they held eco charge's decision (HUD-064).

- A crash with the cable in no longer restarts the device in a loop until RST: interrupts left
  armed by the crashed run are cleared at boot. The Dashboard no longer overflows the display
  loop's stack, now 16 KB (HUD-066).

- Pulling the cable drops the USB icon at once: `NO LINK`, or Wi-Fi after its first poll, instead
  of USB until the data went stale (HUD-069).

- A device the cable woke no longer waits for aHerald's next change once aHerald has the port open:
  on the cable it says hello every second until the data comes over it (HUD-073, HUD-074). aHerald
  itself may take a while to open a port that appeared (aHerald's AH-373).

## [0.37.9] - 2026-12-08

Needs aHerald 0.21.0 or newer; aHerald 0.27.3 or newer for the screenshot, the show request,
dismissed waits and the networks' list and forget; aHerald 0.30.5 or newer for the diagnostics, the
debug log and `--hud-show usage`. Known limitation: the first diagnostics request after the device
starts may go unanswered; asking again answers (HUD-061).

### Added

- Diagnostics over USB: `aherald --hud-diag PATH` (aHerald with AH-367) gets the system's, the
  battery's and the link's state, the problem log and a power log of five-minute rows over the last
  24 hours, kept through deep sleep and restarts (HUD-059).
- A debug log over USB: `aherald --hud-log PATH [--since N]` (aHerald with AH-367) reads about 3400
  numbered events from PSRAM, kept through a restart but not deep sleep: Wi-Fi, polls, refreshes,
  the link, inputs, starts, sleeps and problems (HUD-059). Only in a build with
  `-DAHUD_DEBUG_LOG=ON`; release builds compile it out.
- Starts and sleeps go into the problem log, with why the device started and what woke it (HUD-059).

### Changed

- The problem log keeps the last twenty problems through deep sleep and restarts instead of a
  hundred since boot; LOG reads NONE when it is empty and EARLIER for a problem from an earlier start
  whose time is not known (HUD-059).
- The quota page is `USAGE` on Home, as Claude Code's `/usage`; aHerald 0.30.5 asks for it as
  `usage`, and `quota` from an older aHerald still shows it (HUD-062).

### Fixed

- The page now turns while you walk with the device: the turn follows the direction of gravity
  smoothed over every accelerometer sample, read through its FIFO with no extra wake-ups, so a walk's
  jolts no longer hold it back while a hand still turning does, and it turns leaning up to about 70
  degrees back (HUD-060).

## [0.35.8] - 2026-12-07

Needs aHerald 0.21.0 or newer; aHerald 0.27.3 or newer for the screenshot, the show request,
dismissed waits and the networks' list and forget. The settings moved (HUD-039): a Sticky on 0.20.2
or older moves them by hand once before flashing (README, Install).

### Added

- CLICK SOUND in Settings, off by default: a short click for each button press, tap and swipe, a
  longer one when OK held fires (HUD-042). Settings items are now MASCOTS, WAIT SOUND, CLICK SOUND,
  CITY, WI-FI.
- The wait sound's volume, OFF, LOW, MID or HIGH, and quieter clicks; a sound setting plays what was
  chosen (HUD-047).
- Power on battery (HUD-043): light sleep held over refreshes and beeps, the CPU at 40 MHz while
  the device lies still, the joined radio listening about once a second, buttons and touch waking it
  by their lines, turns read once a second, polls backing off while they fail; About measures the
  last run on battery and the battery's current.
- Deep sleep on battery when no saved network is in reach; a button or the cable wakes it, back on
  the page it slept on (HUD-044).
- Eco charge: on the cable the battery is held between 60 and 80 % (HUD-045).
- Debug pages from About: OK steps About, SYSTEM (the system, the battery and the link) and LOG (the
  last problems since boot), UP and DOWN step round their screens (HUD-046, HUD-048, HUD-052); a
  show request over USB opens them (HUD-051).
- SLEEP and POWER OFF at the bottom of Settings, each pressed twice to act (HUD-049).
- Quota's pace and burn graph: four views (bars, bars with the pace, the burn graph, figures), and
  the Dashboard's blocks follow the view chosen on Quota (HUD-054).
- A finger held 0.8 s acts as OK held, and a swipe down asks aHerald and the forecast for fresh
  data now (HUD-056).

### Changed

- OK held acts after 0.8 s instead of 2 s (HUD-041).
- The release image is one `aherald-hud-vX.Y.Z.bin` written at 0x0 again, and the settings moved
  after the app (NVS at 0x800000, the app's room from 1.5 to 8 MB), so the image never covers them
  (HUD-039). A Sticky on 0.20.2 or older moves its settings by hand once: README, Install.
- A session's state is a thin ring with a sign inside (HUD-040).
- The Dashboard's weather symbol and temperature are larger standing wide: the wind follows the
  day's range on one line and the forecast's age is small (HUD-057).

### Fixed

- A long session name and folder wrap onto two lines instead of shrinking (HUD-028).
- A tap lands where the finger is: the GT911 reports it 13 px low (HUD-050).
- The page turns while the device leans out of the upright plane (HUD-053).
- Durations leave out a smaller unit of zero: `3d`, not `3d0h` (HUD-055).
- The Dashboard's agent line is cut, not shrunk below the small text size, keeping the agent and
  its state whole (HUD-058).

## [0.20.2] - 2026-12-04

Needs aHerald 0.21.0 or newer; aHerald 0.27.3 or newer for the screenshot, the show request,
dismissed waits and the networks' list and forget. Contains everything listed under 0.20.1, which
was tagged but not published. Save the settings before flashing (README, Install).

### Fixed

- The release image no longer erases the device's settings: it is now an Intel HEX file
  (`aherald-hud-vX.Y.Z.hex`) that writes the bootloader, the partition table and the app and leaves
  NVS alone, so saved networks, the token, the city and the page settings survive an update. The
  `.bin` up to 0.20.1 covered NVS with blank bytes (HUD-038). 0.20.1 was tagged but not published
  for this reason.

## [0.20.1] - 2026-12-04

Needs aHerald 0.21.0 or newer, as 0.2.0 did; aHerald 0.27.3 or newer for the screenshot, the show
request, dismissed waits and the networks' list and forget (`--hud-screenshot`, `--hud-show`,
`--hud-networks`, `--hud-forget-wifi`).

### Added

- A screenshot over USB: on aHerald's `{"shot":<id>}` request over the cable the device sends the
  frame on its panel, compressed and in chunks, and its hello names the `"shot"` cap. Needs an
  aHerald with `--hud-screenshot` (AH-347, HUD-018).
- Showing a page over USB: on aHerald's `{"show":{...}}` request over the cable the device switches
  the page, view and orientation (held until `auto` or a restart, nothing stored), then answers with
  `{"shown":{...}}` once the panel shows it; its hello names the `"show"` cap. Needs an aHerald with
  `--hud-show` (AH-348, HUD-019).
- Several saved Wi-Fi networks: the device scans and joins the strongest saved network in range,
  the next one when it fails; each network keeps its own aHerald address. Over USB, `provision`
  adds or replaces a network by name, and aHerald's `--hud-networks` and `--hud-forget-wifi` list
  and remove them (the hello names the `"networks"` cap). The old single network is kept on update,
  and the Wi-Fi driver no longer keeps its own copy of the password (HUD-034, AH-356).
- Joining a network from the device: Settings, WI-FI lists the networks heard with signal bars, and
  a locked one opens an on-screen keyboard (letters, digits, symbols, SHIFT and backspace icons,
  BACK and CLEAR beside the field); the password shows as stars but for its last character
  (HUD-035).
- The city picker types on the same keyboard, with SEARCH (HUD-037).
- Settings redesigned: framed items below the status bar; the link, data age and token lines at the
  bottom between rules (HUD-036).
- An analog clock face as the Clock's second view, also in the Dashboard's clock block (HUD-022);
  the Clock without its zone line and with a larger date (HUD-021).
- An About page from Home's eighth tile: version with its commit, build date, flash and NVS use,
  the problem if any (HUD-023); the version carries the commit, `+<hash>`, `.dirty` for an edited
  tree (HUD-025, AH-352).
- Each page keeps its view per orientation (HUD-024).
- Home's Clock and Weather tiles show the time and the temperature with the weather (HUD-026).
- Russian and Ukrainian names are spelled in Latin instead of `?` (HUD-027).
- A wait closed in aHerald takes Needs you down and does not beep (HUD-033, AH-355).

### Changed

- Degree signs, drawn digits for the time and temperature, a drawn sun and moon, Weather and the
  Clock fitted to portrait (HUD-017).
- One session layout on Sessions, Agent and the Dashboard (HUD-030); Agent standing wide centres
  its words (HUD-031).
- Needs you redesigned, with the mascot (HUD-032).

### Fixed

- Stale data no longer shows a link: `STALE` takes the link icon's place, the Settings tile reads
  `NO LINK`; About's tile shows the version alone, on one line (HUD-029).

## [0.2.0] - 2026-12-03

Needs aHerald 0.21.0 or newer: the pages read a session's `name` and `folder`, which older
aHerald does not send.

### Changed

- The firmware reads a session's `name` and `folder` instead of `label`; it needs aHerald 0.21.0
  or newer, which sends them (aHerald's AH-345, HUD-016).

### Added

- Home marks the selected tile with a thick bar down its right side instead of drawing it dark,
  and Home and the ring follow the order Dashboard, Agent, Quota, Sessions, Clock, Weather (HUD-015).
- The status bar shows the time, HH:MM, in its middle on every page, redrawn at each new minute
  (HUD-015).
- Pages redesigned from shared blocks (HUD-016). Agent and Sessions show the session name and the
  folder, sent by aHerald as two fields (aHerald's AH-345). Agent's second view halves the page
  between Claude and Codex. Sessions' second view draws mascots. Quota draws a line per window,
  `5H [bar] 23% 2h13m`, beside the mascot; its second view is larger, without `RESET IN`. The
  Dashboard has four blocks, Claude, Codex, Clock and Weather, with a second view as lines.
- Mascots for Claude and Codex instead of the placeholder frames (HUD-011).
- Mascots in four grey levels on Agent: a full greyscale refresh when the mascot appears or changes,
  and partial refreshes for the text beside it, which leave its greys alone (HUD-010, hand check
  open, see TODO.md).
- Clock: the time large with the date and the zone, the quota resets on the second view. Local time
  needs an aHerald that sends `utc_offset` (aHerald's AH-344); with older ones the clock shows UTC.
  Without data and after a restart it runs on the board's real-time clock, which aHerald's time sets
  (HUD-013).
- Weather: for a city chosen on the device (Settings, CITY: type, SEARCH, pick), the forecast from
  Open-Meteo over Wi-Fi every 30 minutes, with the room's temperature and humidity from the board's
  sensor. Off until a city is chosen; what is sent is in `docs/privacy.md` (HUD-014).
- Session labels and city names keep their letters: Latin letters with marks lose the marks ("Lodz",
  "Krakow") instead of turning into `?`.

## [0.1.0] - 2026-12-03

The first release. Needs aHerald 0.20.0 or newer (HUD protocol v1); aHerald 0.21 adds the quota
status, the spend line and the left-or-used display, which older versions do not send.

### Added

- Shows aHerald's HUD snapshot over USB (115200 baud) or, once provisioned with
  `aherald --hud-provision`, by polling aHerald over Wi-Fi; USB wins while its data is fresh and a
  Wi-Fi failure never stops it (HUD-001, HUD-002).
- Home is a launcher with a tile per page (icon, name, live hint). The ring Agent, Dashboard,
  Sessions, Quota, Clock, Weather goes round with UP and DOWN; OK switches a page to its second
  view and keeps it; OK held goes Home (HUD-012).
- Agent: the first session with the Claude or Codex mascot (placeholder art) (HUD-004).
- Dashboard: sessions, waits and quota on one screen (HUD-005).
- Settings: the wait sound and the mascots, kept across restarts and provisioning, with the link,
  the data's age and the Wi-Fi state (HUD-006).
- Needs you: a new wait beeps once and takes the screen over; any button or gesture acknowledges it
  (HUD-003).
- Touch: a tap opens a Home tile or acts as OK, a swipe up goes Home, a swipe left or right acts as
  DOWN or UP (HUD-009).
- Landscape and portrait follow the device; the status bar shows the link, STALE and the battery.

### Known limits

- Clock and Weather are placeholders (HUD-013, HUD-014); the mascots are placeholder frames drawn in
  black and white (HUD-010, HUD-011).
- Wi-Fi has not been checked on hardware yet (HUD-001, HUD-002 in `TODO.md`).

[Unreleased]: https://github.com/proprock/aHerald-hud/compare/v0.53.13...HEAD
[0.53.13]: https://github.com/proprock/aHerald-hud/compare/v0.42.12...v0.53.13
[0.42.12]: https://github.com/proprock/aHerald-hud/compare/v0.37.9...v0.42.12
[0.37.9]: https://github.com/proprock/aHerald-hud/compare/v0.35.8...v0.37.9
[0.35.8]: https://github.com/proprock/aHerald-hud/compare/v0.20.2...v0.35.8
[0.20.2]: https://github.com/proprock/aHerald-hud/compare/v0.20.1...v0.20.2
[0.20.1]: https://github.com/proprock/aHerald-hud/compare/v0.2.0...v0.20.1
[0.2.0]: https://github.com/proprock/aHerald-hud/compare/v0.1.0...v0.2.0
[0.1.0]: https://github.com/proprock/aHerald-hud/releases/tag/v0.1.0
