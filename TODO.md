# aHerald HUD — open tasks

IDs `HUD-NNN` belong to this firmware. Cross-platform USB and Wi-Fi checks, publishing to the
Playground registry and the panel refresh after a turn are tracked in
[aHerald's plan](https://github.com/proprock/aHerald/blob/master/TODO.md) as AH-330 to AH-332 and
AH-338. A task moves to `DONE.md` once all its acceptance criteria pass.

## Agreed decisions (2026-12-03)

- Buttons (revised the same day after the owner tried the ring on the Sticky; HUD-012): Home is a
  launcher with an icon tile per page and a live hint; UP and DOWN pick a tile, OK opens it. The
  ring is Dashboard, Agent, Quota, Sessions, Clock, Weather (order revised by the owner, HUD-015):
  UP and DOWN go round it, OK switches the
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
  The owner's choice (2026-12-03): a Gray4 full refresh when greys change, and a black-and-white
  partial refresh for text beside the mascot. A partial refresh windowed to the changed rectangle
  was tried first and spoiled the whole panel on the owner's Sticky (SSD1677, firmware `db8848c`):
  the window does not confine the drive. Implemented: `core/refresh.h` (`plan_refresh`: full when a
  changed pixel is or turns grey; seven host tests), mascots drawn in four levels, whole-frame
  partial refreshes promoted to Gray4 when the frame has greys, and the Seeed driver keeping its
  monochrome shadow after an SSD1677 Gray4 refresh (`NOTICE.md`). Remains, on the Sticky in both orientations: Agent with a
  waiting session for an hour (the WAITS minute label updates beside the mascot) keeps clean greys,
  without a flash per minute; Gray4 and partial refresh times taken from the measure build; text
  changes leave no ghosts; leaving Agent leaves no grey behind.

## Page redesign (branch `feature/HUD-015-page-redesign`)

- [ ] **HUD-015 — Home selection bar, page order, the time in the status bar.**
  Asked by the owner on 2026-12-03: the selected tile gets a thick bar down its right side instead
  of being dark; Home and the ring follow Dashboard, Agent, Quota, Sessions, Clock, Weather; the
  status bar shows HH:MM in its middle, redrawn every minute. Implemented with host tests. Remains,
  on the Sticky in both orientations: the bar reads as the selection, the order is right on Home and
  round the ring, and the time in the status bar changes at the minute on every page without a full
  refresh.

- [ ] **HUD-016 — Name and folder, Agent halves, Sessions and Quota mascots, Dashboard blocks.**
  Asked by the owner on 2026-12-03 (decisions: the session name and the folder are two fields and
  `label` goes, without compatibility; the Dashboard's "notification" is the session state).
  Depends on aHerald's AH-345. Implemented with host tests; the pages and the Dashboard share
  `core/blocks.h`. Long names and folders keep their scale on two wrapped lines before they get
  smaller (`fit_lines`); on the Dashboard the folder sits right under the state (the owner's changes
  after seeing firmware `9d36597`). Seen by the owner on 2026-12-03, firmware `99f7a12`, aHerald from
  AH-346: the session name and folder on Agent and the Dashboard in both orientations, a rename shown
  at once. Remains, on the Sticky with aHerald from AH-345 and `[hud]` labels on, in both
  orientations and both views: Agent shows the name and folder, and its halves; Sessions rows and
  their mascots; Quota bars on one line beside the mascot and the larger text view; the Dashboard's
  four blocks and its line view; mascots in grey on each, and the clock block changing at the minute.

- [ ] **HUD-017 — Degree signs, drawn figures, Weather and Clock fitted to portrait.**
  Asked by the owner on 2026-12-03 and 2026-12-04, after seeing each step on the Sticky. Weather
  writes "1°C" with the ring next to the number, the day's range as "☀ 1° • ☾ -5°" with a drawn sun
  and moon (after "High" and then "HIGH" read badly on the panel), degrees after each day's high and
  low, and "ROOM 21.9°C 34%" half a line apart on every screen. The Clock's time and the Weather
  page's temperature are drawn with round strokes in code (`digits.cpp`) instead of the 5x7 font
  scaled up (the owner's choice over smoothing the font or adding a licensed font); in portrait the
  time stacks hours over minutes and the Weather now-view grows to the free space. The Dashboard's
  weather block leaves out the city and adds the range, the wind and the room. Implemented with host
  tests on branch `feature/HUD-017-weather-units`.
  Seen through USB screenshots (AH-347/AH-348) on 2026-12-04: macOS, USB, external power, aHerald
  0.21.0 from `feature/AH-348-hud-show` `13e1a2c`, firmware from the local merge of HUD-017, HUD-018
  and HUD-019: Clock, Weather and Dashboard in both orientations show the layouts of the host
  renders. Remains, at the panel in both orientations: the drawn figures and the sun and moon read
  well and sharp; the minute's change on the Clock page and the Dashboard stays a partial refresh
  without ghosting around the curves.

- [ ] **HUD-021 — The Clock without its zone, the date larger.**
  Asked by the owner on 2026-12-04: the Clock page and the Dashboard's clock block drop the
  "UTC+1" line and draw the date larger in the room it frees. Implemented with host tests on branch
  `feature/HUD-020-023-clock-about`: the date at 7x on the landscape page, 5x in portrait, 3x in the
  Dashboard's block (two lines in portrait). Remains, at the panel in both orientations: the date
  reads well at its new size and the minute's change stays a partial refresh.

- [ ] **HUD-022 — An analog clock face.**
  Asked by the owner on 2026-12-04, then changed the same day: no Settings item; the analog face is
  the Clock page's second view (OK: digits, dial), and the Dashboard's clock block draws the face
  the page chose. The quota resets view went the same day (the owner: it no longer makes sense
  there), and the minute hand was shortened to 0.66 of the radius, clear of the long ticks. A circle, twelve ticks with those at 12, 3, 6 and 9 longer, a
  centre and two hands, black and white. Implemented with host tests on the same branch; seen on the
  Sticky only as the `shown` answer (2026-12-04, USB, external power, firmware `b442ffe`: Clock view
  1 shown about 3 s after the request). Remains, at the panel in both orientations: the dial and
  hands read well, the minute's change moves the hands with a partial refresh without ghosts, and
  the Dashboard follows the Clock's view. A device that kept the resets view shows digits after
  the update (a stored view a page no longer has reads as the first).

- [ ] **HUD-023 — An About page.**
  Asked by the owner on 2026-12-04: Home's free eighth tile is ABOUT with the version as its hint
  and a mark while there is a problem; OK opens a page outside the ring with "aHerald", the
  version, the commit's date (UTC; the build is reproducible), the app partition's use and free
  room, how full NVS is, and the problem at the bottom. Implemented with host tests and the device
  glue (`app/firmware_info.cpp`) on the same branch; `idf.py build` passes (image 0x139d00 of
  0x177000). Remains, on the Sticky in both orientations: the tile, its mark with no data and
  gone with data, and the page's numbers against `idf.py size` and the flashed image. aHerald's
  AH-351 names the page `about` for `--hud-show`, which the firmware maps.

- [ ] **HUD-026 — The time and the weather on Home's tiles.**
  Asked by the owner on 2026-12-04: the Clock and Weather tiles had no hint line; the Clock's shows
  HH:MM, the Weather's the temperature and the weather ("6°C FOG") once a forecast has arrived.
  Implemented with host tests on `feature/HUD-026-home-clock-weather`. Remains, on the Sticky: both
  hints read well in both orientations, the time changes at the minute, the weather when a new
  forecast arrives.

- [ ] **HUD-034 — Several saved Wi-Fi networks, the strongest joined.**
  Asked by the owner on 2026-12-04: the Sticky moves between places with different networks. The
  device keeps up to eight networks, each with its own aHerald address (`ahud/nets`, one blob), and
  one token; `provision` adds a network or replaces the one with its SSID; the device scans, joins
  the strongest saved network heard and tries the next when a join fails. Over the cable only,
  `{"networks":{}}` lists them (never a password) and `{"forget":{"ssid"}}` removes one, as
  aHerald's AH-356 (`--hud-networks`, `--hud-forget-wifi`). The single network of older firmware is
  moved into the list at the first boot; the driver keeps no copy in flash
  (`WIFI_STORAGE_RAM`). Implemented with host tests on `feature/HUD-034-known-networks`; `idf.py
  build` passes. Checked by hand on 2026-12-04 (firmware 0.2.0+40f1463, Linux, USB, external
  power): after the update the device kept its network without provisioning again (`--hud-networks`
  listed it with its address). Remains, on the Sticky with aHerald from
  `feature/AH-356-hud-networks`:
  1. two networks provisioned with their addresses: it joins whichever is on (checked by the owner
     on 2026-12-04, firmware 0.20.2: moved to another place, the device joined a saved network there
     on its own), the stronger when both are, and polls that network's address;
  2. provisioning a saved name again replaces it (`--hud-networks`);
  3. forgetting the network in use moves it to the other or to NO LINK, without a restart;
  USB kept working through the Wi-Fi failures seen so far (owner, 2026-12-04).
  Also checked on 2026-12-04 from an NVS dump read by key names only and deleted: `ahud` holds `nets`
  and `token` (the old `ssid`, `psk`, `url` are gone) and `nvs.net80211` holds only `ap.sndchan`,
  no `sta.ssid` or `sta.pswd`.

- [ ] **HUD-035 — Join a network from the device.**
  Asked by the owner on 2026-12-04. Settings gains WI-FI (the network joined); OK on it scans and
  lists the networks heard by signal, marked SAVED or OPEN, then SCAN AGAIN and BACK; a saved or open
  network joins at once, a locked one opens a keyboard laid out after pocketplay's (MIT, layout only):
  digits, letters, one-letter SHIFT, SYM, SPACE, DEL, BACK, JOIN (8 to 63 characters). The password
  shows as stars but for its last character. A network joined is saved with the address used last;
  the address and token stay USB-only (AGENTS.md "Network" changed). Implemented with host tests on
  `feature/HUD-034-known-networks`; `idf.py build` passes. Checked by hand on 2026-12-04 (firmware
  0.2.0+40f1463, Linux, aHerald 0.21.0 over USB): a phone's hotspot joined from the device with the
  keyboard, and the forecast then came over it; the keyboard works in portrait with buttons and with
  taps; a wrong password ends in COULD NOT JOIN; a screenshot shows no more of the password than its
  last character. Remains, on the Sticky:
  1. the list, keyboard and results in landscape;
  2. a network joined from the device is listed by `aherald --hud-networks` (joined again after a
     restart: checked on 2026-12-04, firmware 0.2.0+69c66fa);
  3. on a device with nothing saved the screen starts the radio and lists networks.

- [ ] **HUD-040 — State icons in a thin ring with a sign inside.**
  Asked by the owner on 2026-12-04: the square badges beside a session (Sessions and wherever the
  badge is drawn; `badge` in `main/core/blocks.cpp`) become a thin round frame with a sign inside,
  all signs about the same visual size: IDLE a pause sign `||`; DONE a stop sign, a black square;
  WORKS a play sign, a black triangle; WAITS a question mark `?`; ERROR an exclamation mark `!`.
  The protocol has no error state today (`done` covers a turn that ended with an error or an
  interrupt, `docs/hud-protocol.md`), so ERROR needs aHerald to send one first (an AH ticket, the
  protocol doc and fixtures, then here); until then the four states get their icons. A design
  change: one commit with README; the rendering test keeps its invariants (inside the frame, black
  and white, legible in both orientations). Acceptance: the `.pgm` pages and the panel show the four
  icons, the same size, in both orientations.
  Then (owner, same day): the icons 125–150% of the old 32 px square, centred in the row's height.
  Implemented on `feature/HUD-040-state-icons`: a 44 px ring (2.5 px thick), the signs about 16 by
  18 px, the `?` drawn twice a pixel apart to be as heavy as the filled signs; the row's words move
  right of the icon. Remains: the panel in both orientations; ERROR once aHerald sends it.

- [ ] **HUD-036 — Settings redesigned after pocketplay's settings screen.**
  Asked by the owner on 2026-12-04 after photos of the stock firmware and pocketplay: pocketplay's
  framed rows (name left, value right), without its title band, below our status bar; the three lines
  about the links, which cannot be changed, at the bottom without frames, two rules between them as
  on the stock firmware (owner, 2026-12-04); the problem box below the items. A tap acts on the row it hits.
  Implemented on `feature/HUD-034-known-networks` with a host test for the tap. Remains, on the
  Sticky: the page in both orientations, with buttons and taps, and with a problem shown.
  The Wi-Fi keyboard stays as it is (owner, 2026-12-04).
  Open decision (owner, 2026-12-04: "choose later which is better"), after seeing it on the panel:
  Settings as now (pocketplay's rows), after the stock firmware (rules between rows, On/Off pills,
  ">" for a screen below), or a mix; and the keyboard as now or exactly as pocketplay's (SHIFT, SYM,
  SPACE, DEL, JOIN in the bottom row, BACK beside the network's name). Photos of both firmwares were
  sent in the session of 2026-12-04; the decision is to be recorded here.
  Decided by the owner on 2026-12-05, after using both on the panel: Settings and the keyboard both
  stay as they are.

- [ ] **HUD-033 — A wait dismissed in aHerald takes Needs you down.**
  Asked by the owner on 2026-12-04. aHerald's AH-355 marks a waiting session `"dismissed": true` once
  its card is closed; the firmware reads it, does not take the screen over (or beep) for such a wait,
  and ends a takeover it shows when its wait becomes dismissed. Implemented with host tests on
  `feature/HUD-033-dismissed-wait`. Remains, on the Sticky with an aHerald built from
  `feature/AH-355-hud-dismissed`: a wait shows Needs you; closing its card in aHerald takes it down
  within a snapshot; a second wait of the session shows it again.

- [ ] **HUD-032 — Needs you redesigned, with the mascot.**
  Asked by the owner on 2026-12-04: the title a little lower; the first waiting session at the middle
  of the room under it, the agent and WAITS at the left and how long at the right, then its name and
  its folder, then how many others wait; the mascot (Settings, MASCOTS) beside the words in landscape,
  above the title in portrait, and then no agent name. After the first look the page turned white
  like the others (the mascot looked odd on black). The wait sound setting already chose the beep. Implemented on
  `feature/HUD-032-needs-you`. Remains, on the Sticky: a real wait in both orientations, with
  mascots on and off, and the greyscale refresh of the mascot on black.

- [ ] **HUD-031 — Agent standing wide centres its words.**
  Seen by the owner on 2026-12-04: standing wide, Agent's words sat at the top with much room under
  them. Now, in landscape on the first view only, the state, the session name and the folder sit at
  the middle of the card's height, with a blank line after the state and the labels up to scale 4.
  Implemented with a host test on `feature/HUD-031-agent-wide-centred`. Remains, on the Sticky: the
  landscape Agent page reads balanced, with a long name too.

- [ ] **HUD-030 — One session layout on Sessions, Agent and the Dashboard.**
  Asked by the owner on 2026-12-04: Sessions writes the agent (when shown) and the state at the left
  and how long at the right, then the session name at the left and the folder at the right; Agent
  standing tall puts the mascot at the top centre, the agent's name centred under it, then the state
  and how long at either end, the session name and the folder; standing wide the mascot and its name
  in a left column and the rest to the right; the second view's halves the same without the agent's
  name (kept where no mascot stands for it); the Dashboard keeps its mascot at the right and writes
  the state and how long, the name, the folder in that order. Implemented with host tests on
  `feature/HUD-030-session-layout`. Remains, on the Sticky: each page in both orientations and both
  views reads as described, with a long name and folder too. A long label's wrap on Sessions is
  HUD-028.

- [ ] **HUD-029 — No link shown on stale data; the version alone on About's tile.**
  Seen by the owner on 2026-12-04: with the cable pulled and no Wi-Fi, the status bar said
  `STALE 2m` beside the USB icon and the Settings tile still said `USB`; About's tile hint,
  `VERSION 0.2.0+…`, took two lines. Now stale data shows `STALE 2m` in the icon's place, the
  Settings tile `NO LINK`, the Settings page `LINK: NONE, LAST USB`; the About tile shows the
  version number alone. Implemented with host tests on `fix/HUD-029-stale-link`. Remains, on the
  Sticky: pull the cable and see all three once STALE shows; plug it back and see the USB icon return
  with the next snapshot; the About hint on one line in both orientations.

- [ ] **HUD-027 — Cyrillic in Latin.**
  Seen by the owner on 2026-12-04: a session named in Russian showed as "???????? About ?" on the
  Dashboard, as the 5x7 font has ASCII only. `ascii_fold` now spells Russian and Ukrainian letters
  in Latin ("Добавить" is "Dobavit", "ЮЛЯ" is "YULYA"); other scripts stay '?'. Implemented with host
  tests on `feature/HUD-027-cyrillic-transliteration`. Remains, on the Sticky: a session named in
  Russian reads in Latin on the Dashboard, Agent and Sessions pages.

- [ ] **HUD-024 — Views kept per orientation.**
  Asked by the owner on 2026-12-04: each page keeps the view OK chose separately for landscape and
  portrait, so the Clock can show digits standing wide and the dial standing tall; the Dashboard's
  clock block follows the Clock's view for the orientation shown. Decided when the owner hit it
  the same day (the dial chosen standing tall showed on the Dashboard standing wide too): a view
  from aHerald's show request (HUD-019) applies to the orientation the page is shown in, and the
  views a device kept become both orientations'. Implemented with host tests on
  `feature/HUD-024-views-per-orientation`: landscape's word stays under the NVS key `views`,
  portrait's goes under `views_p`. Remains, on the Sticky: choose the dial standing tall and digits
  standing wide, turn, restart, and see each orientation keep its own. Acceptance: host tests for choosing, keeping and reading
  back the views per orientation, the old word's migration, and the Dashboard following the Clock
  per orientation; renders in both orientations; `idf.py build` passes. Depends on HUD-022.

- [ ] **HUD-025 — The commit in the firmware's version.**
  Asked by the owner on 2026-12-04, so each image can be traced to its source: the version reads
  `0.2.0+<seven digits of the commit>` (semver build metadata, which version comparisons ignore),
  `.dirty` after it when tracked files differ from the commit; the hello's `fw`, Home's About hint
  and the About page show it. `main/build_info.cmake` writes `build_info.h` at every build, so a new
  commit or an edit shows without configuring again; CI marks its checkout safe for git as the
  release workflow does. aHerald's side is AH-352. Acceptance: a build of a clean tree, an edited
  tree and the next commit gives `+<hash>`, `+<hash>.dirty` and the new hash without
  reconfiguring; the hello and the About page on the Sticky show it.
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

- [ ] **HUD-054 — Quota's pace and burn graph; the Dashboard follows the Quota view.**
  Asked by the owner on 2026-12-06, the choices made the same day: Quota gets four views, bars, bars
  with the pace (a thin bar of the window's time gone under each bar, and `0`, `-1h30m` or `~60%`
  after it), the burn graph (a cell per agent and window: the samples since start against an even
  burn, the average rate projected to the reset, steps marked), and the figures; the Dashboard's
  quota follows the Quota view in both of its views, the pace and the graph as a mark on its bars
  with the pace in place of the reset. No protocol change: the pace comes from `used`, `resets` and
  the windows' fixed lengths; the samples live in RAM (`hud::BurnLog`, at most 160 a window), and a
  restart loses them. Ten minutes and more without a snapshot or a heartbeat is a break: the
  graph leaves it empty and steps are measured within a run, over the time between the samples
  (owner, 2026-12-06). A stored Quota view 1 (the figures until now) shows the pace view once.
  `main/core/burn.*` (pace, log, steps, views) with host tests; drawing in `blocks.cpp`,
  `render.cpp` and `dashboard.cpp`.
  - Depends on nothing.
  Acceptance: host tests for the pace, its text, the log, the steps and the views; rendering
  invariants and `.pgm` pages of each view on Quota and the Dashboard in both orientations;
  `idf.py build`. Hand check on the Sticky with aHerald: each Quota view and the Dashboard after it in
  both orientations; the pace's figure against the times by hand; after a few hours of use the
  graph shows the samples and a step where the use jumped.
  On the Sticky (2026-12-06, combined build, on USB, aHerald `0.27.3+6f99eff`, quota shown as
  `% LEFT`): views 0 to 3 and the Dashboard shot over USB in both orientations; Claude's 7D at 67 %
  left with 5d16h to go read `-3d0h` (checked by hand: 33 % in 1d8h runs out after 4d); Codex's 5H
  a minute into its window drew the time bar without a figure. Codex's 7D first read `~2%` beside
  99 % left: fixed to read what is left at the reset (`~98%`). Remain: the graph after hours of use,
  and the views on the panel by eye.

## Power on battery

Asked by the owner on 2026-12-04: the device should spend less on battery, both in daily use and on
the way between places, when it has no network and no cable. Both tasks change power behaviour, so
each needs measurements on hardware on external power and on battery (`AGENTS.md`). Current can be
read from the BQ27220's average current, so no meter is needed: log it, or show it while measuring.
Before each change, measure the device as it is: on battery, idle on a ring page, joined to Wi-Fi
and polling; and on battery with no saved network in reach.

- [ ] **HUD-043 — Light sleep on battery in daily use.**
  On battery the CPU sleeps whenever no task has work, and wakes for an event: a button, a touch, a
  frame or reply from Wi-Fi, the cable plugged in, the next minute of the clock, the poll interval,
  the room reading, the weather. Today power management is off (`CONFIG_PM_ENABLE` unset) because
  light sleep cut e-paper refreshes short on battery, and the firmware wakes itself far too often for
  sleep to start. Depends on nothing; independent of HUD-044. Steps, each measured before the next:
  1. Hold the CPU awake (an `ESP_PM_NO_LIGHT_SLEEP` lock) for a whole panel refresh, its BUSY wait
     included, and for a buzzer beep (HUD-042's clicks and the wait beep), so neither is cut short.
     The lock held on external power for the UART stays.
  2. Enable power management and tickless idle in `sdkconfig.defaults`, with a comment why.
  3. Buttons: let the button component wake on a GPIO edge instead of scanning every 5 ms while idle
     (`enable_power_save`; check the cache-safe ISR patch in `components/button/LOCAL_PATCHES.md`
     under light sleep). Presses keep their order; short and long presses are told apart as before.
  4. Touch: read the GT911 on its INT line (GPIO 21) instead of polling every 30 ms
     (`main/app/touch_panel.cpp`); taps and swipes work as before.
  5. Turns: the accelerometer is read every 100 ms by Seeed's task and the display loop
     (`kTurnPoll`). Use the LSM6DS3's orientation interrupt if its INT pin reaches the ESP32 (check
     the board's schematic); otherwise read it less often on battery (about 1 s) and accept a slower
     turn. Nothing else of the loop wakes faster than once a minute without a reason (`kRedraw` is
     30 s today).
  6. The cable plugged in (GPIO 9) wakes the device at once.
  Acceptance: host tests for any decision that moves to `main/core/` (what wakes the loop and when);
  `idf.py build`; the average current on battery, idle and joined to Wi-Fi, before and after each
  step, recorded with dates in `DONE.md`. Hand check on the Sticky on battery (defined before
  implementing): (1) twenty panel refreshes of different pages, full and partial, none cut short or
  left with traces; (2) every button press acts, in order, short and long, as on external power;
  (3) taps and swipes act on every page; (4) turning the device turns the page; (5) the status bar's
  minute changes on time for ten minutes; (6) a new wait from aHerald over Wi-Fi shows and beeps
  within one poll interval; (7) clicks (HUD-042) and the wait beep sound whole; (8) plugging the cable
  in brings USB data within seconds; (9) the same checks pass on external power.
  Measuring (owner, 2026-12-04 and 2026-12-05): no log in memory and no meter; About shows the fuel
  gauge's AverageCurrent and the last run on battery (time, mAh used, average mA, from
  RemainingCapacity read only when the cable goes or comes, kept in NVS). After a run, plug the cable
  in and read it with `aherald --hud-show about --hud-screenshot PATH`. Done on
  `feature/HUD-043-light-sleep`: the About lines (host tests, `idf.py build`); the panel not checked
  yet. Next: the baseline run with today's firmware, then step 1.
  Baseline (2026-12-05, about 00:09 to 07:24 local time, firmware `0.20.2+e0db215`, no sleep, Wi-Fi joined
  and polling aHerald 0.27.3, About on screen, untouched): `LAST 7H15M -3461MAH -477MA`, the charge
  from 100 % to 55 %, so about 6.2 % an hour, some 16 h from full. The gauge's mA and mAh look about
  5 times too large (`+5728 MA` while charging, which the BQ25616 cannot give; 3461 mAh for 45 %
  means a 7.7 Ah battery): its design capacity or sense resistor is likely not set for this battery.
  Compare the steps by the charge's percent an hour until the gauge is calibrated.
  Steps 1 and 2 (2026-12-05, on `feature/HUD-043-light-sleep`): `app::Awake` holds a
  no-light-sleep lock over each panel refresh to its standby and over each beep; power management
  and tickless idle are on, the CPU between 160 and 80 MHz (80 keeps the APB clock, and with it the
  UART's baud rate and the buzzer's tone, fixed). Tickless idle brings IDF's ESP32-S3 GPIO-reset
  workaround, which releases every pin in light sleep; `app::keep_outputs_in_sleep()` exempts the
  board's outputs (power hold and lock, the panel's power, reset, select and DC, SD, touch, mic,
  charger, buzzer), likely what cut refreshes short before. Hand check for these two steps: checks
  (1), (2), (3), (7), (8) and (9) above, and the device stays on for an hour on battery; then a
  night's run against the baseline.
  Steps 3 to 6 (2026-12-05, same branch): the buttons' `enable_power_save` (level wakeup, no 5 ms
  scan while idle); touch waits for GT911's INT (GPIO 21) on the level its Module_Switch1 trigger
  gives, reads every 30 ms only during a stroke, with a read each second behind it that falls back
  to 30 ms polling after two reports INT missed; no IMU interrupt reaches the ESP32 (none in
  `pin_config.h`), so on battery the accelerometer is read once a second, every 100 ms on the cable
  or while a turn settles; on battery GPIO 9 going high is an interrupt and a wakeup that posts
  `AppEvent::Cable`. Hand check: all of (1) to (9) above, then a night's run.
  Hand check (owner, 2026-12-05, firmware `0.20.2+7b5f228`, on battery, Wi-Fi to aHerald 0.27.3):
  checks (1) to (9) passed, no problem seen; turns are perhaps a little slower (the 1 s reading),
  accepted. With INT confirmed, the 1 s backstop read behind it is dropped. Remains: the night's
  run against the baseline.
  First run with steps 1 to 6 (2026-12-05 morning, firmware `0.20.2+7b5f228`, Wi-Fi to aHerald
  0.27.3, turned and tapped for a few minutes, then untouched on About): `LAST 2H24M -254MAH
  -105MA`, the current about 4.5 times below the baseline's `-477MA`. The start's percent is not
  kept; at the baseline's ratio (3461 gauge mAh for 45 %) that is about 3.3 % in 2.4 h, some
  1.4 % an hour, perhaps 70 h from full. Too short to settle it: the night's run from 100 % still
  decides.
  Next steps (agreed with the owner, 2026-12-05), each measured against the run before it, by the
  charge's percent an hour:
  7. Wi-Fi: `WIFI_PS_MAX_MODEM` with a listen interval of about 1 s instead of `WIFI_PS_MIN_MODEM`
     (`wifi_link.cpp`), since the device only polls aHerald (every 60 s on battery) and receives
     nothing unasked; likely the largest saving left. Check: a new wait still shows within one poll
     interval, the Wi-Fi screen's scan and join work.
     Done (owner agreed, 2026-12-05, `feature/HUD-043-max-modem`): `hud::wifi_sleep()` picks
     `MAX_MODEM` on battery with `listen_interval` 10 beacons (about 1 s), `MIN_MODEM` on the cable;
     the Wi-Fi task sets it on each round (a change of power applies within one poll interval); a
     failure goes to the problem log. Hand check: on battery a new wait shows within a minute, the
     Wi-Fi screen scans and joins, no `poll open` problems pile up; then a night's run against the
     baseline.
     Hand results (owner, 2026-12-05, on battery, combined build with HUD-044, HUD-049 and HUD-050,
     Wi-Fi to aHerald): a new wait showed in about 10 s; the Wi-Fi screen scans and joins.
     Night's run (owner, 2026-12-05 to 06, combined build `0.20.2+50b6a92` with steps 1 to 7,
     HUD-044 and HUD-045, from 100 % with ECO CHARGE off, Wi-Fi joined and polling aHerald, no deep
     sleep, untouched): `LAST 7H31M -550MAH -73MA`, 100 to 93 %, so about 0.9 % an hour, some
     100 h (4 days) from full, against the baseline's 6.2 % an hour (`-477MA`): about 6.5 times
     less. The gauge's ratio held (550 mAh for 7 %, the baseline 77 for 1 %). PROBLEMS: none
     since boot over 8.5 h. Step 7 is done; steps 8 and 9 are measured against this run.
  8. The GT911's own draw: measure it (About's current with touch powered and in its sleep mode)
     before deciding; its sleep mode cannot be woken by a tap, so only its green or gesture mode
     could stay.
     Agreed (owner, 2026-12-06): a probe build (`-DAHUD_TOUCH_PROBE=ON`) puts the GT911 into its
     sleep mode and back every 3 minutes on battery and shows on About's LINK & BATTERY view the
     gauge's average current in each state, from samples every 10 s that skip the first minute after
     each switch. Hand check: the probe build on battery, untouched, for at least an hour; then on
     the cable the view shows both averages and their counts, and touch works again after the run.
     The decision (keep touch on, or sleep it after a quiet time on battery with a button waking it)
     follows from the difference.
     Probe run (owner, 2026-12-06, combined build `0.20.2+9c2f799` with steps 1 to 9, on battery,
     Wi-Fi to aHerald, untouched): `LAST 3H48M -373MAH -98MA`; 38 periods of each state, 11 or 12
     samples each, from the problem log. Every other awake period after a wake drew about 187 mA
     (19 of 19), the rest 71 mA; asleep 70 mA on average, 59 mA after a normal awake period and
     81 mA after a high one (the gauge's average lags). The very first awake period, before any
     sleep, drew 78 mA. Reading: the GT911 itself draws about 10-12 mA (71 against 59); the 187 mA
     periods follow every second wake by the INT pulse and point to a fault in that wake path (the
     CPU likely kept awake by INT), not to the panel's own draw. Steps 1 to 9 together, awake
     touch, about 71 mA against the night's 73: step 9 brought little.
     Second probe (owner, 2026-12-06): `-DAHUD_POWER_PROBE=ON` replaces the touch probe. On battery
     it turns through four variants, 4 minutes each, sampling after 90 s: BASE, TOUCH OFF (only
     while the device lies still; moving or using it wakes the panel), SD ON (`SD_EN` high) and
     IMU 104HZ (Seeed's high-performance rate). Each period goes to the problem log as
     `PROBE <variant> <mA>MA <samples> I<touch interrupts>[ ACT]`, and each change between active
     and still as `ACTIVE MOTION|INPUT|CABLE` or `STILL AFTER <n>S`. The touch panel now wakes by
     a hardware reset and its set-up, not by an INT pulse. Hand check: a couple of hours on battery,
     picked up a few times to step through pages; then the problem log's screens: every BASE and
     TOUCH OFF period near the same current without the 187 mA ones, I small, the changes logged
     where the owner moved it, and touch working after each pick-up.
     Second probe run (owner, 2026-12-06, build `0.20.2+ef1d62f`, on battery, Wi-Fi to aHerald at
     -73 dBm, picked up three times): `LAST 2H45M -227MAH -82MA`, 42 periods from the problem log's
     three screens. Means of the periods without handling: BASE 94 mA (8), TOUCH OFF 89 mA (10),
     SD ON 89 mA (10), IMU 104HZ 103 mA (9); within one variant the periods spread from 58 to
     147 mA, so the differences between variants (at most 14 mA) lie within the gauge's noise. No
     187 mA periods: the hardware-reset wake holds. Periods with handling drew 147, 97 and 394 mA
     with 83, 41 and 49 touch interrupts; untouched periods had I0, except SD ON with 6 to 8 every
     time (raising `SD_EN` seems to disturb the touch panel's INT). Changes: every pick-up gave
     `ACTIVE INPUT` or `ACTIVE MOTION` and `STILL AFTER` 4 to 94 s after; the panel woke from
     TOUCH OFF at the plug-in (I3). Probe artefact: in 4 of 10 turns the switch from 104 Hz back to
     12.5 Hz logged a false `ACTIVE MOTION` and `STILL AFTER 6S` (the two modes' readings differ),
     marking that BASE period ACT; the product build does not switch rates. Reading: touch sleep,
     the SD slot and the accelerometer's rate are each below what the gauge can tell (about 10 mA);
     the draw of 80-95 mA comes from elsewhere (Wi-Fi, CPU and PSRAM awake). Touch after the panel's
     sleep (owner, by hand): every tap after a pick-up worked, with the beep and the page's answer.
  9. Small ones, together perhaps 1-3 mA: the CPU down to 40 MHz on battery (APB with it; a beep
     holds APB at its maximum, the UART only matters on the cable, where 80 MHz stays); no 30 s
     timer redraw when nothing changed (the minute redraw stays); `SD_EN` low while no card is used
     (a change to Seeed's `board.cpp`, recorded in `NOTICE.md`); the accelerometer's output rate
     from 104 Hz to about 12.5 Hz.
     Done (owner, 2026-12-05, `feature/HUD-043-no-timer-redraw`): the 30 s timer redraws only while
     the clock is unknown (`timer_redraw_due()`); with a clock the minute's redraw keeps durations,
     the charge and eco charge (HUD-045) current. Hand check: with the clock known, About's and the
     status bar's minute labels still change each minute; after a boot without aHerald, `STALE`'s
     age still counts up.
     The CPU's clock follows motion (owner, 2026-12-06): on battery the CPU may drop to 40 MHz once
     the accelerometer has seen no movement for 5 s and no button or touch came; any movement, input
     or the cable brings 80 MHz back at once. A beep holds the APB clock at 80 MHz (the LEDC counts
     from it); SPI, I2C and Wi-Fi take their own locks; the UART runs from the crystal. The decision
     is `hud::Pace` in `main/core/` with host tests. `SD_EN` goes low at boot (no card is used); the
     accelerometer runs at 12.5 Hz in low-power mode instead of 104 Hz high-performance.
     Hand check: on battery, still, then picked up: turns still show within about 1.5 s; beeps keep
     their pitch whether the device was still or moving; panel refreshes, buttons, touch and Wi-Fi
     polling work as before; then a night's run against `-73MA`.
     Owner, 2026-12-06, combined build `0.20.2+2666403`: on battery a turn shows after about 2 s,
     not 1.5 s (up to 1 s to the next reading on battery, the settling and the refresh). Decided
     by the owner the same day: on battery the accelerometer is read every 500 ms while the device
     is in use (`hud::Pace`) and every 2 s while it lies still, 100 ms on the cable or while a turn
     settles as before (`hud::turn_poll_ms`). Hand check: picked up and turned, a turn shows within
     about 1.5 s; turned from lying still, within about 3 s. Open: that check and the night's run.
     Night's run (owner, 2026-12-06 to 07, combined build `0.20.2+6b5594a` with steps 1 to 9,
     HUD-044, HUD-049 to HUD-055, from 100 % with ECO CHARGE on, untouched): `LAST 8H35M -1071MAH
     -125MA`, 100 to 86 %. Not comparable with `-73MA`: the host slept through the night and
     aHerald was not running in the morning, so the Wi-Fi was joined (-86 dBm) but every poll
     failed with `poll open: ESP_ERR_HTTP_CONNECT`, once a minute all night (488 problems in the
     log). A poll that fails costs about 50 mA more on average than one that is answered; step 10
     below answers it. The night's run against `-73MA` with aHerald answering is still open.
  10. Polls back off while aHerald does not answer (owner, 2026-12-07): on battery, after two
     polls in a row that got no data or confirmation, the wait doubles from 60 s up to 5 minutes
     (`hud::poll_interval_ms`); the first answered poll brings 60 s back; the cable keeps 15 s.
     Hand check: on battery with aHerald quit, About's LOG shows `poll open` problems 1, 1, 2, 4
     and then 5 minutes apart; started again, the data comes within 5 minutes and the polls go
     back to once a minute; then a night with the host asleep against the night above.
     Night's run (owner, 2026-12-07 to 08, combined build `0.20.2+c640ff9` with steps 1 to 10,
     HUD-044, HUD-049 to HUD-056, from 100 % with ECO CHARGE on, untouched; read on the cable
     at 07:17): `LAST 7H12M -1210MAH -168MA`, 84 %
     on the cable with ECO CHARGE holding, `UP 12H42M` since a deep-sleep wake, `REFRESHES: 13
     FULL, 1202 PARTIAL`, Wi-Fi -74 dBm, LOG: none since boot. The host did not sleep (pmset: last
     sleep 2026-12-07 07:02), so aHerald answered all night and step 10's backoff never started.
     This is more than twice the `-73MA` of steps 1 to 7 with answered polls, and more than the
     `-125MA` night with failing polls, so the 50 mA put on failing polls above is in doubt: some
     change after `50b6a92` (steps 8 and 9, HUD-049 to HUD-056) or the night's use draws more.
     From 100 % and untouched (owner), so 100 to 84 %, about 2.2 % an hour against 0.9 %.
     Open: find the cause with HUD-059's power log over a night on battery.

- [ ] **HUD-056 — A long tap, and a swipe down for fresh data.**
  Asked by the owner on 2026-12-07: with the poll wait growing to 5 minutes while aHerald does not
  answer (HUD-043 step 10), fresh data must be asked for on demand; and touch gets what OK held does.
  - A finger held still (within a tap's reach) for 0.8 s, as long as OK held, acts as OK held while
    it still rests, with the long click; its release is not a tap as well (`hud::held`).
  - A swipe from the top down on any page (every page but the Clock and Settings shows aHerald's
    data, the Weather page Open-Meteo's): the Wi-Fi task polls aHerald at once, or joins a saved
    network at once when none is joined, and counts failed polls and joins from zero
    (`hud::PollBackoff`); the forecast is asked for at once unless one came within the last minute
    (`WeatherPoll::on_refresh`). While a wait covers the screen it only acknowledges it. While USB is
    fresh nothing is polled: its data is current. With Wi-Fi off it does nothing but the click.
  - Depends on HUD-043 step 10 (branch `feature/HUD-043-pace-touch-probe`).
  Hand check: (1) a finger held still on a page goes Home after about 0.8 s, before it lifts, with
  the long click; on the city picker and the Wi-Fi screen it goes back; a short tap still steps the
  view. (2) On battery with aHerald quit until the polls are 5 minutes apart (About's LOG), start
  aHerald and swipe down: the data comes within a few seconds. (3) When the Weather page says how old its
  forecast is, a swipe down brings a fresh one and the age goes away. (4) A
  swipe down while Needs you covers the screen only acknowledges it.
  Hand results (owner, 2026-12-07, combined build `0.20.2+58f14a1`): (1) and (2) work. Open: (3)
  and (4).

- [ ] **HUD-044 — Deep sleep on battery when no network is in reach.**
  Decided by the owner on 2026-12-04: on the way between places the device has no network and no
  cable, so nothing new can come; it sleeps until a hardware button or the cable wakes it.
  - When: on battery, no saved network joined, the reconnect delay has reached 60 s
    (`hud::reconnect_delay_ms`), the device has waited it once and the round after it failed, and no
    button or touch came for the last 3 minutes (the owner said 2–3). The decision lives in
    `main/core/` with host tests, as a sequence of events with controlled time.
  - Before sleeping: the status bar shows `SLEEPING SINCE HH:MM` (local time of falling asleep) in
    place of the current time, the rest of the page as it was, with a partial refresh; just
    `SLEEPING` when the clock is unknown. The e-paper keeps the picture without power.
  - Wake: only UP, DOWN, OK (GPIO 5, 6, 4) and the cable (GPIO 9, external power). No timer, no
    touch, no motion. Waking is a restart (about 1.4 s); the press that woke it only wakes it. After
    waking the device searches for its networks as after any start; with none in reach and no input
    it sleeps again by the same rule. Settings and its Wi-Fi screen work as usual while awake.
  - The power-hold pins stay held during deep sleep (Seeed's `board.cpp` already restores them on a
    deep-sleep wake); check that the panel is not cleared or fully redrawn on waking unless needed.
  - Never on external power, and never while the Wi-Fi screen waits for a scan or a join.
  - Depends on nothing; independent of HUD-043.
  Implemented on `feature/HUD-044-deep-sleep` (2026-12-05): `hud::SleepRule`, `hud::out_of_reach`
  and `hud::sleeping_label` in `main/core/sleep.*` with host tests; `main/app/deep_sleep.*` holds
  the power and the outputs (the panel's and the touch panel's power off), wakes on ext1 (UP, DOWN,
  OK low, RTC pull-ups) and ext0 (the cable high), and after a wake by a button waits until it is
  released before the buttons start. Host tests and `idf.py build` ran locally; the hand checks
  below are open. On waking the panel is redrawn in full: its controller lost its memory.
  Acceptance: host tests for the sleep rule (battery, delay reached, failed round, quiet minutes;
  none of these alone suffices; any input or the cable resets it) and for the status bar text;
  `idf.py build`. Hand check on the Sticky on battery (defined before implementing): (1) with no
  saved network in reach and no input, the device shows `SLEEPING SINCE` with the right time within
  about 6 minutes of losing the network and the battery current drops (BQ27220, recorded); (2) a
  press of UP, DOWN or OK wakes it: the clock comes back, it searches, and it sleeps again after the
  same time; (3) plugging the cable in wakes it and USB data shows; (4) a touch does not wake it;
  (5) back in reach of a saved network, a button press wakes it and it joins and polls; (6) pressing
  a button every minute keeps it awake; (7) on external power it never sleeps; (8) after an hour
  asleep the battery level is recorded and compared with an hour awake without a network.
  Hand results (owner, 2026-12-05, on battery, combined build with HUD-028, HUD-039, HUD-043
  step 7, HUD-049, HUD-051): on a walk with no network the device fell asleep as expected (1, the
  current not recorded); the owner woke it and plugged the cable in, and USB data came back: About's
  SYSTEM view showed `RESET: DEEP SLEEP`, the USB mark and 95 % on the cable (3, in part); a touch
  did not wake it (4). Remain: the current in sleep (1), sleeping again after a button wake (2),
  (5), (6), (7), (8).
  Sleep from Settings (owner, 2026-12-06, combined build `0.20.2+0b90418`, about an hour asleep,
  then woken by UP and put on the cable): `RESET: DEEP SLEEP`, `LAST 1H26M -17MAH -12MA`, 85 % to
  84 %. The run spans the time awake on battery before and after the sleep too, so the sleep itself
  drew at most 12 mA on average against 80-95 mA awake (HUD-043); the exact sleep current needs a
  run that is asleep throughout. (1) and (8) in part.
  Hand results (owner, 2026-12-07 to 08, combined build `0.20.2+c640ff9`): (5) back in reach of a
  saved network, a button wake joined and polled; (6) a press every minute kept it awake; (7) a
  on the cable it did not sleep. Remain: the current in a run asleep throughout (1, 8) and
  sleeping again after a button wake (2).

- [ ] **HUD-049 — SLEEP and POWER OFF buttons at the bottom of Settings.**
  Asked by the owner on 2026-12-05: put the device to deep sleep or switch it off by hand.
  - Two buttons in one row under Settings' items, SLEEP at the left and POWER OFF at the right;
    UP and DOWN reach them as the items after WI-FI, OK or a tap presses them.
  - Decided by the owner on 2026-12-05: a second press confirms. The first turns the button into
    `SLEEP? OK` or `OFF? OK`; the second within 5 s acts; moving away, leaving Settings or 5 s
    without it cancels.
  - Decided by the owner on 2026-12-05: on external power both are off and read `UNPLUG FIRST`
    (the board cannot switch itself off while USB powers it, and the cable would wake it at once).
  - SLEEP: as HUD-044's sleep, the status bar `SLEEPING SINCE HH:MM`; UP, DOWN, OK or the cable wake
    it. POWER OFF: the status bar `OFF SINCE HH:MM` (`OFF` without a clock), then POWER_HOLD and
    POWER_LOCK go low and the board loses power; it comes back as the board's power button brings it.
    If it is still running 2 s later (the cable came), it holds its power again and logs a problem.
  - Depends on HUD-044 (deep sleep).
  Implemented on `feature/HUD-049-sleep-power-off` (2026-12-05): the confirmation in `hud::Nav`
  (`on_power`, `tick`, `View::armed`, `View::unplug`), the buttons in `settings_lines` and
  `settings_button`, `off_label`; `app::power_off()` in `main/app/deep_sleep.*`. Host tests and
  `idf.py build` ran locally; the hand checks below are open.
  Acceptance: host tests for the confirmation (arm, act, cancel by moving, leaving or time, nothing
  on the cable), the labels and the buttons' place and taps in both orientations; `idf.py build`.
  Hand check on the Sticky (defined before implementing): (1) on battery, SLEEP then OK again shows
  `SLEEPING SINCE` and the current drops; UP wakes it; (2) a single SLEEP press reverts after 5 s
  and after DOWN; (3) POWER OFF twice shows `OFF SINCE`, the board is off (no USB enumeration after
  plugging into a charger-only port, no response to UP/DOWN); note what brings it back (OK held,
  the cable); (4) on the cable both read `UNPLUG FIRST` and do nothing; (5) taps on both buttons do
  the same as OK.
  Hand results so far (owner, 2026-12-05, on battery, combined build with HUD-043 step 7, HUD-044
  and HUD-050): POWER OFF twice switches the board off (after the fix that pulses POWER_LOCK as
  Seeed's `demo_power.cpp` does); OK held for about 2 s brings it back. SLEEP in portrait on Clock
  wakes back to Clock in portrait (after the resume word). On 2026-12-06 (owner, combined
  build with HUD-050's lift): a single SLEEP press reverts after 5 s and after DOWN (2), on the
  cable both read `UNPLUG FIRST` (4), taps on both act as OK (5). Open: the current in sleep.
  SLEEP for about an hour (owner, 2026-12-06): `LAST 1H26M -17MAH -12MA` over the whole battery
  run, the sleep and the time awake around it; at most 12 mA on average (see HUD-044).

- [ ] **HUD-059 — Diagnostics over USB: a power log and a kept problem log.**
  Agreed by the owner on 2026-12-08, after a night on battery drew `-168MA` against `-73MA`
  (HUD-043) with About too short-sighted to say why: detailed logs covering 8 to 12 hours at least,
  up to 24, kept in RTC memory (through deep sleep and restarts, not a power loss), read over USB
  through a protocol request (aHerald's AH-367, `docs/hud-protocol.md` Diagnostics), not over Wi-Fi.
  - Power log: a row every 5 minutes, 288 rows, written on a wake the device has anyway: time,
    minutes since boot, the gauge's average current, remaining capacity and voltage, the charge, %
    of the period lying still and held awake (`app::Awake`), the display loop's wakes, full and
    partial refreshes, polls answered and failed, touch interrupts, RSSI; marks for the first row
    after a start and the last before deep sleep, so a sleep's draw shows as the capacity across the
    gap. `hud::PowerLog`, `hud::PowerMeter` in `main/core/diag.*`.
  - Problem log: the last 20 problems in RTC memory with Unix time and time since their boot
    (`hud::ProblemLog`), shown on LOG as before; EARLIER for one from an earlier boot without a time.
  - `{"diag":{"id":N}}` over USB, answered by the display loop in parts of at most 3800 bytes
    (`hud::diag_records`), checked against aHerald's fixture; `"diag"` in the hello's caps.
  - Agreed by the owner on 2026-12-08 as a split: RTC memory keeps the power log and the problems,
    with starts ("start: <reset> <wake source>") and sleeps ("sleep: by hand", "sleep: out of
    reach", "off: by hand") in the same ring; a debug log of about 3400 events (256 KB) in PSRAM
    left alone at boot (`hud::EventLog`, `.ext_ram_noinit`), kept through a software restart or a
    panic but not deep sleep, read with `{"log":{"id","from"}}` page by page (`hud::log_records`,
    up to 320 events a page) and aHerald's `--hud-log`: Wi-Fi scans, joins, failed joins and losses
    with the reason code, each poll's status and time, each refresh's kind, time and cause, the
    link shown, active and still, every button, touch, cable and USB request event, problems.
  - Asked by the owner on 2026-12-08: the debug log is a build option, `-DAHUD_DEBUG_LOG=ON`, off by
    default and so in releases: every event point is compiled out (`AHUD_EVENT(...)` does not even
    evaluate its argument), no PSRAM is set aside, and the hello leaves out "log". The power log and
    the problem log with starts and sleeps stay in every build. CI builds both ways.
  - Depends on aHerald AH-367 for the command line.
  Acceptance: host tests for the stores (through a restart, damaged, full), the period's counts,
  the problem log's times, the answer against the fixture and split over parts, the request's
  parsing; `idf.py build` (RTC slow memory 7908 of 8192 bytes). Hand check on the Sticky with
  aHerald from AH-367: (1) `aherald --hud-diag` on the cable writes a document with the firmware's
  version and rows every 5 minutes; (2) after a night on battery the rows cover the night; (3) after
  deep sleep and a button wake the rows before the sleep are kept, the last marked 16 and the next
  8, and the capacity across the gap gives the sleep's draw; (4) a problem logged before a restart
  still shows on LOG after it; (5) the LOG screens and SYSTEM look as before; (6) `aherald --hud-log`
  on the cable writes the events since the start, numbered without gaps, `--since` reads on from the
  given number, and a software restart or a panic keeps them (a reset by the EN line, reported as
  `power_on`, powers the chip down and clears RTC memory and PSRAM alike); (7) after a deep sleep LOG shows
  "sleep: out of reach" or "sleep: by hand" and then "start: deep_sleep up" (or the button or
  cable that woke it).
  Hand results for the debug log (2026-12-08, firmware `0.35.8+c8e8b10`, aHerald `0.28.5+6af804a`,
  macOS, USB, on the cable): (6) `aherald --hud-log` wrote 17, then 18 and 20 events numbered from 1
  without gaps (start, link, refreshes with their times and causes, Wi-Fi scan, join at -75 dBm after
  4 s, a failed poll while aHerald was stopped, diag requests); `--since 18` read on from 18; the
  first `--hud-log` right after flashing and starting aHerald timed out once, unexplained, and every
  later one answered. A hard reset through the port's RTS gave `power_on` and cleared the problem
  ring and the debug log, as the EN line powers the chip down. Opening the port on macOS did not
  reset the board this time. Open: (2), (3), (4), (7), and (6)'s software restart.
  Hand results (2026-12-08, firmware `0.35.8+fdcc9a1`, aHerald `0.28.5+c6ac335`, macOS, on the
  cable): (1) `aherald --hud-diag` answered with `fw` `0.35.8+fdcc9a1`; its first row after 5 minutes
  `[1796713131,300,13,0,6289,3942,84,0,5,2847,4,8,0,0,8,-80]` (start, cable and joined marks, still 0
  and about 2850 wakes as the cable's 100 ms turn reading gives, no polls while USB is fresh, held 5 %);
  (5) SYSTEM and LOG by screenshot as before, the empty LOG reading NONE. Seen: one restart reported
  as `power_on` about a minute after flashing and starting aHerald, cause unknown. Open: (2), (3), (4).
  Hand results for deep sleep (2026-12-08, aHerald `0.28.5+6af804a`, Linux, USB, sleeps on battery,
  woken by a button or the cable): (7) LOG and the problem log showed `sleep: out of reach` then
  `start: deep_sleep up` and `start: deep_sleep ok` (firmware `0.35.8+b4fcea2`), `sleep: by hand`
  then `start: deep_sleep cable` (`0.35.8+b4fcea2`, `+e739efb`). (3) failed until `b14d87e`: after
  each sleep the power log came back empty while the problem log beside it in RTC memory was kept;
  `e739efb` reported `power log cleared: crc` (magic kept), and a pattern of counting 16-bit words
  laid over the store before sleep (`AHUD_RTC_PATTERN`, owner's proposal, `0.35.8+9767cdf`) came
  back with exactly `PowerStore::rows` zeroed (3456 words, 0x5000000C to 0x50001B0B). Cause:
  PowerRow's default member initialisers gave the store a constructor, which the start runs on
  the static object despite `RTC_NOINIT_ATTR`; fixed in `b14d87e` with a host test and
  `static_assert`s. On `0.35.8+b14d87e` the rows before a 2 min 19 s sleep were kept, the last
  `[1796728511,480,16,-484,6205,3919,83,0,6,2118,0,14,0,0,52,0]` marked 16, and no `power log
  cleared` after it. Seen: a 31-minute sleep with a cable wake drew about 4 mAh (`LAST 31M -4MAH
  -8MA`, about 8 mA, the summary of the battery run). Open: (3)'s first row after the wake marked 8
  and the sleep's draw from the rows across a sleep of 30 minutes or more; (2), (4), and (6)'s
  software restart.

- [ ] **HUD-045 — Keep the battery between 60 and 80 % on the cable (eco charge).**
  Asked by the owner on 2026-12-05: the Sticky stands on the cable most of the time, and a battery
  held full ages faster. The BQ25616 charger's EN_BAT_CHGn (GPIO 39, `PIN_BAT_CHG_EN`, active low) is
  set low once at boot by Seeed's `sticky_charger_init()`; its power path runs the device from the
  cable while charging is off.
  - On external power, charging stops at 80 % and starts again at 40 % (the fuel gauge's
    StateOfCharge); between them it keeps its last state, so it does not toggle. On battery the pin
    does not matter. The decision (hysteresis, a missing or failed gauge reading: charge) lives in
    `main/core/` with host tests.
  - Open questions to settle before implementing: whether the limit is a Settings option or always
    on (and its default); what the pin does through a restart, light sleep (HUD-043) and deep sleep
    (HUD-044), and whether it needs a hold; whether the status bar's bolt should tell "on the cable,
    not charging" from "charging". The change to `main/seeed/sticky_charger.cpp`, if any, goes into
    `NOTICE.md`.
  - Depends on nothing; HUD-043's light sleep must keep the pin's level.
  Settled by the owner on 2026-12-05: the limits are 60 and 80 % (the lower one sets the least
  charge the Sticky leaves the cable with; aging is mostly the 80 % ceiling); `ECO CHARGE: ON/OFF`
  on Settings after CLICK SOUND, on by default, OFF charges to full; the status bar shows a plug
  instead of the bolt while the charger is held off. The pin keeps its level in light sleep
  (`keep_outputs_in_sleep()`, HUD-043); at boot Seeed's init enables charging and the first draw
  applies the rule, the first decision between the limits being not to charge.
  Acceptance: host tests for the hysteresis; `idf.py build`. Hand check on the Sticky (defined
  before implementing): (1) on the cable above 80 % the gauge's current goes to about 0 mA (About)
  and the level stays, the plug shows; (2) on battery down to below 60 %, then on the cable, it
  charges (positive current, the bolt) up to 80 % and stops; (3) a restart and a USB port opening
  in between keep the rule; (4) unplugged, the device runs from the battery as before; (5) ECO
  CHARGE OFF on the cable at 80 % charges on.
  Done on `feature/HUD-045-eco-charge`: `ChargeGate` in `main/core/charge.*`, the prefs' bit 0,
  `sticky_charger_enable()`, the plug icon; host tests, `.pgm` pages, `idf.py build`. Remains: the
  hand check.
  Hand results (owner, 2026-12-05, combined build, on the cable at 95 %): ECO CHARGE OFF started
  charging, ECO CHARGE ON stopped it at once; the charger's own LED showed both (5, and 1 in part:
  the gauge's current not read). On 2026-12-06, back on the cable at 93 % with ECO CHARGE on, About
  showed `93%, 4041 MV, 0 MA` and `CHARGER: HELD BY ECO CHARGE` (1). Remain: (2), (3), (4).

- [ ] **HUD-048 — The links' lines from Settings to About.**
  Asked by the owner on 2026-12-05, before HUD-047: the link, the data's age and the token's state
  leave Settings for About, under the battery's lines (HUD-043). Standing tall each keeps its line;
  standing wide the battery's lines become one and the links' one, parted by " · " (`kBullet`) as on
  the Weather page. Settings keeps only its items. Then (owner, same day) the token's line reads
  `TOKEN`, and the data's age (`DATA: ... AGO`, which said `now AGO` for fresh data) leaves the page:
  the status bar's `STALE` tells it, and HUD-046's debug page will. Depends on HUD-043's About lines (its branch). Done on
  `feature/HUD-048-about-info`: host tests, `.pgm` pages, `idf.py build`. Remains: the panel in
  both orientations (legible, the wide link line at its smaller size).

- [ ] **HUD-047 — The wait beep's volume; quieter clicks.**
  Decided by the owner on 2026-12-05. The buzzer is passive, driven by the LEDC at 2400 Hz and 25 %
  duty today (`sticky_buzzer.cpp`); a piezo is loudest at 50 % duty and at its resonance.
  - The wait beep (a session starts to wait) gets a volume in Settings, `LOW`, `MID`, `HIGH`, kept
    in NVS with the other preferences; default `HIGH`; it sounds at the buzzer's resonant frequency.
    The steps' duties are chosen by ear on the Sticky.
  - Clicks (HUD-042) are only feedback that a press or tap was taken, like a phone's taptic: one
    fixed quiet sound, low duty and off the resonance; not affected by the wait volume. The click
    sound switch stays as it is.
  - First, a hand sweep on the Sticky to find the resonance: a throwaway build beeps 2000 to
    4500 Hz in steps of 250 Hz at one duty, the owner says which is loudest; then the same for a
    few duties at that frequency to pick `LOW`, `MID`, `HIGH` and the click's sound. The build is not
    committed; the chosen numbers are recorded here.
  - `sticky_buzzer` gains a beep of a given frequency, duty and length (a local change, recorded in
    `NOTICE.md`); the volume's steps and what each sound uses live in `main/core/` with host tests.
  - Depends on nothing.
  Acceptance: host tests for the setting (its default, NVS encoding, the Settings line) and for the
  sounds each event uses; `idf.py build`. Hand check on the Sticky: each wait volume is audibly
  different and `HIGH` is the loudest the buzzer gives; clicks are quiet but heard; a restart keeps
  the volume; on battery the beeps sound whole (HUD-043's lock).
  Then (owner, same day) the volume is the wait sound's own value, `WAIT SOUND: OFF / LOW / MID /
  HIGH`, one item, no compatibility with the old byte needed.
  Done on `feature/HUD-047-wait-volume`: `WAIT SOUND` steps OFF, LOW, MID, HIGH, prefs bits 3–4; `wait_tone()`/`click_tone()` in `main/core/buttons.cpp`;
  `sticky_buzzer_tone()`; host tests, `.pgm` pages, `idf.py build`.
  Sweep by ear (owner, 2026-12-05, throwaway builds not committed): 2000 to 4500 Hz in 250 Hz steps
  at half duty, loudest 3500; then a tuner on About (OK the frequency, UP/DOWN the duty, a tap a
  20 ms click): the wait beep at 3600 Hz, LOW 32, MID 96, HIGH 512 of 1024, 60 ms; the click at
  1500 Hz, duty 16. Then (owner, same day) a change of a sound setting plays the choice: the wait
  beep at its new volume, a click when the click sound comes on (`setting_tone()`). Remains: the
  hand check above with these numbers, and hearing each choice as it is made.

- [ ] **HUD-060 — The page turns while the owner walks.**
  Found by the owner on 2026-12-08: walking with the Sticky in hand, a turn never showed. The
  `hud::Settler` counts any reading that differs from the one before by more than 0.2 g on an axis
  as movement and starts its 300 ms again; a step's jolt (about 0.2 to 0.5 g, twice a second) does
  that to nearly every pair of readings, taken one at a time every 100 or 500 ms.
  Agreed by the owner on 2026-12-08, without the gyroscope: decide on the direction of gravity in
  the panel's plane rather than on jumps between raw readings. Smooth the readings at the sensor's
  rate, compare the smoothed direction with the candidate orientation's axis, and show it once the
  direction stays close to that axis and has stopped turning for a while, so a step's jitter is
  ignored and a hand still turning holds the refresh back. Thresholds (angle, turn rate, settle
  time) come from a recording.
  - Recording: `idf.py -DAHUD_DEBUG_LOG=ON -DAHUD_IMU_TRACE=ON build` reads the accelerometer
    every 80 ms (each sample of its 12.5 Hz) and writes `imu x y z` in mg into the debug log; read
    with `aherald --hud-log` right after the walk (about 4.5 minutes fit).
  - Depends on HUD-059 (debug log).
  Acceptance: host tests that replay the recorded walk: no turn while walking in one orientation,
  each turn the owner made shown once, after the hand stops; the existing turn tests still pass
  (still device, leaning up to 60 degrees, turning over without stopping at the sideways layout);
  `idf.py build`. Hand check on battery: walking with several turns, each shown within about
  1.5 s after the hand stops, and none while walking straight; on the table as before.
  Progress (2026-12-08, on `feature/HUD-059-diag`): the trace build recorded a walk with 16
  quarter turns (`test/fixtures/imu/walk.txt`); replayed on the host the old Settler showed 14 of
  them reading every sample and 12 at the battery's 500 ms, some out of order. The Settler now
  smooths the direction (0.3 s, 35 degrees, 90 degrees a second, 300 ms) and the driver reads the
  accelerometer's FIFO, so every sample reaches it with no extra wake (`SampleClock` times them
  80 ms apart). A second walk on `0.35.8+b6c4879` on battery showed 16 of 18 turns, 13 within 0.7 to
  1.3 s; the two late ones (5.2 and 3.6 s) leaned far back, about 0.44 g in the panel's plane, so
  the Settler takes an edge from 0.35 g (`walk-leaning.txt`, `9767cdf`). Open: the hand check above
  on `9767cdf` or later, with a minute of walking straight.

- [ ] **HUD-064 — Spikes of the gauge's current in the debug log; charging only on the cable.**
  Asked by the owner on 2026-12-09, after the night of 2026-12-08 on battery (release
  `0.37.9+5372f23`, still, aHerald answering over Wi-Fi): 96 mA on average, about 80 mA without one
  half hour (00:36 to 01:06) that drew about 380 mA, peaking near 640 mA, while the power log's
  counters (wakes, refreshes, polls, held) did not change. The power log's five-minute rows only
  show such a spike as an average, and the release has no debug log.
  - With each draw (about once a minute) a debug build reads the gauge's average current; on battery
    a draw from 150 mA starts a spike (`current high: -380 mA, 7189 mAh`), its readings follow at
    most every 50 s, and below 120 mA or on the cable it ends with its length, its peak and the
    charge used (`hud::CurrentWatch`). Release builds neither read nor log it.
  - The power row's flag 2 and the diagnostics' `charging` held eco charge's decision even on
    battery, so a night on battery read as charging; they now say charging only on the cable, as
    About's `CHARGER:` line already does. A change of the value on battery, not of the fields; the
    wording in `../aHerald/docs/hud-protocol.md` goes with aHerald.
  - Depends on HUD-059.
  Acceptance: host tests; `idf.py build`. Hand check: a night on battery with the debug build, then
  `aherald --hud-log` before `--hud-diag`: a spike, if one comes, shows with its readings and its
  end; the power rows on battery carry no flag 2.

- [ ] **HUD-065 — A DEBUG screen of switches for measuring the draw on battery.**
  Asked by the owner on 2026-12-09, after a 28-minute run on battery with the debug build
  `0.37.9+fdccd0e` drew 157 mA on average (`LAST 28M -75MAH -157MA`, rows of 108 to 288 mA) against
  about 80 mA through the night before, with the power log's counters as usual: the owner turns
  things off one at a time and measures.
  - In a debug build (`-DAHUD_DEBUG_LOG=ON`) Settings gets a third button in its bottom row, DEBUG,
    the last item UP and DOWN reach; it opens a screen over Settings with six switches and BACK,
    drawn as Settings' rows: `POLLS` (aHerald's polls over Wi-Fi), `WEATHER` (Open-Meteo's
    forecast), `WI-FI` (the radio: stopped, and started again), `WI-FI SAVE` (`AUTO` as HUD-043
    sets it, `MIN` every beacon, `NONE` the radio awake), `IMU` (the accelerometer and so turns),
    `MINUTE` (the redraw each minute for the status bar's time). OK or a tap changes one; BACK or
    OK held goes back to Settings. They are not kept: a start turns them all on. Each change goes
    into the debug log. Release builds have neither the button nor the screen.
  - The choice of the radio's power save lives in `hud::wifi_sleep`; the switches and their lines
    in `main/core/prefs.*`; the screen in Nav.
  - Depends on HUD-059 (debug log) and HUD-064.
  Acceptance: host tests (Nav, the lines, the power save's choice, taps; the screen drawn inside
  the frame in both orientations, `.pgm` pages); `idf.py build`. Hand check on the Sticky (debug
  build): (1) DEBUG opens the screen, each switch changes and BACK returns; (2) each switch acts:
  POLLS OFF stops `poll:` events, WI-FI OFF gives no RSSI and no polls and ON joins again, WEATHER
  OFF asks no forecast, IMU OFF no turns, MINUTE OFF no `(minute)` refreshes; (3) runs of 20 to 30
  minutes on battery, still, one switch off at a time, each compared by the gauge's mAh.

- [ ] **HUD-066 — The device hung when the cable came after a button wake; a watchdog that logs.**
  Seen by the owner on 2026-12-09 (debug build `0.37.9+4e07587`, Wi-Fi switched off on the DEBUG
  screen, ECO CHARGE on, Linux host with aHerald resident): the Sticky lay on battery, was woken
  with a button, drew Home, and the cable went in at 10:23:40 (kernel log). From then on the panel
  stayed on Home with the clock at 10:23, buttons did nothing, `aherald --hud-diag` and
  `--hud-log` timed out (aHerald held the current port), and the charge LED stayed on until the
  battery was full (100 % after the reset, so ECO CHARGE's 80 % stop was not applied: the display
  loop, which runs the charge gate, did not run). Nothing restarted it for about 20 minutes. The
  RST button then started it as `power_on`, which cleared the RTC problem and power logs and the
  PSRAM debug log, so the hang left no trace.
  - Facts from the code: `CONFIG_ESP_TASK_WDT_PANIC` is not set and no task subscribes to the task
    watchdog, so a blocked display loop is never noticed; automatic light sleep is on
    (`CONFIG_PM_ENABLE`) and only `PowerPolicy::update()` in the display loop takes the no-sleep
    lock once the cable is in, so with that loop stuck the UART may never receive (which would also
    explain the silent USB). `on_cable()` disables the pin's interrupt but leaves its level-high
    light-sleep wakeup enabled until the loop re-arms. Neither is shown to be the cause.
  - Part 1 (this branch): the task watchdog restarts the device when the display loop does not
    pass for 60 s (a software restart keeps all three logs); the loop leaves a mark of its stage in
    RTC memory, and the next start logs `watchdog: stuck in <stage> at <ms> ms`
    (milliseconds since that boot, matching the debug log's times) next to `start: watchdog`.
  - Part 2: reproduce (on battery, woken by a button, cable in; with Wi-Fi on and off) and fix the
    cause with a test where it lies in `main/core/`.
  - Depends on HUD-059 (logs) and HUD-065 (switches).
  Acceptance: host tests for the mark and its line; `idf.py build`. Hand check on the Sticky (debug
  build): (1) a normal day on battery and on the cable gives no `start: watchdog`; (2) the hang
  reproduced, or at least one watchdog restart read back with `aherald --hud-diag` and `--hud-log`,
  its stage line present; then the cause, its regression test and fix.
  Hand results (owner, 2026-12-09, debug build `0.37.9+7299ae5`, Linux, aHerald resident, USB):
  two rounds of SLEEP by hand, a button wake and the cable put in on Home (the second 8 s after the
  wake: `event: cable`, `refresh partial (power)`, `link: usb` 30 s later) did not hang and gave no
  `start: watchdog`. Both rounds ran with Wi-Fi on: the DEBUG switches are not kept over deep sleep,
  so turning WI-FI off before SLEEP does not carry over (no `switch:` event after the wake; Wi-Fi
  scans every 4 to 10 s). Not reproduced yet; a round with WI-FI turned off after the wake, and a
  longer sleep as on 2026-12-09 morning, remain.
  Cause found (2026-12-09, UART logged through a pty proxy with aHerald resident): opening the
  Dashboard by touch overflowed the 8 KB main task ("A stack overflow in task main has been
  detected"); the software restart kept the GPIO matrix, so with the cable in the cable pin's
  level-high interrupt fired at once when boot installed the ISR service, and the interrupt
  watchdog restarted the device 70+ times in a row (`gpio_intr_service` in every backtrace) until
  RST. That is the morning's picture: frozen panel, silent USB, charger unmanaged; the task watchdog
  of part 1 cannot help, the loop is in boot. Fixed: boot turns off every GPIO interrupt and
  wakeup first (after it, the same overflow gave one restart, `start: panic` and the logs kept);
  the main task has 16 KB; a debug build logs each new stack peak; the end-of-stack watchpoint is
  on in every build. Hand check (debug build `0.37.9+b646817`, USB, aHerald resident, on the
  cable, 19 min, 25 touch gestures over all pages): peak 6704 bytes at boot, 7200 on Home, 8192 at
  the first Dashboard, 8336 at most; no panic or restart. What crashed in the morning is not
  proven to be this overflow.
  Remain: buttons over all pages; a day of ordinary use on battery and on the cable with no
  `start: watchdog` or `start: panic`, and the stack peak read back.

- [ ] **HUD-063 — Say that a release build has no debug log.** Depends on nothing; may need an
  aHerald change (AH-NNN) if the wording comes from there. Found on 2026-12-08: `aherald --hud-log`
  against release firmware 0.37.9 says "the HUD firmware is too old for this request (update it)",
  because a build without `AHUD_DEBUG_LOG` offers no `log` in its hello. Updating does not help.
  Acceptance: against a release build the message says the debug log is only in a debug build, with
  the firmware's version; a test for the choice of message.

- [ ] **HUD-061 — The first diagnostics request after a start goes unanswered.**
  Seen on 2026-12-08 every time (six starts, firmware `0.35.8+b4fcea2` to `+b14d87e`, aHerald
  `0.28.5+6af804a`, Linux, USB): the first `aherald --hud-diag` after the device starts (flash,
  deep sleep wake) times out with "the HUD did not answer in time", while the device logs
  `event: diag`; the second answers at once. Once on macOS too (HUD-059's hand results).
  - Depends on HUD-059 and aHerald's AH-367.
  Acceptance: the cause found with the debug log and aHerald's side; a reproducing test (a sequence
  of events with controlled time) where it lies in this firmware; the first request after a start
  answered on the Sticky.

## Text

- [ ] **HUD-055 — Durations leave out a smaller unit of zero.**
  Asked by the owner on 2026-12-06 after seeing `-3d0h` on Quota's pace: `hud::format_duration`,
  the one function every page writes a duration with, now writes `3d` for `3d0h` and `2h` for
  `2h00m`; `2h05m` and `3d1h` stay.
  - Depends on nothing.
  Acceptance: host test; `idf.py build`. Hand check on the Sticky: a reset or an age on a whole hour
  or day reads without the zero.

## Diagnostics

- [ ] **HUD-018 — A screenshot over USB.**
  Driven by aHerald's AH-347 (asked by the owner on 2026-12-03, who agreed that the device sends its
  screen back on this explicit request over the cable). Protocol: aHerald's `docs/hud-protocol.md`,
  "Screenshot (USB only)"; fixtures in `test/fixtures/shot/` from `scripts/sync-fixtures.sh`.
  - The hello names `"shot"` in `caps`. `{"shot":<id>}` over USB answers with the upright frame last
    sent to the panel, in `rle1`-compressed, base64 chunks under the 4096-byte line limit, or with
    `no_frame` / `busy`. Never over Wi-Fi.
  - The USB task sends one chunk at a time and reads between chunks, so snapshots and heartbeats
    keep arriving and the panel keeps refreshing. No `ESP_ERROR_CHECK` or abort on this path.

  Acceptance: host tests write aHerald's fixture reply byte for byte from its fixture frame, read the
  request and refuse a bad one, and the hello names the cap; `idf.py build` passes.

  Hand check (still open): device on USB, aHerald from its `feature/AH-347-hud-screenshot` branch
  with `[hud] serial_port` set. `aherald --hud-screenshot shot.png` in landscape and again with the
  device turned to portrait: each PNG matches the panel, upright, in under about 5 s, while agent
  events during the transfer still reach the panel. Record the firmware commit, aHerald version, OS
  and times in `DONE.md` (and AH-347 in aHerald's `DONE.md`).

- [ ] **HUD-075 — The debug log in every build but an official release.**
  Asked by the owner on 2026-12-10, after a night's run read with a release image whose
  `--hud-log` answered "firmware is too old": firmware for hand checks and night runs should always
  carry the debug log. `AHUD_DEBUG_LOG` defaults to ON; the `Release` workflow alone builds with
  `-DAHUD_DEBUG_LOG=OFF`; CI's second build checks that release variant compiles and uploads the
  default, debug, build as its artifact. The rule is in `AGENTS.md` (CI and release).
  Acceptance: CI passes (`build/` with the debug log, `build-release/` without). Open: at the next
  release, the drafted image's hello does not offer `log` (`aherald --hud-log` says the firmware is
  too old) and Settings has no DEBUG; record it with that release in `DONE.md`.

- [ ] **HUD-091 — A panic in `imu_monitor` leaves SCL held low, and boot's bus reset does not free it.**
  Found by the owner on 2026-12-22 (debug build `0.42.12+baab1b3`, Linux, USB): the Sticky, in the
  weather station's hourly deep sleep at 84 %, was plugged in; it seemed hung with an empty battery and
  worked again after a restart. `aherald --hud-diag` afterwards, problems in order:
  `start: deep_sleep cable`; `start: panic none`; `dump: cause 66 pc 4039093f imu_monitor`;
  `bus held 1/0, reset ESP_OK, now 1/0`; `Fuel gauge: ESP_ERR_NOT_FOUND`; `RTC: ESP_ERR_NOT_FOUND`;
  `accelerometer: unavailable`; `Reading the RTC: ESP_ERR_INVALID_STATE`; `Fuel gauge: found after 85 s`;
  `RTC: found after 85 s`; then at 09:57:53 `start: panic none`; `dump: cause 71 pc 400570e7 main`.
  The battery was not empty: 84 % before, 85 % (3930 mV) after.
  - Unlike HUD-083's guess (SDA held), the levels are SDA high and SCL low, and
    `i2c_master_bus_reset()` returned `ESP_OK` without changing them. What holds SCL is not known: a
    sensor, or the S3's own I2C controller or pin after the restart.
  - HUD-083's second look brought the gauge and the RTC back after 85 s. The accelerometer is not
    looked for again, and until then the status bar shows an empty battery.
  - The causes of both panics are not known; whether they are one fault neither.
  - Read on 2026-12-23 (macOS), with a rebuild of `baab1b3` whose ELF SHA-256 equals the device's
    (`c9182ff5...`):
    - The first panic, cause 66, is a double exception; pc 4039093f is `_xt_context_save`
      (`xtensa_context.S:202`): saving `imu_monitor`'s registers on its own stack for an interrupt. Its
      dump was overwritten by the second.
    - The second, still in flash: task `main`, exccause 0x47 (71, `CacheError`), pc 400570ea, `memset`
      from `hud::fill` (`draw.cpp:355`), `hud::render` (`render.cpp:1497`), `DisplayLoop::draw_frame`
      (`display_loop.cpp:495`), 85.3 s after the start, on the cable, no link live. It is the draw that
      had just found the gauge and the RTC again. The write was in bounds (row 91 of the frame in
      PSRAM), no task was in a flash operation, main had 14.9 KB of stack free. Cause not known.
  - Hypothesis for the first, not shown: `imu_monitor`'s stack is 3072 bytes, and `monitor_task` alone
    takes 976, `read_fifo` 256; the failed read's `ESP_LOGE` and an interrupt's frame come on top, so an
    I2C error as the cable wakes the device could run past its end. Measure the task's least free stack
    with a failing read first, then size it.
  Acceptance: both PCs and, if it is still there, the dump's backtrace recorded here; the cause of the
  `imu_monitor` panic found and fixed, with a host test where it lies in `main/core/`; a boot with SCL
  low and SDA high frees the bus, or reports what holds it, and finds the gauge, the RTC and the
  accelerometer without a second restart; `idf.py build`. Hand check on the Sticky (debug build): ten
  times from the weather station's deep sleep, put the cable in: no `start: panic`, and the battery's
  percent shows within 10 s.

- [ ] **HUD-083 — The sensors after a restart: free the I2C bus, look for the gauge again.**
  Found on 2026-12-13 (same run as HUD-082): after the 09:46 `start: panic` the boot logged
  `Fuel gauge: ESP_ERR_NOT_FOUND`, `RTC: ESP_ERR_NOT_FOUND` and `accelerometer: unavailable`, so for
  3 h 40 min the status bar showed an empty battery, About showed `--`, the power log had no time,
  mA, mV or %, the HUD stayed landscape, and ECO CHARGE, with no charge to read, charged to 100 %.
  The 13:26 panic's restart found all three. `battery_init()` runs once at boot and a failed probe
  leaves the gauge out until the next restart. Not proven: that the panic cut an I2C transfer
  short and a sensor kept holding SDA through the software restart (the sensors' power is not
  cycled by it).
  - At boot, before the sensors are probed, the sensor bus (`PIN_SENSOR_SDA` 1, `PIN_SENSOR_SCL`
    0) is checked and freed if held (SCL pulses until SDA is released, then a STOP), and the debug
    log says so. If this touches `main/seeed/board.cpp`, the change goes into `NOTICE.md`.
  - A gauge (and RTC) missing at boot is looked for again now and then, rate-limited and without
    waking an idle device for it; the policy (when to try, how often) lives in `main/core/` with
    host tests. Once found, the battery and the clock come back without a restart.
  - Depends on nothing; HUD-082's dump may show what the panic interrupted.
  Acceptance: host tests for the retry policy; `idf.py build`. Hand check on the Sticky (debug
  build), defined before implementing: (1) a normal boot logs no bus recovery and shows the battery;
  (2) with SDA held low by hand or a test fixture at boot, the log shows the recovery and the
  battery and clock show; (3) if the gauge is made unreachable at boot and comes back, the percent
  returns within the retry interval without a restart; (4) the next `start: panic` with the cable
  in is followed by the battery's percent and the clock.
  Done on `fix/HUD-082-083-panic-dump-and-sensor-bus`: `app::sensor_bus_check()` after
  `board_init()` (both lines read; if either is low, `i2c_master_bus_reset()`, which on the S3 clocks
  SCL until SDA is let go and sends a STOP, and a problem with the levels before and after), so
  `main/seeed/` is untouched; `hud::ProbeRetry` (a minute after boot, then doubling up to 15
  minutes), asked with each draw for the gauge and the RTC, the RTC's time taken only when the
  device has none; `Fuel gauge: found after N s` / `RTC: found after N s` problems. The bus is reset
  only at boot: a reset while the IMU or SHT40 is mid-transfer would break theirs. The
  accelerometer missing at boot is not looked for again (out of scope; landscape as before).
  Ran locally: host tests (`a_missing_sensor_is_looked_for_again_with_a_growing_pause`,
  `a_sensor_present_is_not_looked_for`), a fresh debug build and the release variant. Remains: the
  hand check.

## Settings in two columns and the weather station (asked 2026-12-13)

- [ ] **HUD-086 — Settings in two columns when the device lies wide.**
  Asked by the owner on 2026-12-13: lying wide (800 x 480) Settings has no height left for another
  item, while standing tall it has. Lying wide its rows go into two columns, the first half of the
  items on the left and the rest on the right, top to bottom; standing tall they stay one column.
  UP and DOWN still step through the items in their order, then the buttons; taps land on the row
  under the finger; the problem box goes under the longer column. The DEBUG screen, drawn with the
  same rows, follows. An agreed design change: one commit with README, no red/green pair.
  - Depends on nothing; HUD-087's new item needs it.
  Acceptance: host tests green (the rendering invariants: rows inside the page, none overlapping,
  in both orientations), `.pgm` pages of Settings and DEBUG in both orientations looked at,
  `idf.py build`. Hand check on the Sticky: Settings lying wide shows two columns, every row and
  button is reached by UP and DOWN and by a tap; standing tall it is one column as before.
  Done on `feature/HUD-086-settings-columns` (2026-12-13): `settings_row()` takes the number of
  rows and lays them out in two columns lying wide; the problem box goes under the longer column.
  Ran locally: host tests, `idf.py build`; the `.pgm` pages looked at. Remains: the hand check.

- [ ] **HUD-087 — A weather station mode on battery.**
  Asked by the owner on 2026-12-13: on battery the Sticky can stand as a weather station that asks
  aHerald nothing and wakes the network once an hour for the forecast.
  - `WEATHER STATION: ON/OFF` on Settings right after ECO CHARGE, off by default, kept with the
    other preferences. The mode is active when it is on and the device runs from the battery; the
    cable ends it at once and the device works as before (USB, Wi-Fi polls).
  - While active: no polls of aHerald; the radio is off between forecasts and started once an hour
    to fetch the forecast and its air quality (a failure retries after 15 minutes, doubling to an hour,
    and a join that takes over 90 s counts as a failure, so a missing network does not keep the
    radio up).
  - Sessions, Agent, Quota and the Dashboard show WAITING FOR AHERALD with a line saying the
    weather station mode is on; the last snapshot is not shown (decided 2026-12-13). Back on the
    cable everything comes anew.
  - The status bar shows `WEATHER HH:MM` (the forecast's time) instead of the current time, so a
    page needs no redraw each minute: pages are redrawn when something changes, at least hourly;
    only the Clock page keeps its minute redraw (decided 2026-12-13). Other per-minute wakes that
    mean nothing on battery in the mode (eco charge's check, the gauge's spike samples) are looked
    at and dropped or slowed.
  - The deep sleep rule of HUD-044 (no network in reach) does not apply while the mode is active:
    the radio is off by choice, not out of reach.
  - The decision (active or not, the forecast's interval, what wakes the loop) lives in
    `main/core/` with host tests; the mode works in release builds, not only behind the DEBUG
    screen's switches (HUD-065), which may share the mechanism.
  - Depends on HUD-086 (the new item). Followed by HUD-088 and HUD-089.
  Acceptance: host tests (red, then green) for the pref's encoding, the activation, the forecast's
  interval and retries in the mode, the status bar's label, the waiting notice's line and the
  loop's wait; `.pgm` pages; `idf.py build`. Hand check on the Sticky on battery (defined before
  implementing): (1) a run of several hours with the mode on, idle on Weather or Home, compared by
  the charge's percent an hour with the HUD-043 runs; (2) the forecast's time in the status bar moves
  on once an hour; (3) Sessions shows WAITING FOR AHERALD with the mode's line; (4) on Clock the
  minute changes on time; (5) plugging the cable in brings aHerald's data back over USB within
  seconds, and the status bar's time; (6) with the mode off, nothing changes on battery.
  Done on `feature/HUD-087-weather-station` (2026-12-13): `main/core/station.*` (active, minute
  redraws only on Clock, `WEATHER HH:MM`, the room read every 15 minutes, the waiting notice's line,
  `StationRadio` giving up a join after 90 s), `WeatherPoll` hourly in the mode with retries from
  15 minutes, `SleepRule` never out of reach in the mode, the pref's bit 5 and the Settings item;
  the Wi-Fi task parks the radio (stopped) between forecasts in every build, not only behind the
  DEBUG switch, and polls nothing in the mode; the display loop forgets the snapshot when the mode
  begins, drops what Wi-Fi brings while the mode lasts (a poll already out), and keeps the radio on
  while the Wi-Fi screen or the city picker is open; Home's Clock tile shows no time in the mode. Eco charge and the gauge's spike
  samples run with each draw, so in the mode they follow the hourly draws. A name in a Settings row
  may take what a short value leaves (WEATHER STATION in a half row). Ran locally: host tests, the
  debug and release `idf.py build`. Remains: the hand check (1) to (6).
  Hand results (owner, 2026-12-13 evening, debug `0.42.12+80a3037`, on battery, mode on): (3)
  Sessions showed WAITING FOR AHERALD with the mode's line and the status bar `WEATHER HH:MM`. Then
  left on Weather for a run of a few hours (HUD-089's sleep): (1), (2), (5) pending its end.
  Run on Weather (owner, 2026-12-13, 18:51 to 21:22 UTC, read from `--hud-diag` after the cable):
  (1) `LAST 2H31M -25MAH -10MA`, 99 % from start to end, so about 0.13 % an hour at the HUD-043
  baseline's ratio (77 gauge mAh for 1 %), against `-73MA` for HUD-043's light sleep and `-12MA`
  for HUD-044's deep sleep; a night's run is still open (HUD-089 (4)). (2) a full refresh, which a
  timer wake makes only after a new forecast, at 19:47 and 20:48: the forecast moved on hourly;
  the status bar's time itself not seen. (5) after the cable at 21:22 the link was USB 5.4 s after
  the wake and aHerald's data drawn at 6.4 s. (4) and (6) not checked.

- [ ] **HUD-088 — The weather station takes the time from Open-Meteo's reply.**
  Decided by the owner on 2026-12-13: without aHerald the clock runs on the RTC alone and the UTC
  offset (summer time) never changes. While the weather station is active, the forecast's reply
  sets the clock from its HTTP `Date` header and the offset from its `utc_offset_seconds`, by the
  same rule as aHerald's time (`hud::clock_sync`: only when off by more than two seconds). No new
  request: the same reply as the forecast; `docs/privacy.md` says what is used of it.
  - Depends on HUD-087.
  Acceptance: host tests for parsing the `Date` header and the offset and for the sync rule;
  `idf.py build`. Hand check: with the RTC set a minute wrong, the next forecast in the mode puts
  the status bar's and Clock's time right.
  Done on `feature/HUD-088-time-from-open-meteo` (2026-12-13): `hud::parse_http_date()` (IMF-fixdate
  only), `Weather::utc_offset` from `utc_offset_seconds` (left out when absurd); the weather link
  reads `Date` through `HTTP_EVENT_ON_HEADER` (esp_http_client keeps no response headers); the
  display loop sets the clock, the RTC and the offset by `hud::clock_sync`, shared with aHerald's
  time, from each forecast while the mode is active, the Date's age counted from the reply's
  arrival. The sync rule itself is HUD-013's, already tested. Ran locally: host tests, the debug and
  release `idf.py build`. Remains: the hand check.

- [ ] **HUD-089 — The weather station sleeps deeply on the Weather page.**
  Decided by the owner on 2026-12-13: while the weather station is active and the Weather page
  shows, the device sleeps deeply between forecasts and a timer wakes it for the next one (an
  exception to HUD-044's "no timer", for this mode only); the status bar shows `WEATHER HH:MM`.
  UP, DOWN, OK and the cable wake it as in HUD-044. On any other page the mode uses light sleep
  (HUD-087). Waking is a restart with a full redraw, so the page and the forecast are kept (RTC
  memory or NVS) and the device sleeps again after the fetch without showing anything else.
  - Depends on HUD-087 and HUD-088.
  Acceptance: host tests for when to sleep and how long; `idf.py build`. Hand check on battery:
  (1) on Weather with the mode on it sleeps after the fetch and wakes on the hour, the forecast's
  time moving on; (2) a button wakes it and leaves the page usable; (3) the cable wakes it and USB
  data shows; (4) a night's run compared by the charge's percent an hour with HUD-087's run.
  Done on `feature/HUD-089-station-deep-sleep` (2026-12-13): `hud::station_sleep_due()` (the mode,
  Weather, nothing over it, nothing to fetch, a quiet minute) and `hud::station_sleep_ms()` (until
  the next forecast, 1 to 60 minutes); `WeatherPoll::due_in()` and its failures in a row, kept in
  the resume word's low four bits; `app::deep_sleep_start()` takes a timer, armed only when a
  forecast can be fetched (a city and a network saved). The forecast's reply, its air quality and
  its UTC time are kept through the sleep in RTC fast memory (`hud::encode_kept_forecast`, CRC
  checked; the slow memory is 97 % used by the logs), so any wake shows it at once. A timer wake is
  not input and draws nothing until a new forecast comes, so the panel keeps its picture; a failed
  fetch sleeps again with it, its retry following the kept failures. Ran locally: host tests, the
  debug and release `idf.py build` (RTC fast memory 4280 of 8192 bytes). Remains: the hand check
  (1) to (4), that RTC fast memory keeps the forecast through the sleep on the Sticky, and whether
  the wake's full refresh flashes too much once an hour.
  Hand results (same run as HUD-087's, 2026-12-13, debug `0.42.12+80a3037`): (1) passed with a
  flaw: sleeps of 22, 30, 1, 59, 1, 59 minutes; a forecast and a full refresh at 19:47 and 20:48,
  none at the timer wakes in between (the held draw works). Each hourly wake came a few seconds
  early (the slow clock's drift), found the forecast not yet due and slept one more minute: two
  boots an hour instead of one (HUD-090). The wake at 19:16 drew nothing and slept 30 minutes, so
  its fetch failed, probably the join at -77 dBm; the debug log does not survive the deep sleep, so
  the cause is not known (HUD-090). (2) OK woke it at 21:11 (`start: deep_sleep ok`), awake a
  minute, then 36 minutes to the scheduled forecast; what the page showed is not reported. (3)
  passed: `start: deep_sleep cable`, USB data at 6.4 s. (4) open: a night's run. The forecast kept
  in RTC fast memory is shown only indirectly (no blank page reported); the hourly full refresh's
  flashing not reported.
  Night's run (owner, 2026-12-13 21:36 to 2026-12-14 07:38 UTC, debug `0.42.12+baab1b3` with
  HUD-090, on Weather, untouched): `LAST 10H03M -61MAH -6MA`, 99 to 98 %, ten hourly timer wakes,
  each with a forecast, about 5.5 gauge mAh an hour; against `-73MA` for HUD-043's light sleep some
  12 times less, about 0.08 % an hour at the baseline's ratio (77 gauge mAh for 1 %), over 50 days
  from full. (1) and (4) passed; (2) the OK wake showed the kept forecast at once and fetched a new
  one (HUD-090), which also shows RTC fast memory keeps it. Remains: whether the hourly full
  refresh flashes too much (owner).

- [ ] **HUD-092 — The weather station fetches after a join by hand, and joins at home after a wake.**
  Reported by the owner on 2026-12-23: used on the cable at work with no known network, put to sleep,
  brought home and woken, the device did not get onto the home network; joining it on the Wi-Fi
  screen said JOINED, but no Wi-Fi icon came and the forecast stayed old.
  Found in the code: (a) a join by hand did not ask for the forecast, so with the next try put off by
  the failures (15 to 60 minutes) the radio stopped as the Wi-Fi screen closed; (b) the status bar's
  icon means aHerald's data, which the mode never asks for, so it reads NO LINK in the mode even
  while the network is joined. (c), from the problem and power logs read on 2026-12-23
  (`0.42.12+baab1b3`): the device never slept deeply before 23:06 on 2026-12-22 (one run since about
  10:16), so it was woken from light sleep, where a touch asked for nothing (HUD-090 covers only the
  deep sleep's wake); joins had failed at 19:57, 20:58 and 22:00, each putting the next try an hour
  off. From 23:34 the hourly timer wakes fetched without a failure.
  - (a) A join that took, in the mode, asks for the forecast at once and forgets the failures; the
    radio rests again after it, so the mode's saving stays.
  - (b) In the mode nothing stands in place of NO LINK, or NO WI-FI once the last try found no network
    (decided by the owner on 2026-12-23); the Settings tile on Home the same. A failed timer wake still
    draws nothing (HUD-089), so there the forecast's time tells its age.
  - (c) In the mode, the first button or touch after a quiet minute asks for the forecast at once when
    the last try failed: one try of at most 90 s for each time someone picks the device up.
  - Depends on HUD-087 and HUD-090.
  Acceptance: host tests (red, then green) for (a) and (c); `idf.py build`. Hand check on battery, mode on:
  leave the device without a known network until a try fails, bring the network back, join on the
  Wi-Fi screen, close it: the forecast's time in the status bar moves on within a minute; then the
  device sleeps on Weather as before. The same on Home without the Wi-Fi screen: a touch after a quiet
  minute moves the forecast on.
  Done on `feature/HUD-090-station-wake-fetch` (2026-12-23): `hud::station_joined()`,
  called when the Wi-Fi screen's join answers, and `hud::station_input()`, called with each button or
  touch. Ran locally: host tests (338, 0 failed) and the debug `idf.py build`; (b) is
  `hud::no_link_label()`. Remains: the hand check.
