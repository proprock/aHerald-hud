# aHerald-hud — instructions for coding agents

These rules apply to every task in this repository. The firmware is a companion of
[aHerald](../aHerald) (`../aHerald` in a local checkout); its rules in `../aHerald/AGENTS.md` apply
where this file says nothing more specific. Tasks for this firmware live in `TODO.md` (IDs
`HUD-NNN`), finished work in `DONE.md`. Host-side and cross-repository tasks (USB/Wi-Fi hand checks
per OS, Playground publication, panel refresh after a turn) stay in `../aHerald/TODO.md` as `AH-NNN`;
do not duplicate them here, link them.

## Product contract

- Firmware for the Seeed reTerminal Sticky (ESP32-S3R8, 32 MB flash, octal PSRAM, SSD1677/SSD2677
  e-paper 800 x 480) that shows aHerald's HUD snapshot: sessions, "needs you", Claude and Codex quota.
- **Read-only (firm).** The device never answers an agent, dismisses a card, runs a command or sends
  anything back except what the protocol defines (its hello over USB, `GET /v1/hud` over Wi-Fi, and,
  agreed by the owner on 2026-12-03 for HUD-018, the frame on its panel in reply to aHerald's
  screenshot request over USB only, never over Wi-Fi; and, agreed on 2026-12-04 for HUD-019, the
  `shown` answer to aHerald's request to show a page, view and orientation, over USB only).
  The one other request the owner agreed (2026-12-03, HUD-014) is the Weather page's: Open-Meteo's
  city search and forecast over plain HTTP, off until a city is chosen, and, agreed on 2026-12-10 for
  HUD-079, the air quality request that follows each forecast, as `docs/privacy.md` lists. Any
  further outbound request is a product decision for the owner and goes into `docs/privacy.md` in
  the same change.
- The wire format is aHerald's HUD protocol v1, defined in `../aHerald/docs/hud-protocol.md`. aHerald
  owns it: never invent fields, records or status codes here. A protocol change lands in aHerald first
  (doc, `src/hud.rs`, fixtures in `tests/fixtures/hud/`), then here; refresh the copies with
  `scripts/sync-fixtures.sh`.
- USB is the primary link; Wi-Fi polling is optional. A Wi-Fi failure (start, connect, HTTP, token)
  must never restart the device or stop USB from working.
- Ask about unresolved product decisions (pages, button scheme, sounds, new data sources such as a
  clock or weather) instead of silently changing agreed scope. Data aHerald would have to send or fetch
  for a new page needs the owner's agreement and `../aHerald/docs/privacy.md`.
- Use English for code, comments, identifiers, documentation, commit messages and task records.
  The owner's Russian working notes (audits, drafts such as `audit-*.md`, `TODO.ru.md`) stay
  untracked on purpose: never commit them; carry their content into tracked files in English.

## Boundaries and principles

- **Stack (firm).** C++17 on ESP-IDF v5.4 (CI uses `espressif/idf:v5.4.2`), target `esp32s3`. No
  Arduino, LVGL or other UI framework, no third-party Sticky firmware, no GPL code.
- **Seeed code.** `main/seeed/` and `components/` come from Seeed's MIT `OSHW-reTerminal-Sticky` at
  commit `53b67d8`. Keep them byte-identical where possible so a diff against Seeed stays simple; every
  local change is listed in `NOTICE.md` in the same commit. Code of unclear origin is not taken (write
  it from the datasheet or the vendor's reference instead, as `main/app/battery.cpp` does).
- **Dependencies.** Prefer ESP-IDF components (cJSON, `esp_http_client`, NVS) over new ones. A new
  managed component or vendored library needs a justification (problem, alternatives, license, flash
  and RAM growth) and the owner's agreement; record its origin and license in `NOTICE.md`.
- **Assets.** Images and fonts need a known license, recorded with their origin; note the build size
  growth in the pull request.
- **Network.** Wi-Fi is off until a network is saved or the Wi-Fi screen is opened. Provisioning
  (SSID, PSK, URL, token) is accepted only over USB; agreed by the owner on 2026-12-04 (HUD-035), a
  network's SSID and password may also be entered on the device, never aHerald's URL or token. A
  password typed on the device is shown as stars but for its last character and never logged. Requests are bounded in size (2048-byte snapshot) and time; retries are rate-limited.

## Secrets and privacy

- The Wi-Fi password and the HUD token live only in NVS. Never log, print, render or put them in a
  diagnostic line; show at most whether they are set.
- Never commit NVS dumps, `sdkconfig` with credentials, serial logs with provisioning records or photos
  that show a token. `.gitignore` covers `nvs*.bin` and `sticky-nvs*.bin`; check `git status` before
  committing anything from a hardware session.
- Snapshot content (session labels, folder names) is shown on screen only; do not log it.

## Architecture

- `main/core/` is pure C++ with no ESP-IDF or FreeRTOS headers: framing, records, state, links policy,
  orientation, text and rendering. All decisions (which link wins, which screen shows, when data is
  stale, what a button does) go here so the host tests cover them.
- `main/app/` is device glue: event queue, shared model, NVS settings, USB and Wi-Fi links, battery.
  Keep it thin; move logic that grows there into `main/core/` with a test.
- Rendering draws each page as blocks that lay themselves out in a given rectangle in either
  orientation, so later pages (Home, Dashboard, Settings) can compose them.
- The event queue is bounded and non-blocking; button presses keep their order. Blocking work (HTTP,
  NVS, panel refresh) stays off the paths that receive USB frames. The idle device does not wake up
  periodically without a reason (poll interval, stale timer, minute labels).
- No `ESP_ERROR_CHECK` or `abort` on optional or recoverable paths (Wi-Fi, HTTP, sensors, fuel gauge):
  return the error with its stage, free what was created, and degrade (`--%`, `NO LINK`, `STALE`).
- Graphics operations check buffer capacity at the operation's boundary, not only the geometry.
- Automatic light sleep stays off until it holds the panel's power and pins (it cut refreshes short on
  battery). Power changes need measurements on hardware, on external power and on battery.

## Test-driven development

- New behaviour and bug fixes go in small Red → Green → Refactor cycles in the host tests
  (`test/host/test_main.cpp`): state an observable criterion, write the smallest test, see it fail for
  the intended reason, implement just enough, refactor with tests green.
- A bug fix starts with a test that reproduces it, for link and timing bugs as a sequence of events
  with controlled time, no network. Never weaken an assertion or change an expected result just to
  pass; when a ticket changes a contract, say so in the commit.
- Rendering tests assert invariants of the rendered frame: drawn inside the frame and its area,
  nothing clipped or overlapping, legible in both orientations, black and white where the panel needs
  it. They write `.pgm` images to `test/host/build/` for inspection and do not compare against source
  text. Positions, sizes, gaps and alignment the owner chose are not pinned by tests: the `.pgm`
  pages and the panel check them.
- Design changes the owner asked for or agreed (layout, sizes, order, wording on screen) go in one
  commit with their docs, without a red/green pair. A new test comes only with new logic (how text is
  cut or wrapped, what is chosen to show, a policy); a test that only restated the old layout and now
  fails is removed or reduced to the invariant it guarded, and the commit says so. Remove such tests
  when you meet them, so the suite stays quick and its failures mean defects.
- Behaviour that only hardware shows (panel refresh, ghosting, buttons, buzzer, IMU turns, battery,
  USB reset on open, Wi-Fi roaming) gets a concrete manual check defined before implementing; its
  result is reported separately. Never claim a red phase or a hardware result you did not observe.

## Verification and reporting

Run after code changes:

```sh
make -C test/host test            # ASan + UBSan, -Werror; needs IDF_PATH for cJSON
. ~/esp/esp-idf/export.sh && idf.py set-target esp32s3 && idf.py build
```

- CI (`.github/workflows/ci.yml`) runs both in `espressif/idf:v5.4.2` and uploads the firmware and the
  rendered `.pgm` pages. It skips changes to Markdown, `.gitignore`, licenses and `scripts/`.
- On hardware: `idf.py -p /dev/ttyACM0 flash monitor`. Opening the port resets the board; frames sent
  during the ~1.4 s boot are lost and the hello after boot gets the snapshot again.
- For a hand check with aHerald, use the live aHerald binary built from the matching branch and record
  the aHerald version, firmware commit, OS, link (USB or Wi-Fi) and power source.
- Report each part with exactly one of: **ran locally**, **built/tested in CI only**, **checked by hand
  on hardware**, **not checked**. A successful `idf.py build` is not a hardware check.
- Visual results (layout, legibility, refresh artefacts) need a person at the device; look at the
  `.pgm` pages first, then confirm on the panel.
- Documentation-only changes: check completeness and links; do not run builds.

## CI and release

- Actions are pinned by commit SHA with a version comment; jobs keep least-privilege `permissions`;
  workflows must pass actionlint and zizmor.
- Builds are reproducible (`CONFIG_APP_REPRODUCIBLE_BUILD=y`); the Playground registry requires it.
  Put build options in `sdkconfig.defaults` with a comment why, and options only debug builds carry
  (HUD-075's rule) in `sdkconfig.debug.defaults`; `sdkconfig` is generated and ignored.
- **Debug by default (owner, 2026-12-10, HUD-075).** Every firmware keeps the debug log
  (`AHUD_DEBUG_LOG`, with DEBUG in Settings and what else is built on it) except an official
  release: the option defaults to ON, only the `Release` workflow builds with
  `-DAHUD_DEBUG_LOG=OFF`. Images built for a hand check, a night's run or a CI artifact are debug
  builds; never pass OFF for them, and never drop OFF from the release build. A build that adds
  another diagnostic switch follows the same rule unless the owner says otherwise.
- The version is in `version.txt`; releases follow `RELEASE.md` and are recorded in `CHANGELOG.md`. A firmware that needs a newer protocol than aHerald sends shows
  "update firmware"; note in the changelog which aHerald version a release needs.
- Never tag, publish a release, or open the Sticky Playground registry pull request (AH-332) without
  the owner's explicit go-ahead.

## Docs and task records

- `README.md` describes pages, buttons, links, build and status for users; update it in the same pull
  request as a visible change. Investigations go to `docs/notes/` in English.
- `TODO.md`: each task lists dependencies and acceptance criteria. When it closes, move it to
  `DONE.md` with the commands, results, versions and hardware evidence (counts and dates, not CI run
  links); leftover manual checks become new IDs. No `[x]` items stay in `TODO.md`.
- New IDs continue the `HUD-NNN` sequence. A change driven by an aHerald ticket names that `AH-NNN`
  and is recorded in aHerald's `DONE.md` as well.

## Commits and branches

- Before starting work and before creating a branch, make sure the checkout is fresh
  (`git fetch origin`; local `master` equals `origin/master`) and that no branch is left unmerged
  (`git branch -a --no-merged origin/master`, open pull requests in `gh pr list`). If any is, ask the
  owner what to do with it first; do not branch past it. A branch cut from a `master` that lacks the
  open work, flashed onto the Sticky, drops features and can lose the settings (HUD-039 moved NVS).
- Work on a task-scoped branch (`feature/HUD-NNN-…`, `fix/HUD-NNN-…`, `docs/…`, `chore/…`, or the
  `AH-NNN` of the aHerald ticket that drives it), never directly on `master`. Preserve unrelated local
  work.
- Conventional Commits: `type: imperative summary (ID)`, one coherent change with its tests and docs
  per commit; inspect the staged diff.
- TDD pairs, for behaviour and bug fixes (not agreed design changes): first the failing tests alone
  (`test: … (ID)`, a line `Expected failing: <test names>`, trailer `TDD: red`), then the solution
  (`TDD: green`). Merge with merge commits, not squash.
