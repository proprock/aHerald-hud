# aHerald HUD — open tasks

IDs `HUD-NNN` belong to this firmware. Cross-platform USB and Wi-Fi checks, publishing to the
Playground registry and the panel refresh after a turn are tracked in
[aHerald's plan](https://github.com/proprock/aHerald/blob/master/TODO.md) as AH-330 to AH-332 and
AH-338. A task moves to `DONE.md` once all its acceptance criteria pass.

## Agreed decisions (2026-12-03)

- Buttons: the pages form a ring Home, Dashboard, Sessions, Quota, Settings. UP and DOWN move back
  and forward, short OK refreshes the panel in full, OK held 2 s goes Home. On Settings UP and DOWN
  pick an item, OK changes it, OK held goes Home.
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

- [ ] **HUD-003 — Pages in a ring, Settings over problems, a wait takes over once.**
  Remains: press through the ring both ways and OK held from each page; open Settings while waiting
  for data and after a refused token; a real Claude Code permission prompt beeps once and takes over,
  a button brings the page back, and the 20 s heartbeats while it waits neither beep nor take over.

- [ ] **HUD-004 — Home with the harness mascot.**
  Remains: Home readable on the panel in both orientations with a Claude and a Codex session first;
  no redraws while nothing changes (the measurement build logs every draw with its cause).

- [ ] **HUD-005 — Dashboard.**
  Remains: readable on the panel in landscape and portrait with four sessions and both quotas.

- [ ] **HUD-006 — Settings and link diagnostics.**
  Remains: switch both items with UP/DOWN and OK, restart the device (unplug) and find them kept;
  provision again over USB and find them kept; with the sound off, a new wait takes over silently.

- [ ] **HUD-008 — Unneeded work for an unchanged frame.**
  Measured and fixed on USB power (`DONE.md`). Remains: press buttons during a burst of snapshots
  and see every press act in order; the same series on battery cannot be logged over the cable, so
  measure it once Wi-Fi or another log path exists, or record it as a limit.

## Input

- [ ] **HUD-009 — Swipes: bottom to top goes Home, horizontal (either way) goes back.**
  Depends on HUD-003. First find what senses a swipe on the Sticky (Seeed's dashboard switches pages
  with buttons and swipes) and whether Seeed's MIT code provides the driver; record it in `NOTICE.md`
  if it is imported. "Back" returns to the page shown before the current one, and from a takeover it
  acknowledges the wait like a button; confirm that meaning with the owner before implementing.
  Acceptance: the gesture-to-action table and the back history in pure code with host tests (Home
  from every page, back after each kind of move, back with no history, a takeover, Settings); on the
  Sticky, each gesture works in both orientations and does not fire on a press or while turning it.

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
