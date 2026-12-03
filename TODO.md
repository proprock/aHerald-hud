# aHerald HUD — open tasks

IDs `HUD-NNN` belong to this firmware. Cross-platform USB and Wi-Fi checks, publishing to the
Playground registry and the panel refresh after a turn are tracked in
[aHerald's plan](https://github.com/proprock/aHerald/blob/master/TODO.md) as AH-330 to AH-332 and
AH-338. A task moves to `DONE.md` once all its acceptance criteria pass.

## Agreed decisions (2026-12-03)

- Buttons (revised the same day after the owner tried the ring on the Sticky; HUD-012): Home is a
  launcher with an icon tile per page and a live hint; UP and DOWN pick a tile, OK opens it. The
  ring is Agent, Dashboard, Sessions, Quota, Clock, Weather: UP and DOWN go round it, OK switches the
  page to its other view (kept per page as its default), OK held goes Home. Settings is opened from
  its tile, not from the ring; there UP and DOWN pick an item, OK changes it, OK held goes Home.
- A new wait beeps once and takes the screen over; any button acknowledges it and shows the page
  that was on before. The same wait continuing never takes over or beeps again.
- Mascots only for harnesses with usage (Claude and Codex). Rectangle placeholders until the art
  exists. Images are made at build time from one high-resolution source per mascot, scaled to half
  and a quarter of the screen height for portrait and landscape. The panel has four grey levels;
  images keep them.

## Implemented, hand checks open (branch `feature/HUD-001-008`)

Code, host tests and firmware build are done for each task below (see `DONE.md` for the commits and
the measurements so far). What remains needs a person at the Sticky or a provisioned device; the
firmware with all of it (`0ec6678`) is flashed on the owner's Sticky.

- [ ] **HUD-001 — Hand-off between USB and Wi-Fi.**
  Remains: with the device provisioned (`aherald --hud-provision`), pull the cable and see Wi-Fi in
  the status bar with the data current (the first poll asks with `rev=0`); a refused token shows
  TOKEN REFUSED and polling stops (no further `GET /v1/hud` in aHerald's log); provisioning again
  over USB brings Wi-Fi back.

- [ ] **HUD-002 — USB keeps working when Wi-Fi fails.**
  Remains, on a provisioned device: a build with an injected `esp_wifi_init` failure logs
  `Wi-Fi off, esp_wifi_init: …`, Settings shows it, and USB still takes the next snapshot; with the
  access point off, reconnect attempts back off to once a minute (log timestamps) and Wi-Fi returns
  when it is back.

- [ ] **HUD-003 — Settings over problems, a wait takes over once.**
  Seen on the Sticky (2026-12-03, firmware `0ec6678`, USB): a real Claude Code permission prompt
  took over, a button brought the page back, and the second event of the same wait a few seconds
  later neither took over nor beeped. Remains: open Settings while waiting for data and after a
  refused token; heartbeats over a longer wait bring nothing back. The button scheme itself moved
  to HUD-012.

- [ ] **HUD-006 — Settings and link diagnostics.**
  Remains: switch both items with UP/DOWN and OK, restart the device (unplug) and find them kept;
  provision again over USB and find them kept; with the sound off, a new wait takes over silently.

- [ ] **HUD-008 — Unneeded work for an unchanged frame.**
  Measured and fixed on USB power (`DONE.md`). Remains: press buttons during a burst of snapshots
  and see every press act in order; the same series on battery cannot be logged over the cable, so
  measure it once Wi-Fi or another log path exists, or record it as a limit.

## Mascots

- [ ] **HUD-010 — Show the mascots' grey levels.**
  Depends on HUD-004. The build keeps four grey levels, but pages are drawn black and white (the two
  dark levels black) so every update can use partial refresh, which cannot hold grey. Decide with the
  owner how a page with grey is refreshed: for example a Gray4 full refresh only when the mascot
  first appears or changes and black-and-white partial updates for the text around it, measured on
  the Sticky for ghosting and time. Acceptance: the policy in pure code with host tests (a minute
  label changing beside a grey mascot does not trigger a grey refresh); on the Sticky, greys stay
  clean across an hour of updates in both orientations, refresh times recorded.

- [ ] **HUD-011 — Mascot art for Claude and Codex.**
  Depends on HUD-004. Replace the placeholder frames in `assets/mascots/` with licensed art: square
  8-bit greyscale PGM, 800 x 800 or more, readable at 120 pixels. Record origin and license in
  `assets/mascots/README.md` and `NOTICE.md`. Acceptance: both read at every size on the Sticky in
  both orientations; the build size stays as recorded for HUD-004 (about 137 KiB for the images).

## New pages

- [ ] **HUD-014 — Weather page.**
  Decided by the owner on 2026-12-03: the device asks Open-Meteo itself over Wi-Fi for a city chosen
  or typed in Settings, and the page shows the board's SHT40 room reading too. Implemented:
  `weather.h` (replies, URLs, words, schedule, lines, the city in NVS), the page with symbols, the
  city picker (keys, list, taps), `app/weather_link.cpp` (plain HTTP by the owner's choice, 10 s,
  4 KiB), `docs/privacy.md`, the read-only contract in `AGENTS.md`. Seen by the owner on 2026-12-03 on
  the Sticky over USB, firmware `e5bf0f9`, not provisioned: the CITY item, the picker's keys with the
  buttons and by touch, NEEDS WI-FI on SEARCH and the room reading on the Weather page work. Remains, on the Sticky with Wi-Fi
  provisioned: search and choose a city with the buttons and by touch; the page fills within a
  minute, both views and orientations readable; the room reading changes when the device is warmed;
  unplug and restart: the city is kept and the forecast comes back; CLEAR stops the requests (none in
  half an hour); with the access point off the page says why and retries later.
