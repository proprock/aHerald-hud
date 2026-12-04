# What the firmware sends

The HUD firmware talks to aHerald only, over USB or, once provisioned, over Wi-Fi with
`GET /v1/hud` (aHerald's [privacy notes](https://github.com/proprock/aHerald/blob/master/docs/privacy.md)
cover that link). The one exception is the Weather page.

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

## Weather (HUD-014)

Off until you choose a city: Settings, CITY, type part of its name, SEARCH, pick it. It works only
on a device provisioned for Wi-Fi.

| When | Request | What the service learns |
| --- | --- | --- |
| You press SEARCH in the city picker | `GET http://geocoding-api.open-meteo.com/v1/search?name=<what you typed>&count=5&language=en&format=json` | The letters you typed and the device's public IP address |
| With a city chosen: at once, then every 30 minutes (after a failure 1 minute, doubling to an hour) | `GET http://api.open-meteo.com/v1/forecast?latitude=<city>&longitude=<city>&current=…&daily=…&forecast_days=4&timezone=auto` | The city's coordinates (to four decimals, as the search gave them) and the device's public IP address |

- The requests go to [Open-Meteo](https://open-meteo.com/) over plain HTTP, unencrypted: anyone on
  the path (the Wi-Fi network, its provider) can read the typed letters and the city's coordinates
  and could change the reply, which at worst shows a wrong forecast. Chosen by the owner
  (2026-12-03): the data is public, and TLS would cost about 80 KiB of firmware, heap for each
  handshake and radio time on battery. The User-Agent is `aherald-hud`. Nothing else is sent: no account, key,
  device identifier, aHerald data or session information.
- Replies are read up to 4 KiB and dropped when larger; each request gives up after 10 seconds.
- The city (its name, region, country code and coordinates) is kept in the device's NVS
  (`ahud_prefs/city`), apart from the Wi-Fi settings.
- To stop it: Settings, CITY, CLEAR. The city is erased and nothing is asked any more. Erasing the
  flash (`esptool.py erase_flash`) removes it too.
- The room's temperature and humidity come from the board's own SHT40 sensor and stay on the device.

Open-Meteo's data is licensed CC BY 4.0, place names come from GeoNames (CC BY 4.0); the pages
credit them as "WEATHER: OPEN-METEO.COM" and "PLACES: GEONAMES.ORG". Their free service is for
non-commercial use; see their [terms](https://open-meteo.com/en/terms).
