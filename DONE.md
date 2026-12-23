# aHerald HUD — finished tasks

Tasks move here from `TODO.md` once every acceptance criterion passed, with the commands, results
and versions. Earlier firmware work is recorded in aHerald's `DONE.md` under its `AH-NNN` IDs.

## Releases

- **0.42.12 — 2026-12-09.** From pull request #75 (merge commit `b93e3b9`), tag `v0.42.12`,
  published by the owner's go-ahead on 2026-12-09. Needs aHerald 0.30.5 for the diagnostics, as
  0.37.9 did. Contains 5 features (HUD-064, HUD-065, HUD-070, HUD-071, HUD-072) and 3 fixes
  (HUD-066, HUD-069, HUD-073 with HUD-074) since 0.37.9. The `Release` workflow on `b93e3b9` passed
  and drafted `aherald-hud-v0.42.12.bin` (1 453 328 bytes, `sha256sum -c` OK). NVS saved to
  `sticky-nvs-20261209.bin` first, then the image flashed by hand on the Sticky (Linux, USB, aHerald
  resident): `0.42.12+b93e3b9` booted, data over USB, buttons and touch answered (owner), the token,
  both saved networks and the city kept, and the page kept from before the update came back
  (HUD-072).

- **0.37.9 — 2026-12-08.** From pull request #59 (merge commit `5372f23`), tag `v0.37.9`, published
  by the owner's go-ahead on 2026-12-08 together with aHerald 0.30.5. Needs aHerald 0.30.5 for the
  diagnostics, the debug log and `--hud-show usage`. Contains 2 features (HUD-059, HUD-062) and 1
  fix (HUD-060) since 0.35.8. The `Release` workflow on `5372f23` passed and drafted
  `aherald-hud-v0.37.9.bin` (1 450 656 bytes, `sha256sum -c` OK). Flashed by hand on the Sticky
  (2026-12-08, Linux, USB, on the cable): NVS saved first to `sticky-nvs-20261208.bin`, the `.bin`
  written at 0x0 with its hash verified; `--hud-diag` reports `0.37.9+5372f23`, start `power_on`;
  Home shows USAGE and data over USB; Settings keep the city (LODZ) and the sounds; `--hud-networks`
  lists both saved networks with their URLs. `--hud-log` answers that the firmware is too old, as a
  release build leaves the debug log out (see HUD-063).

- **0.35.8 — 2026-12-07.** From pull request #56 (merge commit `ef84a2c`), tag `v0.35.8`, published
  by the owner's go-ahead on 2026-12-07. Needs aHerald 0.21.0, and 0.27.3 for the screenshot and the
  show request. Contains 15 features (HUD-039, 040, 042 to 049, 051, 052, 054, 056, 057) and 6 fixes
  (HUD-028, 041, 050, 053, 055, 058) since 0.20.2. A first tag pushed on the wrong commit
  (`6d7d3d4`, still 0.20.2) was deleted at once and its `Release` run cancelled before it drafted
  anything. The `Release` workflow on `ef84a2c` passed and drafted `aherald-hud-v0.35.8.bin`
  (1435264 bytes; SHA-256 `36fb369f548c21cd…`); downloaded from the draft it passed `sha256sum -c`.
  **Checked by hand on hardware** (Sticky on USB, external power, Linux, aHerald 0.28.5): NVS saved
  to `sticky-nvs-20261207-pre0.35.8.bin`, the `.bin` written at 0x0, NVS read again the same byte
  for byte; About shows `0.35.8+ef84a2c`, data over USB, the saved networks and the forecast came
  back; buttons and touch checked by the owner.
- **0.20.2 — 2026-12-04.** From pull request #26 (merge commit `62564c1`), tag `v0.20.2`, published
  by the owner's go-ahead on 2026-12-04. Needs aHerald 0.21.0, and 0.27.3 for the screenshot, the
  show request, dismissed waits and the networks' list and forget. Contains HUD-017 to HUD-038 (18
  features since 0.2.0 and the fixes HUD-029 and HUD-038). The `Release` workflow passed and drafted
  `aherald-hud-v0.20.2.hex` (3690644 bytes; SHA-256 `3cf821c10579dc57…`); downloaded from the draft
  it passed `sha256sum -c`. **Checked by hand on hardware** (Sticky on USB, external power): NVS
  saved to a file, the `.hex` written at 0x0, NVS read again the same byte for byte; About shows
  `0.20.2+62564c1`, data over USB and the forecast arrive. Buttons and touch were checked by the
  owner on the same code as 0.20.1 the same day.
- **0.20.1 — 2026-12-04, not published.** Tagged from pull request #24; its draft `.bin` erased NVS
  when written at 0x0 (HUD-038), so the owner chose 0.20.2 and the draft was deleted.
- **0.2.0 — 2026-12-03.** From pull request #17 (merge commit `d055947`), tag `v0.2.0`, published by
  the owner's go-ahead on 2026-12-03. Needs aHerald 0.21.0 (session `name` and `folder`). The
  `Release` workflow passed and drafted `aherald-hud-v0.2.0.bin` (1318176 bytes) with its `.sha256`
  (SHA-256 `440310e36cd9546c…`); downloaded from the draft it passed `sha256sum -c`. The owner flashed
  the draft's image on the Sticky from another computer and checked it before publishing. Contains
  HUD-011 (closed), HUD-015 and HUD-016 (hand checks open in `TODO.md`).
- **0.1.0 — 2026-12-03.** The first release, from pull request #9 (merge commit `6f11b43`), tag
  `v0.1.0`, published by the owner. Needs aHerald 0.20.0. The `Release` workflow passed its tag
  checks, the host tests and the build in `espressif/idf:v5.4.2`, and drafted the release with
  `aherald-hud-v0.1.0.bin` (1259552 bytes, merged at offset 0) and its `.sha256`. The image is
  byte-identical to a local build of the same commit (SHA-256 `d1270b2f4177be68…`), so the
  reproducible build holds. Downloaded from the draft, it passed `sha256sum -c` and was flashed with
  `esptool.py write_flash 0x0` on the owner's Sticky (hash verified). It booted as 0.1.0, found
  the SSD1677 panel and the GT911 at 0x14, and sent its hello over USB. Wi-Fi is still unchecked
  on hardware (HUD-001, HUD-002).

## 2026-12-23 — branch `feature/HUD-090-station-wake-fetch`

- **HUD-084 — Read the next real panic's core dump (left from HUD-082).** The dump of a `CacheError`
  in `main` on `0.42.12+baab1b3` read with `esptool.py read_flash 0x810000 0x40000` and
  `esp-coredump info_corefile` (macOS, 2026-12-23), after saving the diagnostics and the debug log.
  Task, cause and backtrace are recorded under HUD-091, which stays open for the causes.

## 2026-12-14 — branch `feature/HUD-090-station-wake-fetch`

