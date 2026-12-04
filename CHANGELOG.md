# Changelog

Notable changes to the aHerald HUD firmware for the Seeed reTerminal Sticky. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/); versions follow
[Semantic Versioning](https://semver.org/). Each release names the aHerald version it needs.

## [Unreleased]

### Added

- A screenshot over USB: on aHerald's `{"shot":<id>}` request over the cable the device sends the
  frame on its panel, compressed and in chunks, and its hello names the `"shot"` cap. Needs an
  aHerald with `--hud-screenshot` (AH-347, HUD-018).
- Showing a page over USB: on aHerald's `{"show":{...}}` request over the cable the device switches
  the page, view and orientation (held until `auto` or a restart, nothing stored), then answers with
  `{"shown":{...}}` once the panel shows it; its hello names the `"show"` cap. Needs an aHerald with
  `--hud-show` (AH-348, HUD-019).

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

[Unreleased]: https://github.com/proprock/aHerald-hud/compare/v0.2.0...HEAD
[0.2.0]: https://github.com/proprock/aHerald-hud/compare/v0.1.0...v0.2.0
[0.1.0]: https://github.com/proprock/aHerald-hud/releases/tag/v0.1.0
