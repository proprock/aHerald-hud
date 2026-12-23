# aHerald-hud

Firmware for the [reTerminal Sticky](https://www.seeedstudio.com/reTerminal-Sticky-p-6861.html) that
turns it into a desk HUD for [aHerald](https://github.com/proprock/aHerald): which coding-agent
sessions are working, waiting for you or done, and how much of the Claude and Codex quota is used.

The device only reads. It shows aHerald's snapshot and can never answer an agent, dismiss a card or
run a command. The wire format is aHerald's
[HUD protocol v1](https://github.com/proprock/aHerald/blob/master/docs/hud-protocol.md).

## Pages

- **Home**: a launcher, like the stock firmware's, with a tile per page: its icon, its name and a
  live hint (how many sessions, the first session, the first quota, how many wait, the time, the
  temperature and the weather, the link), in
  the order Dashboard, Agent, Usage, Sessions, Clock, Weather, Settings, About. The selected tile has a
  thick bar down its right side. The About tile shows the version number, and a black disc with a white `!`
  while there is a problem (no data yet, token refused, update firmware).
- **Agent**: the first session (waiting ones come first). Standing tall: the mascot (Claude's or
  Codex's, half the screen high) at the top centre, the agent's name centred under it, then the
  state at the left and how long at the right, the session name and the folder (when aHerald is
  allowed to send them), and how many other sessions wait. Standing wide: the mascot with the name
  under it at the left, the rest at the right. The second view halves the page between Claude's and
  Codex's first sessions, each laid out the same way without the agent's name; a half stays empty
  while that agent has no session.
- **Mascots**, wherever a page draws them (Agent, Sessions, Usage, Dashboard), are in four grey
  levels (`assets/mascots/`). They appear with a full greyscale refresh, about 2–3 s with a flash;
  text changing beside them gets a partial refresh, which drives only the changed pixels, so the
  greys stay. A change that touches a mascot, a turn or OK redraws the page in full.
- **Dashboard**: four blocks, two agents, Clock and Weather (two by two in landscape; in portrait
  a row per agent over Clock beside Weather). The agents are those chosen on Settings' AGENTS screen,
  Claude and Codex by default: block N shows the N-th chosen harness's session with the N-th chosen
  usage (`CLAUDE USAGE` over the bars when it is another agent's); with one chosen in each group one
  block takes both blocks' room. Agent and Usage follow the same choice; Sessions lists every
  session, and a wait of any harness still beeps and takes the screen over. An agent's block has its mascot at the right, the
  state and how long, the session name and the folder left of it, and its quota bars at the bottom,
  or `NO SESSION`. The second view writes each agent as lines: the agent, name and state (a long name
  is cut between them, never written smaller than the small text); the folder; then the quota. In both views the quota follows the Usage page's view: its bars; with the pace or
  the graph chosen there, the bars marked where the window's time has got to and the pace in place
  of the reset (`27% -1h30m`); with the figures chosen, a line per window. The Clock and Weather
  blocks are those of their pages, smaller; the Weather block leaves out the city, what the day
  feels like, the pressure, visibility, UV index and the sun's times, writes the wind after the
  day's range when both fit on one line, and the forecast's age, when it is old, small.
- **Text** from aHerald is drawn in ASCII: Latin letters lose their marks, Russian and Ukrainian
  ones are spelled in Latin ("Добавить" reads "Dobavit"), and any other character is a `?`.
- **Sessions**: two lines per session: the harness (or, in the second view, its mascot) and the
  state at the left, how long at the right; under them the session name at the left and the folder
  at the right. When both do not fit one line, the name wraps onto a second line and the folder
  ends it; what still does not fit is cut with `..` (HUD-028). Without a mascot, a sign in a thin ring at
  the left, centred in the row, gives the state: `?` waits, a play triangle works, a stop square
  done, a pause sign idle (HUD-040).
- **Usage** (`USAGE` on Home, as Claude Code's `/usage`; `aherald --hud-show usage` from aHerald's
  AH-368, `quota` from an older aHerald): what aHerald's tray menu shows for each agent, the mascot in place of its name: a line
  per window, `5H [bar] 23% 2h13m`, as the part left or the part used (`[codex.usage] display`,
  marked `% LEFT` or `% USED`); the fetch status (`LOADING`, `UNAVAILABLE`) while there is no current
  quota; and for an account billed without windows, its spend line and percentage, with the plan
  before the line where it fits at full size (`enterprise: SPEND 40.00 / 100.00 USD`) and without
  it where not, on the Dashboard's block too. An aHerald before
  0.21 sends only the two windows, shown as used. OK steps through four views (HUD-054):
  - the bars;
  - the bars with the pace: under each bar a thin one of the window's time gone (of the time left
    when the quota shows what is left), so a bar ahead of its thin one burns too fast; after it `0`
    on pace, `-1h30m` when at the average rate the quota runs out that long before its reset, or
    `~60%`, the use at the reset; nothing in the first 5 % of the window;
  - the burn graph, a cell per agent and window: from the window's start to its reset across, 0 to
    100 % used up, an even burn dotted, the samples since the device started joined, the rest at the
    average rate dashed (to where it runs out), and a triangle over each step, where the use rose by
    at least 5 % at three times the window's average rate (over at least 15 minutes on the five
    hours, 6 hours on the week). Ten minutes and more without a snapshot or a heartbeat is a break
    in the data: the graph leaves it empty and no step is measured across it. The samples live in
    memory only: a restart starts the graph again;
  - the figures large, `5H 23% USED 2h13m`.
- **Clock**: the time large in drawn digits (hours over minutes in portrait) with the date large
  under it, from the computer's clock and its offset from UTC (aHerald 0.21 and later send the
  offset; before that the clock shows UTC). Between snapshots and without data it runs on the board's
  real-time clock, which aHerald's time sets, so it shows the time after a restart too; over a
  problem it still shows. OK switches between digits and an analog dial (twelve ticks, the four at
  12, 3, 6 and 9 longer, an hour and a minute hand) with the date under it. The Dashboard's clock
  block shows the face the Clock page shows in the same orientation. The page redraws at each new minute with a partial refresh.
- **Weather**: for a city you choose in Settings (CITY: type part of its name on the same keyboard
  as a Wi-Fi password, SEARCH, pick it from the list; CLEAR beside the field turns the weather off, BACK leaves), the device asks [Open-Meteo](https://open-meteo.com/) itself over Wi-Fi:
  now the city with the weather's word and today's rain or snow (a drop or a flake, the sum in mm
  and its chance), a symbol and the temperature large, today's high with what it feels like in
  brackets, the night's low and the wind, then the pressure, the visibility and the UV index,
  sunrise, sunset and the day's length, each after a symbol, and today's air quality (the European
  AQI after a leaf, also on the second view and the Dashboard); the second view seven days as a table,
  each with its symbol, word, high and low and its rain or snow (the words left out where the table
  would not fit, as in portrait). The
  room's temperature and humidity from the board's SHT40 sensor are shown after a house. A line too
  wide for the page breaks between its parts. Off until a
  city is chosen and only on a device provisioned for Wi-Fi; what is sent is in
  [docs/privacy.md](docs/privacy.md). Weather data by Open-Meteo.com, place names by GeoNames, both
  CC BY 4.0.
- **Settings**: opened from its tile on Home, even while the HUD waits for data, the token was
  refused or aHerald needs newer firmware, and says which of those it is. Seven items and two buttons: AGENTS
  (the harnesses whose sessions and the agents whose usage the pages show, on a screen of two
  groups, EVENTS and USAGE, side by side in landscape; at most two on in each, a third refused with
  a warning; Claude and Codex in both by default; USAGE lists Claude and Codex and each further
  agent aHerald's usage brings); the mascots on
  the pages, on by default; the wait sound, which OK steps round OFF, LOW, MID, HIGH, HIGH by
  default (OFF keeps the Needs-you page, only without the beep), each step playing its beep; the click
  sound, off by default (on: a soft, short tick for each press of UP, DOWN or OK and each tap or
  swipe, a longer one when OK held fires, the same at any wait volume; turning it on plays one); ECO CHARGE, on by default (on the cable the battery charges up to
  80 % and again only from 60 %, so it does not stand at 100 %; OFF charges to full); WEATHER
  STATION, off by default (HUD-087: on battery the device asks aHerald nothing, Sessions, Agent,
  Quota and the Dashboard wait for aHerald and say the mode is on, the radio is off but for the
  hourly forecast, the status bar shows `WEATHER HH:MM`, the forecast's time, instead of the clock,
  and only Clock is redrawn each minute (Home's Clock tile shows no time); the time and the city's
  offset from UTC (summer time included) come from each forecast's reply (HUD-088); on the
  Weather page, a minute after the last press or touch, the device sleeps deeply until the next
  forecast and a timer wakes it, keeping the picture until the new forecast is drawn (a failed one
  leaves the old picture and sleeps again); UP, DOWN, OK and the cable wake it too, showing the
  forecast kept through the sleep (HUD-089); a button's wake also fetches a fresh forecast and the
  time at once, the next one an hour after it (HUD-090); the radio also runs
  while the Wi-Fi screen or the city picker is open, and a network joined there fetches the
  forecast at once, as does, after a failed try, the first press or touch in a minute (HUD-092);
  the cable ends the mode at once); the city for
  the Weather page; and WI-FI with
  the network joined (or NOT JOINED, NONE SAVED, or OFF with the reason). All are kept in NVS apart
  from the Wi-Fi settings, so provisioning again keeps them. Below the items, in one row, the SLEEP
  and POWER OFF buttons (HUD-049), reached with UP and DOWN after WI-FI or tapped: a first press
  turns one into `SLEEP? OK` or `OFF? OK`, a second within 5 s acts, anything else lets it go.
  SLEEP sleeps as on battery out of reach (UP, DOWN, OK or the cable wake it); POWER OFF shows
  `OFF SINCE HH:MM` and lets the board's power go. On external power both read `UNPLUG FIRST` and do
  nothing. A debug build (any but an official release, HUD-075) adds DEBUG at the right of that row, the last item
  (HUD-065): it opens a screen of switches for measuring the draw on battery, one turned off at a
  time: POLLS (aHerald's polls over Wi-Fi), WEATHER (Open-Meteo's forecast), WI-FI (the radio,
  stopped and started again), WI-FI SAVE (AUTO, MIN every beacon, NONE the radio awake), IMU (the
  accelerometer, so no turns) and MINUTE (the redraw each minute for the status bar's time); OK or a
  tap changes one, BACK or OK held returns. They are not kept: a start turns them all on, and each
  change goes into the debug log. The status bar shows them on every page, right of the time
  (HUD-076): six squares in this order, filled while on, an empty frame while off; WI-FI SAVE's
  filled at AUTO, half filled at MIN, empty at NONE.
  Laid out after pocketplay's settings screen (HUD-036): a framed row each under the status bar, the
  name at the left and the value at the right, the selected item dark; lying wide the rows go into
  two columns, the first half on the left (HUD-086), standing tall one column; a tap acts on the row it
  hits, a tap beside the rows does nothing; what is wrong shows below. The link and the token are on
  About (HUD-048).
- **Wi-Fi screen** (HUD-035): OK on WI-FI scans and lists the networks heard, strongest first, with
  signal bars and SAVED or OPEN; below them a gap, then BACK and SCAN AGAIN side by side at the
  bottom (UP and DOWN reach them after the networks, BACK first). A saved or open network joins at once; a
  locked one opens a keyboard (digits, letters, SHIFT for one capital and backspace as icons, SYM
  for symbols, SPACE, JOIN once 8 to 63 characters are typed). UP and DOWN step over the keys, OK
  presses one, a tap hits it. BACK stands at the left of the field and CLEAR at its right, both
  reached after the last key: CLEAR empties it, BACK (or OK held) goes back to the list. The password shows as stars but for its last character. A network
  joined from the device is saved with the address of the network used last; aHerald's data still
  needs `aherald --hud-provision` once over USB for the token. A failed join offers TRY AGAIN,
  PASSWORD and BACK.
- **About**: opened from its tile on Home, over any problem like Settings: the firmware's version with
  its commit (see Build), its commit's date in UTC (a reproducible build has no build time), the app
  partition's size, the image's share of it and the free room ("APP 1.2M OF 1.5M", "277K FREE"), how
  full NVS is, a small hint at what OK steps to, and at the bottom the problem, if any. OK held goes
  Home.
  OK or a tap steps round About's views as on the other pages: About, SYSTEM, LOG, then About again
  (HUD-046, HUD-052); the view is not kept as the page's default. SYSTEM, in three parts under large
  headings (standing wide SYSTEM and BATTERY on the left, LINK on the right): SYSTEM, why the device last started, uptime, free heap and
  its lowest, free PSRAM, the most of the main task's stack used since the start and its size (HUD-071), what last woke the display, refreshes since boot; BATTERY, its charge,
  voltage and current, whether the charger charges or eco charge holds it, the run on battery; LINK,
  the link, whether aHerald's token is set (never the token), the Wi-Fi signal, the data's and the
  last poll's age. LOG: the last twenty problems, the newest first, each with its age, stage and
  error, a screen at a time ("LOG 2/4"): DOWN steps to the next screen of older ones, UP back, round
  as elsewhere; one from an earlier start whose time is not known reads EARLIER. They are redrawn with
  the minute. They never show the Wi-Fi password, the token, aHerald's URL or snapshot content. The
  problems live in RTC memory (HUD-059), so they outlive deep sleep and restarts, but not a power
  loss.
- **Needs you**: when a session starts to wait for a permission or input, a short beep (unless the
  wait sound is off) and this page over whatever was on, black on white like the others: the agent
  (unless its mascot stands for it) and `WAITS` at the left and how long at the right, the session
  name, the folder, and how many others wait. In landscape the title is at the top with these under
  it and the mascot (with mascots on) beside them; in portrait the mascot, the title and these stand
  one above the other. The page goes by itself once no session waits, or once the wait's card is closed in aHerald (from
  aHerald's AH-355, which marks the session dismissed; such a wait does not take the screen over). Any button acknowledges it and brings that page back; the same wait
  going on does not cover the screen or beep again.
- The status bar is white, like the stock firmware's. At its left, an icon shows the link the data
  last came over (Wi-Fi or USB), or `NO LINK`. Pulling the cable ends USB at once: the USB icon gives
  way to `NO LINK` until the first Wi-Fi poll, which turns it to Wi-Fi even when nothing changed. Once nothing arrived for `stale_after` seconds no link is live:
  **STALE** and how long take the icon's place, the Settings tile says `NO LINK` and the Settings
  page names the last link. In the weather station mode, which does not ask aHerald, nothing stands there
  instead of `NO LINK`, or `NO WI-FI` once the last try for the forecast found no network (HUD-092). In its middle, the time (HH:MM, local with aHerald's offset), redrawn at each new minute on
  every page; falling asleep, `SLEEPING SINCE HH:MM` instead (just `SLEEPING` without a clock). A debug build adds the DEBUG switches' six squares
  before the battery (HUD-076, see Settings). At its right, the battery and its charge from the BQ27220 fuel gauge (`--%` when it cannot
  be read), with a bolt while external power is in and the battery may charge, a plug while eco
  charge holds it off. Other screens: waiting for aHerald, token refused
  (provision again), and update firmware (aHerald speaks a newer protocol).

UP and DOWN go round the ring Dashboard, Agent, Usage, Sessions, Clock, Weather; Home and Settings
are not on it.

| Where | UP | DOWN | OK | OK held 0.8 s |
| --- | --- | --- | --- | --- |
| Home | previous tile | next tile | open the tile | - |
| Agent to Weather | previous page | next page | the page's next view, kept as its default for the orientation it stands in | Home |
| Settings | previous item | next item | change the item | Home |
| About | - | - | - | Home |
| City picker (Settings, CITY) | previous key or city | next key or city | press the key, choose the city | Settings, or from the list back to the keys |
| Needs you | back to the page | back to the page | back to the page | back to the page |

Switching the view redraws with a full refresh, which also clears traces of partial ones. Landscape
and portrait keep their views apart, so the Clock can show digits standing wide and the dial standing
tall.

The touch panel works on the page as it stands, in every orientation:

| Gesture | Does |
| --- | --- |
| Tap a tile on Home | opens it |
| Tap anywhere on another page | a short OK (next view, or change the Settings item) |
| Tap a key or a city in the city picker | presses it, chooses it |
| Hold a finger still (0.8 s) | as OK held: Home, or back from the city picker and the Wi-Fi screen |
| Swipe from the bottom up | Home |
| Swipe from the top down | fresh data now: polls aHerald over Wi-Fi (or joins a saved network) and asks for the forecast, unless one came within the last minute |
| Swipe left / right | as DOWN / UP: next / previous page, tile or Settings item |

While Needs you covers the screen, any gesture only acknowledges it, like a button.

The screen turns with the device: stand it on any edge for landscape (800 x 480) or portrait
(480 x 800), either way up. The new layout shows once the device has turned to it and stopped
turning for 0.3 s, by the direction of gravity smoothed over every sample of the accelerometer
(HUD-060): turning it over does not stop at the sideways one, and walking with it in hand does not
hold a turn back; it turns leaning up to about 70 degrees back, and lying flat (within about 20
degrees) keeps the last orientation. The turn redraws
with a partial refresh, about 1 s; OK on a page redraws it in full if a trace of the old layout
stays. Each page lays itself out for the
space it gets, so portrait rows put the label on a second line. Without the accelerometer the HUD
stays in landscape.

## Links

- **USB**: the USB-C port is a CH343P USB-serial bridge on UART0 (115200 8N1). Set
  `[hud] enabled = true` and `serial_port` in aHerald's `config.toml`.
- **Wi-Fi**: with the cable connected and aHerald stopped (`aherald --quit`), run
  `aherald --hud-provision`. The device adds the network with the address aHerald answers on there to
  its saved networks (up to eight; provisioning a saved name again replaces it, and a full list drops
  the one used longest ago), stores the HUD token, restarts, scans and joins the strongest saved
  network it hears, and polls `GET /v1/hud` every 15 s on external power and every 60 s on battery; on battery, after two
  polls in a row that aHerald does not answer (it is not running, the computer sleeps), the wait
  doubles up to 5 minutes until one is answered; a swipe down polls at once and starts counting again. There is
  no light sleep yet: on battery it cut e-paper refreshes short, so it is off until it holds the
  panel's power and pins. aHerald needs `[hud]` and `[remote]` enabled with `bind` on an address
  the device can reach. While USB data arrives, Wi-Fi polling pauses; once USB was silent for half
  of `stale_after` (30 s by default), the next poll goes out at once, so after the cable is pulled the
  device moves to Wi-Fi before its data goes stale. That first poll asks for a full snapshot: each
  aHerald numbers its snapshots on its own, so a `204` only confirms data that came over Wi-Fi. A
  refused token (`401`) stops polling until the device is provisioned again; one that arrives while
  USB data is fresh is ignored.
- **Deep sleep on battery** (HUD-044): with no saved network in reach (the device waited the longest
  reconnect delay, 60 s, and the round after it failed too) and no button or touch for three minutes,
  the status bar says `SLEEPING SINCE HH:MM` and the device sleeps, the page staying on the panel.
  UP, DOWN or OK (the press only wakes it) or plugging the cable in wakes it; touch does not. Waking is
  a restart: it searches for its networks again and, still out of reach, sleeps again by the same
  rule. Never on external power, nor while the Wi-Fi screen waits for a scan or a join.
- **The page after a start** (HUD-072): the device opens the page it last showed after any start,
  a firmware update, RST, a power loss or POWER OFF and on alike; the view OK chose on each page is
  kept as before. The page goes to NVS once it stayed 10 s, and at once before sleep or POWER OFF.
  The orientation is not kept: the accelerometer decides it at every start, a wake from deep sleep
  too (HUD-074).
- `aherald --hud-networks` lists the saved networks (name, address, open; never a password) and
  `aherald --hud-forget-wifi NAME` removes one; a network the device is on is left at once (HUD-034,
  aHerald's AH-356). Firmware before HUD-034 kept one network; the first boot moves it into the list.
  A network that hides its name is not heard by the scan and is not joined.
- When the network drops, the device scans again and joins the strongest saved network it hears,
  trying the next one when a join fails; when none takes, it scans again after 1 s, then twice as long
  after each failed round, up to once a minute. If Wi-Fi cannot start at all, the device logs the stage that
  failed and keeps running on USB.
- A provisioning record, the list of saved networks and a request to forget one are accepted only
  over USB.
- **Screenshot**: with the device on USB and aHerald running, `aherald --hud-screenshot shot.png`
  writes the screen as a PNG, upright as the device stands (HUD-018, aHerald's AH-347; aHerald newer
  than 0.21.0). The device sends the frame last drawn on the panel only on that request and only over
  the cable, a chunk at a time between the frames it reads, so a typical screen takes 1–3 s and data
  keeps arriving meanwhile.
- **Show a page**: with the device on USB, `aherald --hud-show weather --view 1 --orientation portrait`
  switches the page, its view and the orientation, like the buttons would (HUD-019, aHerald's AH-348).
  Every part is optional (`current` keeps the page); a view applies to the orientation the page is
  shown in. An orientation is held until `--orientation auto`
  or a restart; the view lasts until a restart unless a button change saves it. Nothing is written to
  flash for the request itself. The device answers once the page is on the panel, so
  `--hud-screenshot` can follow in the same command. On About the views are the screens OK steps
  through: 1 SYSTEM, 2 LOG, 3 and up LOG's later screens (HUD-051, HUD-052, aHerald's AH-361);
  like OK's, they are not kept.
- **Diagnostics**: with the device on USB, `aherald --hud-diag diag.json` writes what SYSTEM and LOG
  show and the power log as JSON (HUD-059, aHerald's AH-367; aHerald with AH-367). The power log keeps
  a row every five minutes for the last 24 hours, through deep sleep and restarts but not a power
  loss: the time, the gauge's current, remaining capacity and voltage, the charge, the share of the
  time the device lay still and was held awake, how often the display loop woke, refreshes, polls
  answered and failed, touch interrupts and the Wi-Fi signal, with marks for a start and for deep
  sleep; it says charging only on the cable (HUD-064). A row is written when the device is awake anyway; nothing wakes it for the log. Each start
  ("start: <why> <what woke it>") and each sleep ("sleep: by hand", "sleep: out of reach") goes into
  the problem log as well, so LOG shows them. A display loop that has not passed for 60 s (buttons
  and the panel stuck) is restarted by the task watchdog, which keeps these logs; the start after
  it logs `start: watchdog` and where the loop stood, `watchdog: stuck in <stage> at <ms> ms`
  (draw, sleep, power, wait or event; milliseconds since that boot, as the debug log counts)
  (HUD-066). The board's RST button, by contrast, counts as a power loss and clears them.
- **Debug log**: `aherald --hud-log log.jsonl` writes the device's debug log, one event a line, and
  `--since N` reads on from event N (HUD-059). About 3400 events in PSRAM, kept through a restart or
  a crash but not deep sleep or a power loss: starts and sleeps, Wi-Fi scans, joins (signal, time
  searching), failed joins and losses (the radio's reason), each poll's HTTP status and time, each
  refresh's kind, time and cause, the link shown, active and still, buttons, touches, the cable,
  each new peak of the main task's stack (HUD-066),
  problems, and spikes of the gauge's current on battery: from 150 mA, read with each draw about
  once a minute, every 50 s while it lasts and its end below 120 mA with its length, peak and the
  charge used (HUD-064). Never a network's name, a URL, a secret or snapshot content. Every firmware
  keeps it except an official release (HUD-075): a plain `idf.py build` has it, the `Release`
  workflow builds with `-DAHUD_DEBUG_LOG=OFF`, and a release's hello does not offer it, so
  `--hud-log` says the firmware is too old.
  Adding `-DAHUD_IMU_TRACE=ON` also writes every accelerometer sample (about 4.5 minutes fit),
  for tuning the turn detection (HUD-060).
  `-DAHUD_RTC_PATTERN=ON` lays 16-bit words counting up over the power log's place before deep sleep
  and writes after the wake which bytes changed (`rtc: N bad ADDR-ADDR`, each run in the debug
  log); it wipes the power log at each sleep, so it is for that test only (HUD-059).
- **Core dump** (HUD-082): a debug build writes a core dump to the `coredump` partition (256 KB at
  0x810000) on a panic or a watchdog restart; the next start logs `dump: cause <N> pc <PC> <task>`
  among the problems and the first backtrace entries (`bt ...`) in the debug log. A release
  build writes none. An existing build directory keeps its old `sdkconfig` and so no dump: generate
  it again (`idf.py -B DIR set-target esp32s3`). The table must have the partition: a Sticky flashed before HUD-082 needs
  `idf.py partition-table-flash` once (it writes 0x8000 only; save NVS first as Install shows).
  To read a dump, from the build directory of the image that crashed (its ELF decodes it; opening
  the port resets the board, which keeps the dump):

  ```sh
  aherald --quit
  idf.py -B build -p PORT coredump-info
  ```

  `-DAHUD_PANIC_TEST=ON` panics a minute after every boot, only to check the dump by hand.
- **Sensor bus** (HUD-083): a restart does not power the sensors off, so boot frees the sensor bus
  if a sensor still holds it (problem `bus held 0/1, reset ESP_OK, now 1/1`, the levels of SDA/SCL); a fuel gauge or RTC missing at boot
  is looked for again a minute after boot, then after a pause that doubles up to 15 minutes, with
  the draws the device makes anyway, and its return is logged (`Fuel gauge: found after N s`).

## Install

Each [release](https://github.com/proprock/aHerald-hud/releases) has one image,
`aherald-hud-vX.Y.Z.bin`, written at 0x0: the bootloader, the partition table and the app (its
`CHANGELOG.md` section names the aHerald version it needs). The settings (saved networks, the
token, the city, the page settings) live in NVS at 0x800000, after the app, so the image never
reaches them (HUD-039). With the Sticky on USB, after freeing the port (quit aHerald or, from
aHerald 0.21, switch the HUD off in the tray):

```sh
sha256sum -c aherald-hud-vX.Y.Z.bin.sha256
# Save the settings first (NVS at 0x800000, 24K); the file holds the Wi-Fi passwords and the token,
# so keep it private and never commit it.
esptool.py --chip esp32s3 -p /dev/ttyACM0 read_flash 0x800000 0x6000 sticky-nvs-backup.bin
esptool.py --chip esp32s3 -p /dev/ttyACM0 write_flash 0x0 aherald-hud-vX.Y.Z.bin
```

Run `esptool.py erase_flash` first for a clean start.

**From 0.20.2 or older** (NVS at 0x9000, which the new image covers): move the settings by hand
in the same write, so the new firmware finds them at its first boot:

```sh
esptool.py --chip esp32s3 -p /dev/ttyACM0 read_flash 0x9000 0x6000 sticky-nvs-backup.bin
esptool.py --chip esp32s3 -p /dev/ttyACM0 write_flash 0x0 aherald-hud-vX.Y.Z.bin 0x800000 sticky-nvs-backup.bin
```

**From another firmware** (Seeed's, pocketplay): its settings are not ours. If you had this firmware
before, save its NVS before installing the other one (`read_flash 0x800000 0x6000`, or
`read_flash 0x9000 0x6000` from 0.20.2 or older); to come back, start clean and write the saved file with the
image:

```sh
esptool.py --chip esp32s3 -p /dev/ttyACM0 erase_flash
esptool.py --chip esp32s3 -p /dev/ttyACM0 write_flash 0x0 aherald-hud-vX.Y.Z.bin 0x800000 sticky-nvs-backup.bin
```

Without a saved file, leave out its pair and provision again over USB (`aherald --hud-provision`).

## Build

ESP-IDF v5.4 for `esp32s3`:

```sh
. ~/esp/esp-idf/export.sh
idf.py set-target esp32s3
idf.py build
idf.py -p /dev/ttyACM0 flash
```

The first `idf.py flash` onto a Sticky that still has the old table (NVS at 0x9000) starts with
empty settings: save the old range first and write it at 0x800000 after, as Install shows. Later
`idf.py app-flash` writes only the app and keeps them. An `sdkconfig` generated before HUD-039 keeps
the old table: run `idf.py set-target esp32s3` once to generate it again from `sdkconfig.defaults`.

Hand checks with synthetic data: `scripts/hud-feed.py` stands in for aHerald on the cable and
sends a snapshot from a file (`scripts/hud-feed/*.json`: long labels, Cyrillic, many sessions,
quota at its limits, spend, empty; or aHerald's fixtures in `test/fixtures/`), its times moved to
the present, then shows a page and takes the screenshot. Quit aHerald first, since one program holds
the port, and start it again after:

```sh
aherald --quit
. ~/esp/esp-idf/export.sh   # pyserial
python scripts/hud-feed.py scripts/hud-feed/long-labels.json --show sessions --orientation portrait --shot shot.png
aherald --resident &
```

Every build names its commit in the version, `0.2.0+2ade1f3` (`version.txt`, then the first seven
digits of the commit), with `.dirty` after it when tracked files differ from that commit; the hello
and the About page show it, so a flashed image can be traced to its source. Without git the version
is plain.

Host tests of the pure core (framing, records, state and every page, rendered against aHerald's
fixtures into `test/host/build/*.pgm`):

```sh
make -C test/host test        # needs IDF_PATH for cJSON
scripts/sync-fixtures.sh      # refresh test/fixtures from ../aHerald
```

## Layout

| Path | What |
| --- | --- |
| `main/core/` | Pure C++: framing, records, state, text and rendering; built on the host too |
| `main/main.cpp` | Boot: starts the board, sensors, display and links, then runs the display loop |
| `main/app/` | Device glue: the display loop in stages (`display_loop.*`), event queue, shared model, NVS settings, USB and Wi-Fi links |
| `main/seeed/`, `components/` | Board, display, buttons and buzzer code from Seeed (see [NOTICE.md](NOTICE.md)) |
| `test/` | Host tests and the protocol fixtures |

## Status

Released as 0.1.0 (see [CHANGELOG.md](CHANGELOG.md)). Pages, buttons and touch were checked by hand
on the owner's Sticky over USB on Linux (aHerald's AH-331). Wi-Fi is not checked on hardware yet and
the remaining hand checks are open in [TODO.md](TODO.md); the checks per OS are aHerald's AH-330 and
AH-331. Publishing to the
[Sticky Playground registry](https://github.com/Seeed-Projects/reterminal-sticky-playground-registry)
needs a physical-device test record first. Releasing: [RELEASE.md](RELEASE.md).

## License

MIT, see [LICENSE](LICENSE). Third-party code: [NOTICE.md](NOTICE.md).
