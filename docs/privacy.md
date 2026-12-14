# What the firmware sends

The HUD firmware talks to aHerald only, over USB or, once provisioned, over Wi-Fi with
`GET /v1/hud` (aHerald's [privacy notes](https://github.com/proprock/aHerald/blob/master/docs/privacy.md)
cover that link). The one exception is the Weather page.

## Saved Wi-Fi networks (HUD-034)

- The networks you provision with `aherald --hud-provision` (name, password and the address aHerald
  answers on there, up to eight) and the HUD token are kept in the device's NVS (`ahud/nets`,
  `ahud/token`). The Wi-Fi driver keeps no copy of its own in flash; the first boot after HUD-034
  erases the copy that earlier firmware let it keep.
- A network can also be joined from the device's Wi-Fi screen (HUD-035): its name and the password
  typed on the device's keyboard are saved, once it joins, with the others. The password shows as
  stars but for its last character and is never logged or sent anywhere but to the access point.
- To find a saved network, the device scans: it listens to the networks around and sends probe
  requests that name no network. It sends nothing else until it joins one of the saved networks.
- `aherald --hud-networks` reads back the names and addresses over the USB cable, never a password;
  `aherald --hud-forget-wifi NAME` erases one. Erasing the flash (`esptool.py erase_flash`) removes
  them all.

## Screenshot over USB (HUD-018)

When you run `aherald --hud-screenshot` on the computer the cable goes to, aHerald asks the device for
its screen and the device sends back the frame last drawn on the panel: whatever the page shows,
which can include session names and folder names that this computer sent it. It sends the frame only
in reply to that request, only over the USB cable (never over Wi-Fi), and keeps no copy beyond the
frame it already holds for refreshing the panel. aHerald's
[privacy notes](https://github.com/proprock/aHerald/blob/master/docs/privacy.md) say what happens to
it there.

## Showing a page over USB (HUD-019)

When you run `aherald --hud-show` on the computer the cable goes to, the device switches to the page,
view and orientation asked for and answers with the page, view and orientation it now shows. The
request and the answer go only over the USB cable (never over Wi-Fi or a relay), and the answer holds
no data from the page. Nothing is written to flash for the request: a restart returns to the stored
view and to the accelerometer.

## Diagnostics over USB (HUD-059)

When you run `aherald --hud-diag` on the computer the cable goes to, the device answers with its own
state: firmware version, why it last started, uptime, memory, refresh counts, battery level, voltage
and current, whether it charges, which link it uses, whether a HUD token is set (never the token),
the Wi-Fi signal, the age of its last poll, its log of problems (a stage and an error name each)
and its power log of five-minute rows of such figures. It never holds the Wi-Fi password, the token,
aHerald's URL or snapshot content. The answer goes only over the USB cable in reply to that request,
never over Wi-Fi. The problem log and the power log live in RTC memory, not in flash: a power loss
clears them. The problem log also records each start and each sleep.

`aherald --hud-log` reads the device's debug log the same way, over the cable only: numbered events
with their time, such as a Wi-Fi scan's count of networks heard, a join's signal and time
searching, a loss's reason code, a poll's HTTP status and duration, a refresh's kind and duration,
the link shown, button presses, touches, the cable and problems. It never holds a network's name,
the password, the token, aHerald's URL or snapshot content. It lives in the device's PSRAM, not in
flash: deep sleep and a power loss clear it. Official releases do not have it: every other
firmware, a plain `idf.py build` included, keeps and sends it (HUD-075).

## Weather (HUD-014)

Off until you choose a city: Settings, CITY, type part of its name, SEARCH, pick it. It works only
on a device provisioned for Wi-Fi.

| When | Request | What the service learns |
| --- | --- | --- |
| You press SEARCH in the city picker | `GET http://geocoding-api.open-meteo.com/v1/search?name=<what you typed>&count=5&language=en&format=json` | The letters you typed and the device's public IP address |
| With a city chosen: at once, then every 30 minutes (after a failure 1 minute, doubling to an hour); in the weather station mode on battery (HUD-087) every hour (after a failure 15 minutes, doubling to an hour) and at once when a button wakes the device from its deep sleep (HUD-090) | `GET http://api.open-meteo.com/v1/forecast?latitude=<city>&longitude=<city>&current=…&daily=…&forecast_days=7&timezone=auto` | The city's coordinates (to four decimals, as the search gave them) and the device's public IP address |
| Right after each forecast that arrived (HUD-079, agreed by the owner on 2026-12-10) | `GET http://air-quality-api.open-meteo.com/v1/air-quality?latitude=<city>&longitude=<city>&current=european_aqi&timezone=auto` | The same coordinates and the device's public IP address |

- The requests go to [Open-Meteo](https://open-meteo.com/) over plain HTTP, unencrypted: anyone on
  the path (the Wi-Fi network, its provider) can read the typed letters and the city's coordinates
  and could change the reply, which at worst shows a wrong forecast. Chosen by the owner
  (2026-12-03): the data is public, and TLS would cost about 80 KiB of firmware, heap for each
  handshake and radio time on battery. The User-Agent is `aherald-hud`. Nothing else is sent: no account, key,
  device identifier, aHerald data or session information.
- In the weather station mode on battery (HUD-088) the forecast reply also sets the device's clock:
  its HTTP `Date` header and its `utc_offset_seconds` (the chosen city's offset). No request is
  added; a forged reply could set a wrong time, as it could show a wrong forecast.
- Replies are read up to 4 KiB and dropped when larger; each request gives up after 10 seconds. A
  failed air quality request only leaves the number out; the device logs why (without the city).
- The city (its name, region, country code and coordinates) is kept in the device's NVS
  (`ahud_prefs/city`), apart from the Wi-Fi settings.
- To stop it: Settings, CITY, CLEAR (beside the field). The city is erased and nothing is asked any more. Erasing the
  flash (`esptool.py erase_flash`) removes it too.
- The room's temperature and humidity come from the board's own SHT40 sensor and stay on the device.

Open-Meteo's data is licensed CC BY 4.0 (its air quality is built from the Copernicus Atmosphere
Monitoring Service's forecast), place names come from GeoNames (CC BY 4.0); the pages
credit them as "WEATHER: OPEN-METEO.COM" and "PLACES: GEONAMES.ORG". Their free service is for
non-commercial use; see their [terms](https://open-meteo.com/en/terms).