- **HUD-090 — The weather station's timer wake fetches at once and leaves a trace.**
  Found in HUD-089's first run (2026-12-13): the deep sleep's timer wakes a few seconds early (the
  RTC slow clock drifts), the forecast restored from RTC memory is then due in seconds, and the
  device sleeps one more minute (`station_sleep_ms` clamps to a minute), so each hour costs two
  boots. After a failed fetch the restored due time is counted from the last good forecast, not
  from the failure's retry. And a fetch that fails in the mode leaves nothing that survives the
  sleep: the debug log lives in PSRAM.
  - A timer wake in the mode means the forecast is due: it is fetched at once, whatever the
    restored schedule says. The decision lives in `main/core/` with a host test.
  - Asked by the owner on 2026-12-13: a wake by UP, DOWN or OK means someone wants fresh data, so
    it fetches the forecast (and with it the time, HUD-088) at once too; the next comes an hour
    after it, as usual.
  - A forecast's failure while the mode is active goes to the problem log (RTC) with its stage
    (join, connect, HTTP status, parse), no city or network names.
  - Depends on HUD-089.
  Acceptance: host tests (red, then green) for the timer's and a button's wake; `idf.py build`.
  Hand check: a run of two hours on Weather shows one `start: deep_sleep timer` per forecast in
  `--hud-diag`, and any failed fetch's stage; OK after a sleep redraws the page with a new
  forecast's time within a minute.
  Done on `feature/HUD-090-station-wake-fetch` (2026-12-13): `hud::station_wake_of()` reads the
  wake's source, `hud::station_wake()` asks the forecast at once after a timer's or a button's
  wake in the mode (`WeatherPoll::ask_now()`, the failures' retry kept); a failed forecast in the
  mode and a join given up after 90 s go to the problem log as `weather station: <problem>` (the
  screen's short reason, no names), so `--hud-diag` shows them after the sleep. The line is glue,
  without a test of its own. Ran locally: host tests (333, 0 failed), the debug and release
  `idf.py build`.
  Hand results (owner, 2026-12-13 late evening, debug `0.42.12+baab1b3`, on battery, mode on,
  Weather): OK after the deep sleep redrew the page with a new forecast's time: passed. Then left
  for the night, 21:36 to 07:38 UTC, read by `--hud-diag` after the cable: ten sleeps of 59 minutes,
  each ended by one `start: deep_sleep timer`, each wake fetching a forecast (one full refresh per
  wake), no wake of one minute; the timer fired 5 to 10 s earlier each hour (the slow clock's
  drift), which no longer matters. No forecast failed, so the `weather station: …` line was not
  seen on the Sticky. Passed.

## 2026-12-13 — pull requests #80, #81

- **HUD-082 — A core dump in flash for a panic in a debug build.**
  Found on 2026-12-13 (firmware `0.42.12+0c2ca66`, debug build): two restarts as `start: panic`,
  one at 09:46 the moment the cable came after a wake from deep sleep on battery (`event: cable`,
  then the restart), one at 13:26 on a touch soon after `link: usb`. The logs kept say nothing
  about the cause: `CONFIG_ESP_COREDUMP_ENABLE_TO_FLASH` is not set and the UART was not logged.
  HUD-066's "a day with no `start: panic`" is therefore not met.
  - A debug build writes a core dump to a flash partition on a panic; the next start logs that one
    is kept (and its task and PC, if cheap) in the debug log. An official release follows HUD-075's
    rule for diagnostic switches unless the owner decides otherwise.
  - Open questions to settle before implementing: the partition's size and place in
    `partitions.csv` (after `phy_init`, never over NVS at 0x800000; HUD-039), and how the dump is
    read: `esptool.py read_flash` plus `idf.py coredump-info` by hand, or through aHerald over USB
    (an `AH-NNN` and a protocol change in aHerald first).
  - Depends on nothing; feeds HUD-066 and HUD-083.
  Acceptance: `idf.py build`; host tests only for logic that lands in `main/core/`. Hand check on
  the Sticky (debug build): a panic provoked on purpose (a debug-only trigger, removed or kept off
  afterwards) leaves a dump whose backtrace names the trigger; an app-only flash keeps NVS; the
  next real `start: panic` is read back and its cause recorded under HUD-066.
  Chosen on 2026-12-13 when implementing, for the owner to confirm: a 128 KB `coredump` partition
  at 0x810000, after `phy_init`; the dump is read by hand with `idf.py -p PORT coredump-info` and the
  crashed image's ELF, no aHerald change. A debug build gets it from `sdkconfig.debug.defaults`,
  which the top-level `CMakeLists.txt` adds unless `-DAHUD_DEBUG_LOG=OFF`, so the release has none.
  Done on `fix/HUD-082-083-panic-dump-and-sensor-bus`: the partition, the option, the start's
  `core dump: <task> pc <PC> cause <N>` problem and `bt ...` events after a panic or watchdog
  restart, `-DAHUD_PANIC_TEST=ON` (a store through null a minute after boot); README. Ran locally:
  host tests, a fresh debug build (option on), the release variant (option off), the panic-test
  build. Remains: the hand check (the Sticky still has the old table: `idf.py partition-table-flash`
  first, after saving NVS).
  Confirmed by the owner on 2026-12-13, with one change: 256 KB at 0x810000 (0x810000-0x850000),
  NVS and `phy_init` stay where HUD-039 put them, the rest of the 32 MB stays free. Not chosen: the
  dump at the end of flash (above 16 MB, which this DIO flash reaches only on chips ESP-IDF lists for
  32-bit addressing), and NVS and `phy_init` back at 0x9000 (the release image written at 0x0
  covers that range; an app partition cannot start below 0x10000, which must be 64K aligned).
  Checked by hand on hardware (2026-12-13, Sticky on USB, external power, macOS, aHerald
  0.28.5+6af804a): NVS saved, `partition-table-flash` and `app-flash` of the debug build
  `0.42.12+cc99723` (fresh `build-debug/sdkconfig`, dump option on); NVS read back the same byte for
  byte; `coredump-info` finds the partition at 0x810000, 256K, empty; after boot the networks, the
  forecast, the battery and the clock are back. The flash is a Winbond W25Q256 (`flash_id`: ef
  4019). Remains: the panic-test check above.
  Checked by hand on hardware (2026-12-13, Sticky on USB, external power, macOS, aHerald
  0.28.5+6af804a): the panic-test build `0.42.12+d02b412` (`-B build-panic -DAHUD_PANIC_TEST=ON`,
  fresh sdkconfig) written with `app-flash` (a first try lost the hash check's answer over USB and
  was repeated); a minute after boot it panicked, and the next start logged `start: panic`,
  `problem: core dump: esp_timer pc 420e0377 cause 29` and `bt 420e0377 42048496 420484e5
  4038272d`; `idf.py -B build-panic coredump-info` named task `esp_timer`, `StoreProhibitedCause`,
  frame #0 at `app/core_dump.cpp:65`, the trigger. The normal debug build `0.42.12+d02b412` went
  back with `app-flash`: up for 90 s with no panic, the Wi-Fi network and the forecast kept.
  Left: the next real panic (HUD-084), the problem line's cause cut off (HUD-085).

- **HUD-085 — The core dump's problem line loses its cause.** Depends on nothing.
  Seen on 2026-12-13 (`0.42.12+d02b412`, panic-test build): the debug log kept `problem: core dump:
  esp_timer pc 420e0377 cause 29`, but the problem log in `--hud-diag` kept only `core dump:
  esp_timer pc 420e0377 cause`, the number cut off by the problem record's length; a longer task
  name would cut the PC too. Acceptance: a host test that the line, with the longest task name
  FreeRTOS allows, fits a problem record whole (shorter wording or a shorter field order), and the
  problem log shows the cause after a panic-test run on the Sticky.
  Done: `d33933c` (red, `a_core_dump_line_keeps_its_cause_and_pc_in_the_problem_log` failed on the
  missing cause), `d5d4c50` (green): `hud::core_dump_line()` in `main/core/diag.cpp` writes
  `dump: cause N pc PC task` and cuts the task's name, never the cause or the PC, to a problem
  record; README follows. Ran locally: host tests (313, 0 failed), the debug, panic-test and release
  (`-DAHUD_DEBUG_LOG=OFF`, no dump option) builds. Checked by hand on hardware (2026-12-13, Sticky
  on USB, external power, macOS, aHerald 0.28.5+6af804a): the panic-test build `0.42.12+d5d4c50`
  panicked a minute after boot and `--hud-diag`'s problem log kept `dump: cause 29 pc 420e03bb
  esp_timer`; the normal debug build `0.42.12+d5d4c50` went back with `app-flash`, up 90 s with no
  panic, the Wi-Fi network and the forecast kept.

## 2026-12-10 — branch `feature/HUD-080-agents-choice`

- **HUD-080 — Choose the agents shown: an AGENTS screen over Settings.** `80473fe` (red),
  `66aca28` (green): `hud::AgentChoice` (`agents.cpp`): the harnesses' and usage agents' masks,
  usage agents learnt from snapshots (Claude and Codex, then up to six in all), at most two on in a
  group, a third refused with a warning; NVS `ahud_prefs/agents` as `<events>|<usage>|<learnt>`.
  AGENTS is Settings' first item (seven rows, nine items); its screen draws EVENTS and USAGE side by
  side in landscape and stacked in portrait, BACK below. Host tests
  `the_agent_choice_starts_as_before_and_keeps_two_at_most`, `the_usage_list_learns_new_agents`,
  `the_agent_choice_is_kept`, `the_agents_screen_lists_both_groups_and_back`,
  `agents_on_settings_opens_the_screen_and_back_returns`, `the_agents_screen_takes_taps_where_drawn`,
  `the_agents_screen_draws_and_warns`.
- **HUD-081 — The pages show the agents chosen.** `a3107ba` (red), `0c2ca66` (green):
  `hud::agent_slots` pairs the chosen in list order, `hud::shown_snapshot` filters sessions and
  orders usage; the Dashboard draws a block per slot (one takes both blocks' room, "CLAUDE USAGE"
  over another agent's bars), Agent, Usage and Home's Agent and Usage hints follow; Sessions lists
  every session and a wait of any harness still takes the screen over (the owner, 2026-12-10). Host
  tests `the_agent_blocks_pair_the_chosen_in_order`, `the_pages_show_only_the_chosen`,
  `one_agent_block_takes_both_blocks_room`, `the_pages_draw_the_chosen_agents`.
- Ran locally (Linux): `make -C test/host test` 310 tests, 0 failed; `idf.py -DAHUD_DEBUG_LOG=ON
  build` (app 1 415 248 bytes).
- Checked by hand on the Sticky, 2026-12-10 (Linux, aHerald 0.30.5 resident, USB; debug build
  app-flashed, settings kept): Settings shot over USB in both orientations with AGENTS first; the
  owner used the AGENTS screen in both orientations, the warning on a third, another harness with
  Claude's usage on the Dashboard and Agent, and after a reset the same screen came back with the
  choice kept.

## 2026-12-10 — branch `feature/HUD-077-weather-details`

- **HUD-077 — The Weather page's now view in detail, with symbols.** `68b3e65` (red), `bf6a873`
  (green); grouped rows `6e856cc` (red), `b244337` (green), asked by the owner after the portrait
  page. The request asks for the pressure, visibility, apparent high, sunrise, sunset, day length,
  UV index and precipitation; the now view writes the city with the word and today's
  precipitation, the symbol and temperature, the range with what the day feels like and the wind,
  the pressure and visibility, the UV index and air quality, the sun's times ("7:53") and the room,
  each part after one of eleven new drawn symbols (`text.h`). `hud::break_line` breaks a line
  between groups, then parts; `hud::weather_block_lines` gives the Dashboard fewer parts. Host
  tests `the_full_forecast_reply_is_read_field_by_field`,
  `precipitation_says_its_kind_sum_and_chance`, `a_line_breaks_between_its_parts`,
  `a_line_breaks_between_its_groups_first`, `the_dashboard_weather_block_keeps_fewer_parts`,
  `the_weather_symbols_draw_inside_their_cells_and_differ`, `the_weather_page_says_what_it_knows`.
- **HUD-078 — Seven days in the forecast view, with their precipitation.** `7b2df12` (red),
  `2df0241` (green): a table per day (name, symbol, word, high/low, precipitation);
  `hud::forecast_fit` leaves the words out before going below scale 3, so this week both
  orientations show no words (landscape needed 44 characters, 42 fit). Host tests
  `the_forecast_table_has_a_row_per_day`, `the_forecast_table_leaves_the_words_out_before_shrinking`.
- **HUD-079 — The air quality for today.** `b7cc5a1` (red), `5b76748` (green), contract `6870803`:
  after each forecast the device asks `air-quality-api.open-meteo.com` for the current European AQI;
  a failure leaves the number out and logs why. `docs/privacy.md` and the read-only contract in
  `AGENTS.md` list it (the owner, 2026-12-10). Host tests `the_air_quality_is_asked_for_and_read`,
  `the_air_quality_shows_with_today`.
- Ran locally (Linux): `make -C test/host test` 299 tests, 0 failed; `idf.py build` (debug, app
  1 400 496 bytes).
- Checked by hand on the Sticky, 2026-12-10 (Linux, aHerald 0.30.5 resident, USB, on the cable,
  Wi-Fi provisioned, city Lodz; app-flashed, settings kept. Correction, 2026-12-10: the build
  directory's cache still held `AHUD_DEBUG_LOG=OFF`, so these images had no debug log, against
  HUD-075; found during HUD-080 and rebuilt with `-DAHUD_DEBUG_LOG=ON` from then on): screenshots over USB of the
  now and forecast views in both orientations and the Dashboard drew every part with live data; the
  owner saw the landscape pages on the panel and asked for the portrait rows; on the final build
  the owner saw the portrait pages on the panel too, in order. Its portrait shot shows (pressure and visibility, UV and AQI, sunrise, sunset and 7:53 on
  one row each). The AQI on the device, 28, matched Open-Meteo's for Lodz at 12:46 CET.

## 2026-12-10 — pull request #77 (`chore/debug-log-by-default`)

- **HUD-076 — The DEBUG switches marked in the status bar.** `61cc378` (red), `020f253` (green):
  `hud::switch_marks()`; a debug build draws six 12 px squares on a 16 px pitch before the battery,
  in the DEBUG screen's order, filled while on, an empty frame while off, WI-FI SAVE half filled at
  MIN; the time centred in the room left; a release build draws none. 8 px squares, as first
  offered, were dropped: in the rendered pages a half mark could not be told from an empty one.
  Host tests `the_debug_switches_have_a_mark_each`,
  `a_debug_build_marks_its_switches_in_the_status_bar` (pages `status-switches-*.pgm`).
- Ran locally (macOS): `make -C test/host test` 289 tests, 0 failed; `idf.py build` with the
  default (debug) and with `-DAHUD_DEBUG_LOG=OFF`.
- Checked by hand on the Sticky, 2026-12-10, debug build `0.42.12+020f253` app-flashed (macOS,
  USB, aHerald 0.30.5 resident; settings kept): the USB screenshot in landscape showed six filled
  squares between the time and the battery; the owner saw them placed right in every orientation
  and each switch, Wi-Fi included, changed its square as expected.

## 2026-12-09 — pull requests #70, #73, #74

- **HUD-072 — The page shown comes back after a restart.** PR #71 (`d65c9fa`): the page in NVS by
  `hud::page_code` once it stayed 10 s and before sleep or POWER OFF; a start opens the deep sleep
  page, else the kept page, else Home. Host tests `a_kept_page_comes_back_from_its_code`,
  `the_page_is_written_once_it_stayed`. Checked by hand on 2026-12-09: RST on Clock
  (`0.37.9+5c3c105`), the update to 0.42.12 on the quota page, and POWER OFF and on (owner): each
  came back on its page, upright at once.
- **HUD-073 — Say hello again on a heartbeat without data.** PR #70 (`d8a4589`): `hud::hello_due`,
  `Links::usb_data`; a pulled cable forgets that the data came over USB. Its rule was replaced by
  HUD-074's in the same release.
- **HUD-074 — Say hello every second on the cable until the data comes over it; the orientation
  always live.** PR #73 (`930501f`, `7c20860`): the hello every second on external power while the
  data did not come over USB (aHerald AH-372, proprock/aHerald#234 and #235); the deep sleep resume
  word keeps the page only. PR #74 (`5c3c105`): the first frame waits up to 500 ms for the
  accelerometer.
- Ran locally: `make -C test/host test` 287 tests, 0 failed; `idf.py build` with and without
  `AHUD_DEBUG_LOG`. CI passed on each pull request.
- Checked by hand on the Sticky, 2026-12-09, debug build `0.37.9+5c3c105`, aHerald resident on USB
  (Linux): upright on Clock, RST: Clock upright at once, no landscape frame. A wake by the cable
  from deep sleep: the hello every second, the data as soon as aHerald opened the port (`link: usb`
  at 22.6 s, the frame with it at 24.3 s). aHerald opened the port only 22 s after the cable came, as it does
  not retry a missing port on a timer: aHerald's AH-373.

## 2026-12-09 — pull requests #67, #68, #69, #72

- **HUD-069 — The USB icon goes when the cable is pulled.** PR #67 (`7a5b127`): `Links::cable_out`,
  called by the display loop when it sees the cable go; `NO LINK` at once, Wi-Fi after its first
  poll, the data ages to `STALE` as before. Test `a_pulled_cable_ends_usb_at_once`.
- **HUD-070 — Settings' bottom buttons take taps within their borders.** PR #68 (`6f14c28`):
  HUD-049's wider zones changed by the owner; the tests check a pixel outside each border.
- **HUD-071 — The main task's stack on About's SYSTEM view and in the diagnostics.** PR #69
  (`ef52653`): `STACK 4.2K OF 16K` after PSRAM, every build; PR #72: `stack_used` and `stack_size`
  in the diagnostics' `system` section (aHerald AH-371, PR proprock/aHerald#233).
- Ran locally: `make -C test/host test` 0 failed at each step; `idf.py build` with and without
  `AHUD_DEBUG_LOG`. CI passed on each pull request.
- Checked by hand on the Sticky, 2026-12-09, debug builds `0.37.9+ef52653` and `0.37.9+0ed4a97`, aHerald
  resident on USB: the cable pulled gives `NO LINK` at once; Settings' buttons answer inside their
  borders only; SYSTEM shows `STACK`; `aherald --hud-diag` wrote `"stack_used": 3056,
  "stack_size": 16384`.

## 2026-12-09 — branch `feature/HUD-068-display-loop`

- **HUD-068 — The display loop in stages; its decisions in core.** Agreed with the owner on
  2026-12-09 after HUD-066 (choices S1, F1, L1–L5).
  - Step 1 (`9f5030f`, no behaviour change): `app::DisplayLoop` in `main/app/display_loop.{h,cpp}`,
    the loop state as members of one function-local static (in `.bss`), the stages as methods
    in the old order (draw, sleep or off, power and pace, wait, the event, after the event);
    `main/main.cpp` is the boot, 103 lines.
  - Step 2, red/green pairs: the redraw cause and the room's change (`hud::redraw_cause`,
    `indoor_changed`, `7b563b0`); the loop's wait (`hud::loop_wait_ms`, `f16c059`); the clock sync
    (`hud::clock_sync`, `a6f5f28`); the city picker's and the forecast's state changes
    (`hud::on_search`, `choose_city`, `clear_city`, `on_search_reply`, `on_forecast`, `b50df65`).
    Eight new tests.
  - Ran locally: `make -C test/host test` 281 tests, 9905 checks, 0 failed; `idf.py build` for
    release, `AHUD_DEBUG_LOG`, `AHUD_DEBUG_LOG`+`AHUD_IMU_TRACE`, `AHUD_MEASURE`,
    `AHUD_POWER_PROBE`, `AHUD_DEBUG_LOG`+`AHUD_RTC_PATTERN`; no new warnings.
  - Stack (`-fstack-usage`, firmware flags): `app_main` 4608 → 192 bytes; `after_event` 1712
    (about 1 KB of it the accelerometer's 64 samples, off the draw path), `on_event` 736,
    `draw_frame` 528 + 272 for the render lambda, `answer_diag` 496.
  - Checked by hand on the Sticky, 2026-12-09, debug build `0.37.9+b50df65`, aHerald resident on
    USB, battery and cable: the owner went through every page by buttons and gestures, DEBUG
    switches, Wi-Fi scan, Weather city search, choose and clear, cable in and out, SLEEP and a
    wake; all worked. `--hud-diag` (reset `deep_sleep`, wake by the cable, problems log without
    `panic` or `start: watchdog`), `--hud-log`, `--hud-screenshot`, `--hud-show dashboard` with a
    screenshot and `--hud-show home` answered. Stack peak after the Dashboard 4344 of 16384 bytes
    (HUD-066 saw 8336 with the old 4.6 KB `app_main` frame). Findings from the check are HUD-069
    to HUD-071.

## 2026-12-09 — branch `feature/HUD-067-parallel-host-build`

- [x] **HUD-067 — Build the host tests per file and in parallel.**
  Asked by the owner on 2026-12-09: `make -C test/host test` compiles every core source, the font
  and the 6600-line `test_main.cpp` in one `g++` call with ASan and UBSan, so any change rebuilds
  everything on one core. Measured on 2026-12-09 (12 cores, Linux): the compile took 263 s and up to
  1.2 GB, the run 3.2 s.
  - Compile each source to its own object with dependency files (`-MMD -MP`) and link them, so
    `make -j` builds in parallel and an edit rebuilds only what depends on it; same flags (ASan,
    UBSan, `-Werror`), same `make -C test/host test` entry point, CI unchanged or given `-j`.
    Splitting `test_main.cpp` by topic is a possible second step if it alone stays the bottleneck.
  - Depends on nothing.
  Acceptance: a clean build and run with `-j` and an incremental rebuild after touching one core
  file, both timed and recorded against the figures above; the same tests and checks pass; CI green.
  Done locally (2026-12-09, same machine): per-file objects with `-MMD -MP`, `-j` all cores by
  default (`make -jN` overrides), `-fno-var-tracking` for `test_main.cpp` alone (variable tracking
  took 29 s of its 65 s; ASan and UBSan reports keep files and lines). Clean build and run 61 s
  (was 266 s); a core `.cpp` touched 2.8 s; `test_main.cpp` or a core header touched 36 s; 273
  tests, 9861 checks, 0 failed. `test_main.cpp` alone now bounds the build. CI
  (`espressif/idf:v5.4.2`, PR #65): the host tests step 32 s against 95 s on the branch before
  (PR #64); firmware build and host tests passed.

## 2026-12-08 — branch `feature/HUD-059-diag`

- [x] **HUD-062 — The usage page is called usage over the protocol.**
  Asked by the owner on 2026-12-08 with the Home tile's rename to USAGE (`d5316b6`): aHerald's
  `--hud-show` names the page as the tile does. aHerald's AH-368 sends `usage` and drops `quota`; the
  firmware takes both and answers `usage` (`kPageNames` in `main/core/show.cpp`).
  Done: `the_usage_page_is_called_usage_and_quota_still_works` red (`test: … (HUD-062)`) then green;
  `make -C test/host test` 259 tests, 0 failed; `idf.py build` with and without `AHUD_DEBUG_LOG`
  (ran locally, Linux). Hand check (2026-12-08, firmware `0.35.8+bd4cd58` with `AHUD_DEBUG_LOG` and
  `AHUD_IMU_TRACE`, Linux, USB, on the cable): aHerald `0.28.5+6af804a` (before AH-368)
  `--hud-show quota` answered "the HUD shows usage, view 1"; aHerald built from AH-367 with AH-368
  merged `--hud-show usage --view 0 --hud-screenshot` answered "the HUD shows usage, view 0" and the
  screenshot showed the Usage page; it refuses `--hud-show quota`.

## 2026-12-07 — moved from `TODO.md` after the open branches merged (#53)

- [x] **HUD-039 — One full image at 0x0 and a partition table with NVS after the app.**
  Asked by the owner on 2026-12-04, after pocketplay's install (`pocketplay-full.bin` written at 0x0,
  saves kept): publish one `.bin` for `write_flash 0x0`, as the Sticky's other firmware does, with a
  partition table that puts NVS after the app so that the image never covers it. The move of the
  settings from the old NVS at 0x9000 is done by hand, not by the firmware (owner: no code for a
  one-time step): read the old range to a file with esptool, flash, write the file at the new NVS
  offset. Also document the way from another firmware: save what is needed, `erase_flash`, flash,
  write the saved settings back. Until then releases ship the `.hex` (HUD-038) and the settings are
  saved by hand before every flash (`RELEASE.md`). Acceptance: the new table builds and boots; the
  documented move keeps the networks, the token and the city on the Sticky; README, `RELEASE.md`
  and the release workflow follow; the size of the app partition does not shrink.
  Implemented on `feature/HUD-039-full-image` (2026-12-05): `partitions.csv` puts the app at
  0x10000 (8128K, up from 1.5 MB), NVS at 0x800000 (24K, as before) and phy_init after it;
  `sdkconfig.defaults` selects it; the release workflow merges one `.bin` from `flash_args`
  (locally 0x159940 bytes, far short of NVS); README's Install (update, move from 0x9000, another
  firmware) and Build, `RELEASE.md` and `CHANGELOG.md` follow. `idf.py build` ran locally with a
  fresh sdkconfig. Remains, on the Sticky: save NVS at 0x9000, write the merged image at 0x0 with
  the dump at 0x800000 in one `write_flash`, and find the networks, the token, the city and the
  page settings kept; then a second `write_flash 0x0` of the image keeps them too.
  Checked by hand on hardware (2026-12-05, Sticky on USB, external power, combined build
  `0.20.2+7e3aaab` with HUD-028, HUD-043 step 7, HUD-044, HUD-049, HUD-050): NVS read at 0x9000
  (24K), then one `write_flash 0x0 <merged .bin, 0x15b1a0 bytes> 0x800000 <dump>`, both hashes
  verified. After boot: About `APP 1.3M OF 7.9M`, `NVS 12% USED`; Settings kept (sounds, eco
  charge, the city, the Wi-Fi network); the forecast arrived over Wi-Fi; About's LINK reads
  `TOKEN: SET`; unplugged, the device polled aHerald over Wi-Fi with it and new sessions showed
  with little delay (owner). Left then: a second `write_flash 0x0` of an image keeps them.
  Second write at 0x0 (2026-12-07, release 0.35.8, Sticky on USB, external power, Linux): NVS
  read at 0x800000, `aherald-hud-v0.35.8.bin` written at 0x0, NVS read again the same byte for
  byte; the networks, the token, the city and the page settings kept. Merged in pull request #44
  (into `master` with #53, merge commit `1bbb374`); released in 0.35.8.

- [x] **HUD-028 — Long session labels wrap instead of being cut.**
  Seen by the owner on 2026-12-04 (Sessions page, portrait, screenshot kept by the owner): a row's
  second line, the name and the folder, was cut at the right edge ("aherald-hud session smoke test
  /"), with the folder lost. `fit_lines` in `main/core/draw.cpp` already shrinks and wraps text to a
  width (the Dashboard and the Agent page use it); the Sessions and Needs-you rows (`session_row`)
  do not. A row is to use the width it gets in either orientation, wrap a long label onto a further
  line or shrink it, and end a still too long one visibly (an ellipsis) rather than mid-word, with the
  rows' height following. Acceptance: host tests rendering a long name and folder in both
  orientations that assert the whole folder or an ellipsis is drawn within the row; `.pgm` pages
  inspected; `idf.py build` passes; on the Sticky the same session reads whole in both
  orientations. Related: aHerald's AH-354 (the same session listed twice).
  Simplified by the owner on 2026-12-05: at most two lines at the same size, the rest cut with
  `..`; no smaller font. Implemented on `fix/HUD-028-wrap-labels` (`name_and_folder` in
  `main/core/blocks.*`, used by `session_row`): host tests, `.pgm` pages
  (`sessions-long-label-*`), `idf.py build`. Needs you lays its name and folder out on its own
  lines since HUD-032 and is unchanged. Remains, on the Sticky: a long session name with its folder
  on Sessions in both orientations.
  Checked by hand on hardware (2026-12-05, combined build `0.20.2+7e3aaab`, on USB, synthetic
  snapshot `long-labels.json` from `scripts/hud-feed.py`): in portrait long names wrap onto the
  second line with the folder at its end, a long folder is cut with `..`, a name without spaces
  breaks after a `-`, a folder alone wraps at `/`; in landscape the same rows fit as designed.
  Merged in pull request #43 (into `master` with #53, merge commit `1bbb374`); released in 0.35.8.

- [x] **HUD-037 — The city picker on the Wi-Fi keyboard.**
  Asked by the owner on 2026-12-04: the city picker's alphabetical keys give way to the Wi-Fi
  password's keyboard (one layout, SEARCH for JOIN, 2 to 24 characters); CLEAR is a button of the
  screen at the right of the field on both screens, reached after the last key: on the picker it
  turns the weather off, on the password it empties the field. Then (owner, same day): BACK leaves
  the keyboard's bottom row for the screen, at the left of the field, CLEAR at its right, both as
  wide as their word; DEL
  becomes a backspace icon and SHIFT an arrow icon; the bottom row is SYM, SPACE, JOIN or SEARCH.
  Depends on HUD-035.
  Then BACK moved to the left of the field, CLEAR staying at its right (owner, same day: back is
  looked for at the left, and the two are harder to mix up).
  Implemented on `feature/HUD-034-known-networks` with host tests. Checked by the owner on the
  panel on 2026-12-04 (firmware ea086d8): the keyboard screens, icons and buttons are fine apart
  from BACK's place; BACK at the left of the field then checked on both screens (owner, 2026-12-04,
firmware c15d089).
  Released in 0.20.2.

- [x] **HUD-019 — Show a page and orientation on request over USB.**
  Driven by aHerald's AH-348 (asked by the owner on 2026-12-04: "expand api a bit to be able to
  switch pages + orientation, it makes life easier"), so that with HUD-018 any page can be looked at
  in either orientation without touching the device. Protocol: aHerald's `docs/hud-protocol.md`, "Show
  a page (USB only)"; fixtures in `test/fixtures/show/`.
  - The hello names `"show"` in `caps`. `{"show":{"id","page","view","orientation"}}` over USB goes
    through the event queue like a button: the page as if chosen with the buttons (a wait that covers
    the screen is acknowledged), the view kept within the page's views, `landscape` / `portrait` held
    until `auto` or a restart. Once the panel shows it the device answers `{"shown":{…}}`.
  - Nothing is written to NVS: a restart shows what the buttons last chose. Never over Wi-Fi.

  Acceptance: host tests read the request fixture, take only known values, keep the view within the
  page, hold the orientation until `auto`, move the page and acknowledge a wait, and write the answer
  fixture byte for byte; `idf.py build` passes.

  Hand check (still open): device on USB, aHerald from `feature/AH-348-hud-show`.
  `aherald --hud-show weather --view 1 --orientation portrait --hud-screenshot w.png` with the device
  standing in landscape: the panel turns to the Weather page's second view in portrait and the PNG
  matches it; turning the device changes nothing until `aherald --hud-show current --orientation
  auto`; after a restart the device follows the accelerometer and shows the view its buttons chose.
  Record the firmware commit, aHerald version, OS and times in `DONE.md`.
  Checked by hand on hardware (2026-12-07, Sticky on USB, external power, Linux, aHerald 0.28.5,
  firmware from `master` to 0.35.8): `aherald --hud-show` with pages `dashboard`, `about` and
  `current`, views 0 and 1 and `--orientation portrait|auto`, each answered with the page, view and
  orientation shown, the following `--hud-screenshot` showing them. Released in 0.20.2.

- [x] **HUD-050 — Taps land where the finger is.**
  Found on 2026-12-05 during HUD-049's hand check with a mark drawn where each tap landed: the
  GT911's point came about 13 px below the finger on the page, in landscape and in portrait alike
  (three taps aimed at MASCOTS' first letter, middle at y 80, landed at y 93), so taps at the bottom
  of a target missed it. `hud::classify` now takes a tap `kTapLift` (13 px) higher on the page, never
  above its top; swipes are unchanged.
  - First look with the lift (2026-12-05, owner, on the cable, debug marks): no misses; near the top
    a tap lands slightly high and near the bottom slightly low, which hints at a small vertical
    scale error rather than an offset. Kept as is by the owner's decision.
  - Depends on nothing.
  Acceptance: host test for the lift; `idf.py build`. Hand check on the Sticky: taps aimed at the
  middle of Settings' rows, SLEEP and POWER OFF and of Home's tiles hit them in landscape and in
  portrait, and taps at a target's top edge still hit it (the lift does not overshoot).
  Checked by hand on hardware (owner, 2026-12-06, combined build `0.20.2+2666403`): passed. Merged in pull request
  #42 (into `master` with #53, merge commit `1bbb374`); released in 0.35.8.

- [x] **HUD-051 — A show request opens About's debug screens.**
  Asked by the owner on 2026-12-05, so the debug screens (HUD-046) can be shot over USB:
  `aherald --hud-show about --view N` opens the screen OK steps to, 0 About, 1 SYSTEM, 2 LINK,
  3 PROBLEMS, 4 and up PROBLEMS' later screens counted round as DOWN does; the `shown` answer numbers
  them alike. The protocol's line is aHerald's AH-361. `Nav::show_view` and `Nav::own_view` in
  `main/core/nav.*`; other pages keep their views in Prefs as before.
  - Depends on HUD-046 (the debug pages) and HUD-019 (the show request).
  Acceptance: host test (views, answer, buttons after it, other pages untouched); `idf.py build`.
  Hand check on the Sticky: `--hud-show about --view 1`, `2`, `3`, `4` with `--hud-screenshot` show
  SYSTEM, LINK, PROBLEMS and its second screen, each answer saying that view; then OK on the device
  returns to About.
  Checked by hand on hardware (2026-12-05, combined build, on USB, aHerald 0.27.3): views 1 to 4
  showed SYSTEM, LINK & BATTERY, PROBLEMS and PROBLEMS again (one screen of problems, counted
  round), each answer `about, view N`. The owner then pressed OK on the device: it steps round the
  screens back to About as before; no problem seen. Merged in pull request #46 (into `master` with #53, merge commit `1bbb374`); released in 0.35.8. The view numbers changed with HUD-052.

- [x] **HUD-052 — About's SYSTEM and LINK & BATTERY become one page; PROBLEMS becomes LOG.**
  Asked by the owner on 2026-12-06: the two views were sparse. OK now steps About, SYSTEM, LOG.
  SYSTEM keeps large headings for its parts: SYSTEM, BATTERY, LINK; standing tall they follow each
  other, standing wide SYSTEM and BATTERY are on the left and LINK, the least important, on the
  right (owner, 2026-12-06), so the page takes one screen in both orientations. The lines are drawn at 3 only when the whole page fits one screen
  at 3, else at 2. UP and DOWN step round the screens of any debug page. Over USB, About's views
  are 0 About, 1 SYSTEM, 2 LOG, 3 and up LOG's later screens: the numbering of HUD-051 changes, and
  aHerald's protocol note (AH-361, PR #222) with it. Depends on HUD-051.
  Acceptance: host tests (the lines of both pages, one screen for SYSTEM in both orientations, the
  views over USB); `.pgm` pages looked at; `idf.py build`. Hand check: About, SYSTEM and LOG on the
  panel in both orientations, and `aherald --hud-show about --view 1|2`.
  Checked by hand on hardware (2026-12-06, combined build `0.20.2+2666403`, on USB): views 1 and 2
  shot over USB in both orientations showed SYSTEM and BATTERY left and LINK right standing wide,
  all three stacked standing tall, and LOG; the owner looked at About, SYSTEM and LOG on the panel
  and stepped the OK ring: passed. Merged in pull request #49 (into `master` with #53, merge commit `1bbb374`); released in 0.35.8.

- [x] **HUD-053 — The page turns while the device leans.**
  Found by the owner on 2026-12-06: turned upside down and leaning about 45 degrees in the other
  plane, the device kept its old orientation. Seeed's rule wanted 0.7 g on one in-plane axis;
  leaning 45 degrees leaves about 0.71 g in the plane and as much across it, so the reading counted
  as lying or unknown and the page stayed. `hud::gravity_of` now takes the side down from gravity
  in the panel's plane alone: at least 0.5 g there (leaning at most 60 degrees from upright) and
  0.2 g more on one side's axis than on the other's; closer to flat it is face up or down as before.
  - Depends on nothing.
  Acceptance: host test (leaning cases on all four sides, flat, halfway between two sides);
  `idf.py build`. Hand check on the Sticky: on each of the four sides, leaning back and forward
  about 45 degrees, the page turns; laid within about 30 degrees of flat it keeps its orientation;
  held near the diagonal between two sides it does not flicker.
  Hand results (owner, 2026-12-06, combined build `0.20.2+0b90418`, on battery): leaning, the page
  turns; laid near flat it keeps its orientation, and held near the diagonal it does not flicker.
  All three passed. Merged in pull request #50 (into `master` with #53, merge commit `1bbb374`);
  released in 0.35.8.

## 2026-12-07 — branch `fix/HUD-058-session-line-cut`

- [x] **HUD-058 — The Dashboard's agent line is cut, not shrunk below the small text size.**
  Found by the owner on 2026-12-07: in the Dashboard's second view a long session name shrank the
  line `CLAUDE <name> WORKS 2m` to scale 1, too small to read. Agreed the same day: text in the
  Dashboard's blocks is not drawn below scale 2, what does not fit is cut; the agent's line cuts the
  session name between the agent and its state (`join_cut`), so both stay whole. Commits: red
  `d0a668b`, green `fb18b68`.
  - `make -C test/host test`: 240 tests, 0 failed (ran locally); `idf.py build` (ran locally).
  - 2026-12-07 **checked by hand on hardware** by Claude, looked at by the owner (Sticky, firmware
    `fb18b68` with HUD-057 app-flashed, Linux, USB, external power, `scripts/hud-feed.py` with
    `long-labels.json`, read by USB screenshots): the second view in both orientations writes
    `CLAUDE aherald-hud se WAITS 56s` standing wide and `CLAUDE aherald-hud session s WAITS 56s`
    standing tall at the small size, and a long folder cut at the same size.

## 2026-12-07 — branch `feature/HUD-057-weather-block-size`

- [x] **HUD-057 — A larger weather symbol on the Dashboard.**
  Asked by the owner on 2026-12-07: the weather word stays (it carries intensity, freezing rain and
  hail that the symbol does not); the forecast's age (`UPDATED 3h26m AGO`) is written at the
  smallest text size on a short line, and the wind follows the day's range when both fit on one
  line, so in landscape the symbol and temperature reach their portrait size. The weather block test
  no longer pins five lines; it checks the invariants for four or five. Commit `11befbc` (an agreed
  design change, no red/green pair).
  - `make -C test/host test`: 238 tests, 0 failed (ran locally); `idf.py build` (ran locally).
  - 2026-12-07 **checked by hand on hardware** by the owner and Claude (Sticky, firmware from
    `11befbc` app-flashed, Linux, aHerald 0.28.5, USB, external power, read by USB screenshots):
    in landscape `☀ 0° • ☾ -2°  WIND 10 KM/H` on one line and the symbol and `-1°C` as large as
    standing tall; in portrait the two lines stay apart. The age line was seen only on the host's
    `.pgm` pages (it shows after 3 hours), small in both orientations.

## 2026-12-05 — pull request #37 (`feature/HUD-046-debug-page`)

- [x] **HUD-046 — Debug pages from About.**
  Asked by the owner on 2026-12-05; content and controls settled with the owner the same day. OK
  (or a tap) on About steps round its views as on the other pages: About, SYSTEM (the reset's
  reason, uptime, free heap and its lowest, free PSRAM, what last woke the display, refreshes),
  LINK & BATTERY (the links and the token's state, the Wi-Fi signal, the data's and the last poll's
  age, the battery's charge, voltage and current, the charger, the run on battery) and PROBLEMS (the
  last 100 since boot in a ring in RAM, the newest first, with age, stage and error), then About
  again; on PROBLEMS UP and DOWN step round screens of problems (`PROBLEMS 2/4`). About's own view
  keeps the firmware's lines and the hint `OK: SYSTEM · LINK · PROBLEMS`; the battery's lines
  (HUD-043) and the links (HUD-048) moved to LINK & BATTERY. `app::debug_problem()` records the
  failures that were only logged (optional parts, panel refresh, Wi-Fi start, scan and poll, touch
  INT, saved networks), by stage and error name only. Commits: red `e9eeea7`, green `64c7fb8` and
  `027f6e5`; the ring of views `64c7493`; red `f8e6c7b`, green `0a84101`; About slimmed `d53b69a`;
  red `db3caa5`, green `322e13f`. Merge commit `7feea9e`.
  - `make -C test/host test`: 200 tests, 0 failed (ran locally); `idf.py build` (ran locally; CI
    passed on the pull request).
  - 2026-12-05 **checked by hand on hardware** by the owner and Claude (Sticky, firmware
    `0.20.2+0a84101` then `+322e13f` app-flashed, macOS, aHerald 0.27.3, USB, external power, read
    by USB screenshots): taps stepped About → SYSTEM → LINK & BATTERY → PROBLEMS → About; SYSTEM
    showed `RESET: POWER ON` after an app flash and after a reset by the board's button (the ESP32-S3
    reports a reset through EN as power-on), uptime, heap and refreshes; LINK & BATTERY showed USB,
    `-77 DBM`, `DATA: NOW`, `POLL: NONE` while USB is fresh, `99%, 4139 MV, 0 MA`, `HELD BY ECO
    CHARGE`; with aHerald stopped for 2 and then 4 minutes the Wi-Fi polls' failures appeared as
    `poll open: ESP_ERR_HTTP_CONNECT`, and 15 of them split into `PROBLEMS 1/2` (11) and `2/2` (4);
    DOWN and UP go round the screens both ways, OK goes back to About, the pages read well standing
    tall (owner); a reset cleared the log (`NONE SINCE BOOT`).

## 2026-12-04 — pull request #29 (`fix/HUD-041-long-press`)

- [x] **HUD-041 — A shorter long press of OK.**
  Asked by the owner on 2026-12-04: holding OK took about 2–3 s to act (Seeed's 2000 ms from the
  press, then the page's refresh). The long press now fires at 800 ms, inside the owner's
  750–1000 ms; short presses keep their 180 ms wait. The timings live in `main/core/buttons.h`,
  which Seeed's `sticky_buttons.cpp` takes them from (listed in `NOTICE.md`); README's button table
  says 0.8 s. Commits: `2c1fa24` (refactor), `a1d636c` (red), `7198b58` (green).
  - `make -C test/host test`: 184 tests, 0 failed (ran locally, Apple clang with
    `-Wno-unused-const-variable` for the unused `kCityTop` already on master); `idf.py build`
    (ran locally).
  - 2026-12-04 **checked by hand on hardware** by the owner (Sticky, firmware `f155ad2` app-flashed,
    macOS, aHerald 0.27.3, USB, external power): OK held acts after about 0.8 s; quick and ordinary
    presses are never taken as held.

- [x] **HUD-042 — A click sound for presses and gestures.**
  Decided by the owner on 2026-12-04: CLICK SOUND in Settings, off by default, a new "on" bit in the
  existing NVS prefs byte. When on: 20 ms for each press of UP, DOWN or OK and each recognised
  gesture (taps and swipes), 70 ms when a long press of OK fires; a press acknowledging Needs you
  clicks too. Settings items in the owner's order: MASCOTS, WAIT SOUND, CLICK SOUND, CITY, WI-FI.
  Seeed's buzzer gets `sticky_buzzer_beep_ms()` (listed in `NOTICE.md`); the wait beep stays 60 ms.
  Commits: `889b481` (red), `f155ad2` (green).
  - Host tests and build as for HUD-041; the five framed rows and a problem line clear the link
    lines in landscape (rendered pages looked at).
  - 2026-12-04 **checked by hand on hardware** (same setup as HUD-041): after app-flash over a
    provisioned device, a USB screenshot shows MASCOTS ON, WAIT SOUND ON, CLICK SOUND OFF, CITY LODZ,
    Wi-Fi rejoined and the token set; by the owner: with CLICK SOUND off nothing clicks, with it on
    the buttons, taps and swipes click; the five rows fit in both orientations and a tap acts on its
    row.
  - **Not checked**: a press on Needs you clicks once without repeating the wait beep (no wait came
    up), and the setting surviving a restart. The owner closed the task on 2026-12-04 and will
    reopen it with a fix if either shows a problem.

## 2026-12-04 — branch `docs/HUD-038-release-image-nvs`

- [x] **HUD-038 — The release image wipes the device's settings.**
  Found on 2026-12-04 while checking the v0.20.1 draft: `aherald-hud-v0.20.1.bin` runs from 0x0 to
  the app's end with the NVS range (0x9000, 24K) all 0xFF, so `write_flash 0x0` erased the saved
  networks, the token, the city and the page settings. That check read NVS before and wrote it back
  after; nothing was lost. The owner chose to fix it and release 0.20.2; 0.20.1 stays an
  unpublished draft.
  - The `Release` workflow writes `aherald-hud-vX.Y.Z.hex` (`merge_bin --format hex`): the
    bootloader 0x0–0x5190, the partition table 0x8000–0x8c00 and the app from 0x10000, nothing in
    between. README's Install section, `RELEASE.md` steps 3 and 4 and the changelog follow; README
    said settings stay, which was not true of the `.bin`.
  - 2026-12-04 **checked by hand on hardware** (Sticky on USB, external power, esptool 4.14 from
    ESP-IDF 5.4, image built from `deaa1d9`): NVS read, the `.hex` written with
    `write_flash 0x0`, NVS read again 4 s after the reset: byte for byte the same.
  - zizmor on `release.yml`: no findings (ran locally); actionlint runs in CI.

## 2026-12-04 — branch `feature/HUD-020-023-clock-about`

- [x] **HUD-020 — Drawn digits fast enough to switch views.**
  Reported by the owner on 2026-12-04: OK's view change and a turn of the Clock page took 3 to 5 s
  with the large time shown. Cause: `digits.cpp` tested every pixel of each stroke's box in `double`,
  which the ESP32-S3 computes in software. `stroke()` (now public, for HUD-022's analog face too)
  fills each row's span of the stroke, in float, whole bytes at a time. Host test
  `a_stroke_covers_the_pixels_within_its_radius` compares it with the old per-pixel rule over ten
  segments (passed against the old code first, then the new; no red phase, as the behaviour is
  unchanged); of 103 host renders two differ, each in one pixel column at a vertical stroke's edge
  (`clock-800`, `dashboard-weather-800`). Measured on the owner's Sticky (SSD1677, USB power,
  firmware from master `dc030ab` and then this branch, `AHUD_MEASURE` build,
  `scripts/manual/measure-clock.py` asking each page, view and orientation over USB):

  | Draw | Render before | Render after |
  | --- | --- | --- |
  | Clock, large time, landscape | 1416 ms | 53 ms |
  | Clock, large time, portrait | 5402 ms, task watchdog | 80 ms |
  | Clock, the minute's redraw, portrait | 6151 ms | — (partial, as before) |
  | Clock, text view | 6 ms | 6 ms |
  | Dashboard, portrait / landscape | 424 / 1108 ms | 43 / 43 ms |

  The full refresh OK asks for (1.84 s) now dominates a view change, as for the text view, so the
  owner's optional `-O2` and 240 MHz were left out.

## 2026-12-03 — pull request #14 (`feature/HUD-010-grey-mascots`)

- [x] **HUD-011 — Mascot art for Claude and Codex.**
  The owner generated both figures with Google Gemini and accepted them as the art on 2026-12-03,
  after seeing them on the Sticky in grey (HUD-010) in both orientations: Claude redrawn once with a
  black outline (`480d88f`), Codex as first drawn (`44a0bfb`). Origin and license in
  `assets/mascots/README.md` and `NOTICE.md`; 800 x 800 greyscale PGM sources, the build size of the
  images unchanged (app image 0x12fa10 bytes). The host tests draw from fixture frames
  (`e31038b`), so the art can change without them.

## 2026-12-03 — branch `feature/HUD-013-clock`

- [x] **HUD-013 — Clock page.**
  The owner's decisions (2026-12-03): aHerald sends the host's offset from UTC (aHerald's AH-344,
  optional `utc_offset`), and the clock keeps running without data on the board's PCF8563 RTC
  (Seeed's MIT `components/pcf8563`, unchanged). `clock.h`: calendar, time source, the page's lines,
  quota resets on the second view, the minute timer. Host tests: six failed on `3f05333` and pass on
  `e07d773` (95 tests, 1125 checks, 0 failed); the placeholder test now covers Weather only. Firmware
  `idf.py build` without warnings, app image 0x125370 bytes (+6.9 KiB), 22 % of the partition free.
  Hand check by the owner on 2026-12-03 on the Sticky (SSD1677, USB), firmware `e07d773`, Ubuntu
  22.04: with aHerald 0.20.0 the page showed UTC (13:50 at 14:50 CET), as intended without the
  offset; with aHerald built from `feature/AH-344-hud-utc-offset` (`af82d2a`) installed as
  `/usr/lib/aherald/aherald` it showed 14:53 UTC+1 at 14:53 CET. Both views and orientations, the
  minute change and the restart without aHerald (time from the RTC) worked.

## 2026-12-03 — branch `feature/HUD-001-008`

Host tests: `make -C test/host test` (g++ 11, ASan + UBSan, `-Werror`): 77 tests, 831 checks, 0
failed. Firmware: `idf.py build` with ESP-IDF v5.4 for `esp32s3`, no warnings; app image 0x121690
bytes, 23 % of the app partition free (0xfd2c0 before the branch; the mascot images are about
137 KiB of the growth).

- [x] **HUD-007 — Fast fills and turns respect the canvas capacity.**
  `fill()` writes a row byte-wise only when the buffer holds the whole row and falls back to the
  clipped pixel path otherwise; `rotate_into()` does nothing unless both buffers hold a whole frame.
  `Canvas::capacity()` was added to the imported `canvas.h` (recorded in `NOTICE.md`). Tests:
  `drawing_never_writes_past_a_short_canvas` and
  `turning_a_frame_never_reads_or_writes_past_a_short_buffer` (buffers ending mid-row, after a few
  rows and one byte short, all four orientations, guard bytes behind the buffer) failed on the red
  commit and pass; the existing full-frame pixel tests pass unchanged. Commits `f859e9c` (red),
  `ef5a305` (green).

- [x] **HUD-012 — Home as a launcher; a ring of six pages; OK switches the page's view.**
  Asked by the owner on 2026-12-03 after trying the first ring on the Sticky: the ring was hard to
  follow and Settings broke it. Home draws a tile per page (icon, name, live hint) and UP/DOWN/OK pick
  and open one; the ring is Agent, Dashboard, Sessions, Quota, Clock, Weather; OK held goes Home with
  the page's tile selected; OK on a ring page switches its second view, kept in NVS
  (`ahud_prefs/views`). Clock and Weather are placeholders (HUD-013, HUD-014). Host tests: twelve
  failed on the red commit `738fb6d` and pass on `6b10265` (84 tests, 968 checks, 0 failed). Hand
  check by the owner on 2026-12-03, firmware `6b10265` flashed over USB on the Sticky (SSD1677),
  aHerald 0.20.0 on Ubuntu 22.04: every tile opens and OK held returns to it, the ring goes both
  ways, the views switch and stay after unplugging, Home reads in both orientations. App image
  0x1228a0 bytes, 23 % of the app partition free.

- [x] **HUD-004 — The first session with the harness mascot (the Agent page since HUD-012).**
  Host tests: seven (selection of each image, scaling from the source, the page in both
  orientations, a harness without a mascot, an empty list, other waits, stale data), red `93e4be7`,
  green `184b15d`. Images built at 120/200/240/400 pixels by `scripts/mascots.py`; about 137 KiB of
  the image (0xfd2c0 to 0x11f730 bytes at the time). The page is static and adds no redraws (HUD-008
  measurements). Hand check by the owner on 2026-12-03, firmware `6b10265`: Agent reads right in
  both orientations. Placeholder art; the real art is HUD-011, its grey levels HUD-010.

- [x] **HUD-005 — Dashboard with sessions, waits and quota on one screen.**
  Host tests: eight on all four fixtures (layout, counts and rows, used and left, spend and status,
  sessions without room apart from those not sent, empty, labels cut to their room, both blocks apart
  in either orientation), red `b2e9221`, green `aef73c0`. Hand check by the owner on 2026-12-03,
  firmware `6b10265`: the Dashboard reads right in both orientations.

- [x] **HUD-009 — Touch: taps act as short OK, swipe up goes Home, sideways acts as UP and DOWN.**
  The owner's meaning (2026-12-03): a tap on a Home tile opens it and a tap elsewhere is a short OK;
  a swipe from the bottom up goes Home; a swipe left is DOWN and right is UP (chosen over a back
  history to keep it simple); during Needs you any gesture only acknowledges it. Seeed's MIT GT911
  driver imported unchanged (`components/gt911`) and their polling adapted in
  `main/app/touch_panel.cpp` (`NOTICE.md`); strokes are mapped to the upright page and classified in
  `main/core/touch.h`. Host tests: six failed on `a505c1f` and pass on `cd7276c`; the sideways
  contract changed with `df6e2cc` (red, one test) and `70a323d` (green): 89 tests, 1071 checks, 0
  failed. Firmware `idf.py build` without warnings, app image 0x123820 bytes, 22 % of the partition
  free. Hand check by the owner on 2026-12-03, firmware `70a323d` over USB on the Sticky (SSD1677,
  GT911 at 0x14), aHerald 0.20.0 on Ubuntu 22.04: taps on tile centres and edges open the right
  tile, taps act as OK elsewhere, swipes go Home and step like UP/DOWN, in both orientations.

## Progress on tasks still open (see `TODO.md`)

- HUD-015 and HUD-016: pull request #15 (`feature/HUD-015-page-redesign`, merge commit `ae1dc0a`,
  2026-12-03). Host tests 121, 2528 checks, 0 failed; `idf.py build` without warnings, app image
  0x131d20 bytes, 18 % of the partition free; CI on the pull request passed (firmware build and host
  tests). Red/green pairs: HUD-015 `a9e3fe6`/`053ceba` and the status bar clock; HUD-016 name and
  folder, Agent and Sessions (`d5c06cd`/`4bdbece`), Quota and Dashboard (`53932b5`/`6b47810`),
  wrapping and `fit_lines`, the Dashboard's folder. Seen by the owner on the Sticky (firmware
  `99f7a12`, aHerald from #213): the status bar clock, Agent and the Dashboard with the session name
  and folder in both orientations, a rename shown at once. The other hand checks stay in `TODO.md`.
- HUD-001: commits `ced16d8` (red) and `722a9e7` (green): the first poll after USB asks with `rev=0`, a `204` counts only for data of its own
  link and unchanged rev, a `401` while USB is fresh is ignored, a current one stops polling. The
  AH-341/AH-342 tests now expect the full snapshot instead of a `204` for USB data.
- HUD-002: reconnect delay 1 s doubling to 60 s (`reconnecting_backs_off_to_once_a_minute`);
  `wifi_link_start()` returns each stage's error, releases what it created and names the stage in
  `wifi_link_problem()`.
- HUD-003: `nav.h` holds the agreed button table; five host tests cover both directions, Settings
  items, Settings over waiting / refused token / newer protocol, the one-time takeover and a takeover
  whose wait ended.
- HUD-006: preferences in NVS namespace `ahud_prefs` (default on), Settings lines, seven host tests.
- HUD-008, measured on the owner's Sticky (SSD1677, USB power, portrait) with
  `idf.py -B build-measure -DAHUD_MEASURE=ON build` and `scripts/manual/measure-draws.py`:

  | Step | Before | After | Decision |
  | --- | --- | --- | --- |
  | Render, under the model's lock | 116 ms | 12.5 ms | Mascot drawn byte-wise through a table |
  | Draw that changes nothing | ~195 ms | ~18 ms | Upright frame compared before turning |
  | Turning a changed frame | 78–81 ms | unchanged | Kept: the refresh (~975 ms) dominates |
  | Burst of 6 snapshots 200 ms apart | 3 refreshes + 3 idle draws | 3 refreshes | Queued DataChanged merged |
  | Standby after a partial refresh | ~35 µs | unchanged | Kept immediate |
  | Full refresh / its standby | 1.77 s / 139 ms | unchanged | Only every 20th or on OK |

  After the merge, with no further data, the 30 s timer still redrew the minute label (at 31 s) and
  STALE (at 63 s).
