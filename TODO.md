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

- [ ] **HUD-013 — Clock page.**
  Decided by the owner on 2026-12-03: aHerald sends the host's offset from UTC (aHerald's AH-344,
  optional `utc_offset`), and the clock keeps running without data on the board's PCF8563 RTC.
  Implemented: `clock.h` (calendar, time source, lines, resets, minute timer) with six host tests;
  the RTC set from the host's clock when off by more than 2 s; the offset kept in NVS
  (`ahud_prefs/utc_offset`); the page wakes for each new minute. Remains, on the Sticky with an
  aHerald built from AH-344: the local time, date and zone in both orientations and views; the
  minute changes on time with partial refreshes only; unplugged and restarted without aHerald, the
  clock comes back with the right local time; with aHerald 0.20.0 it shows UTC.

- [ ] **HUD-014 — Weather page.**
  Depends on HUD-012. Decided by the owner on 2026-12-03: the device itself polls a weather service
  over Wi-Fi for a city chosen or typed in Settings on the device (no coordinates to enter), and the
  page also shows the board's SHT40 room temperature and humidity. Off until a city is chosen; works
  only with Wi-Fi provisioned. The device's read-only contract in `AGENTS.md` gains this one outbound
  request kind, recorded in a firmware `docs/privacy.md` (what is sent: the city's coordinates and the
  device's address to the service; how to turn it off). Then: current conditions and temperature,
  today's high and low, and a short forecast on the second view, with an icon set. Acceptance: host
  tests on the service's replies (missing, stale, partial, oversized) and on the city search and
  choice; the page readable on the Sticky in both orientations; the request bounded in size and time
  and rate-limited.
