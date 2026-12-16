# Evangelion HUD

Evangelion HUD is a lightweight, portable Windows desktop widget inspired by the anime *Neon Genesis Evangelion*. It shows system activity, local drive space, music playback, weather for any city, nearby aircraft and rocket launch countdowns on a transparent grid. Individual readings move at a pace you choose while the clock stays put.

**[Download EvangelionHUD.exe for Windows x64](https://www.zipfx.net/downloads/EvangelionHUD.exe)** · [Preview the HUD and check the SHA-256](https://www.zipfx.net/evangelion-hud.html)

[Quick start](#start-here) · [Run at startup](#run-at-startup) · [Now playing](#now-playing) · [Flight grid](#flight-grid) · [Nearby launches](#nearby-launches) · [System info](#system-info) · [Language](#language) · [Readings](#readings) · [Weather](#weather) · [Build from source](#build-from-source) · [Troubleshooting](#troubleshooting) · [Sources and credits](#sources-and-credits)

| Upcoming rocket launch | Processor and network activity |
| :---: | :---: |
| ![SpaceX Falcon 9 launch from Vandenberg with a countdown, local time and distance](docs/launch-strip.png) | ![HUD showing CPU load, RAM, drive space, transfer rates and history](docs/windshield.png) |

**Track upcoming rocket launches** in **Settings → Launches**. Select a city or ZIP code to see launches within 500 miles by default. A confirmed countdown turns red in the final ten minutes. The screenshot uses a simulated schedule.

These captures use a dark backdrop for readability. On the desktop, the spaces around and between the instruments are transparent.

## Start here

The portable build targets **Windows 10 and 11 on Intel and AMD x64 PCs**. [Windows 11 on Arm](https://learn.microsoft.com/en-us/windows/arm/apps-on-arm-x86-emulation) can emulate x64 apps, but this build hasn't been tested on Arm. [Windows in S mode](https://support.microsoft.com/en-us/windows/experience/platform-variants/switching-out-of-s-mode-in-windows) requires Microsoft Store apps. The executable is unsigned, so [managed PCs](https://learn.microsoft.com/en-us/windows/security/application-security/application-control/windows-defender-application-control/feature-availability) may block it.

1. Put `EvangelionHUD.exe` in a folder you can write to. If you downloaded the source code, [build it first](#build-from-source).
2. Double-click the executable. There is no installer. Look in the **upper-left corner of your desktop**. Minimize any windows covering it.
3. Find the **orange bars** in the Windows notification area near the clock. If the icon is hidden, open the up-arrow menu. Right-click the icon and choose **Settings**. You can also left-click the icon or launch the executable again.
4. Choose your monitor and corner in **Appearance** and switch individual readings on or off in **Readings**. **Weather**, **Launches** and **Aircraft** each have their own location search.
5. Changes take effect immediately and save automatically. **Done** closes Settings and leaves the HUD running.
6. To exit, right-click the tray icon and choose **Quit**.

## Reading the display

The orange bracket marks the main reading. The four smaller readings can swap places, and the graph and meter can trade rows. Each section has its own label, so a graph marked **CPU / 30s** still shows processor history while the main reading shows the weather.

The small green date at the lower left follows your PC's local calendar. It changes to **HOLD** when you pause the layout. The clock ticks once per second. Between layout changes, the main reading, side values, meter and graph update at slightly different times over the next 0.8 seconds. The HUD samples the sensors once and skips sections that haven't changed.

To watch one reading, right-click the tray icon and choose **Hold layout**. Use **Next reading** until the one you want appears. The numbers keep updating. Choose **Resume shuffle** to restart rotation.

### System info

Right-click the tray icon and choose **System info** to bring a Neofetch-style summary into the large block. Turn it on or off in **Settings → Readings**. It joins the normal rotation and never takes over a side reading, graph or meter.

![System info with a fixed terminal header, five rows of sample hardware details and a strip of color swatches](docs/system-info.png)

The first five rows show Windows, resolution, processor, graphics adapter and used versus total memory. The list pauses for four seconds, then moves up one row about every three seconds. The heading and color swatches stay put. **RATE** is the display refresh rate, **THR** is the logical processor count, **BLD** is the Windows build and **UP** is uptime in hours, minutes and seconds. Only available extra rows appear. Turn off **Uptime** to omit the last row.

Choose **Hold layout** to keep the summary visible while the list scrolls. Turn off **Fade between readings** to advance the rows without motion. Resolution and GPU refer to the display selected for the HUD. The header uses the same `hud@windows` text on every PC. The screenshot uses example hardware.

## Customize the HUD

### Language

Use the **Language** menu at the bottom of any Settings tab. Choose English, 日本語, 한국어, 简体中文, Español, Deutsch or Français. The HUD, tray menu and Settings change immediately. The app remembers your choice.

**Appearance → Decorative Japanese text** controls the extra Japanese captions on the main instrument and meter. It starts on. Switching it off leaves the selected language, city names and drive labels intact. Launch names stay in English as supplied by the feed. The system color picker follows Windows.

### Appearance

Click the color swatch to replace the orange primary color. **Reset** restores `#FF871C`. The clock and lower divider follow the primary color. Blue guides and the green status indicator keep their own colors. Red highlights warnings. Brightness only affects the overlay.

![Appearance settings with separate width and height sliders, 400 px size, the color picker and a 20-second switching pace](docs/appearance.png)

- Choose a monitor and one of four corners. The margin is measured from the usable desktop, clear of the taskbar.
- The default **125%** size is **400 × 400** logical pixels. Windows display scaling applies on top of that. If you've saved a different size, choose **125% · 400 px** under **HUD size** to return to the default.
- Set **Width** and **Height** independently from **1× to 10×**. For example, choose 2× width and 1× height for two instruments side by side, or 1× width and 2× height to stack them. Each block keeps its original text size. Both sliders start at 1× and save automatically.
- The HUD grows inward from your chosen corner. Only whole blocks that fit on the selected monitor appear. A readout like **6× → 4× · 1600 px** means the HUD saved six columns and can currently fit four. Reduce **HUD size** to fit more.
- Expanded grids group each large reading with related details, such as network peaks and averages, drive space or nearby call signs. Groups close up when a side column is empty. Each horizontal strip stays one column wide. The date, uptime and clock share one footer across the bottom.
- Stacked rows share the space for meters, graphs, launches and music. The height slider counts rows. At 400 px per block a 5×2 layout measures 2,000 × 569 px at 100% Windows scaling. Unused space stays transparent.
- **Switching pace** ranges from 4 seconds to 5 minutes. At the default 20-second pace, an expanded grid swaps one pair of groups every 10–15 seconds, swaps two horizontal strips every 20–30 seconds, and cycles one large reading every 25–35 seconds if another reading is available. The meter and history graph change sources about every 40–60 and 45–65 seconds respectively. When timers coincide, the HUD spaces out the changes. Live readings keep updating on their own schedule.
- Turn off **Shuffle sections** to keep the grid positions fixed while the readings rotate. **Fade between readings** controls the short transition.
- **Let clicks pass through the HUD** is on by default. You can click desktop icons even where the HUD overlaps them. Turn it off to left-click a lit part of the HUD for the next reading or right-click for the tray menu.

![Two columns with a system summary, flight grid, sample music and launch strips, and a shared date and clock footer](docs/expanded.png)

### Run at startup

Open **Settings → Appearance** and turn on **Run at startup** to launch the HUD when you sign in to Windows. It starts off. Choose a permanent folder for the executable first.

The switch creates `Evangelion HUD.lnk` in [your Windows Startup folder](https://support.microsoft.com/en-us/windows/experience/startup-boot/configure-startup-applications-in-windows). Turning it off removes that shortcut. This setting belongs to your Windows account and stays out of the portable JSON file.

If you move the executable, turn the switch back on from its new location. If Windows has disabled the entry, check **Task Manager → Startup apps**. You can inspect the shortcut by pressing **Win + R** and entering `shell:startup`.

### Readings

**Every reading except Battery starts on**, including Now playing, the flight grid, current conditions, the weekly forecast and rocket launches. An orange switch is on. On upgrade, the weekly forecast starts on only if you already had weather enabled. The clock and uptime have reserved positions along the bottom.

Use **Readings → Rocket launches** to show or hide the launch strip. **Launches → Show nearby launches** controls the same setting. The two weather switches are available in both **Readings** and **Weather**. Keep at least one reading enabled.

![Readings with Flight grid enabled and Battery off](docs/readings.png)

| Reading | What it shows |
| --- | --- |
| Now playing | Track title, artist, playback progress and recent output levels when available |
| Flight grid | The nearest ten aircraft reported within 25 miles of your selected city, shown in the large block |
| System info | A scrolling hardware and Windows summary in the large block |
| Weather | Current conditions, daily low and high, and precipitation chance for your city |
| Weekly forecast | Seven days of weather symbols, highs, lows and precipitation chances |
| CPU load and memory | Processor busy time with a 30-second peak, physical RAM used and total RAM |
| Local drives | Drive letter, volume label, percent used and free space. Each visible drive gets five seconds. Usage above 95% turns that drive's section red |
| Download and upload | Rates across active physical adapters. Three digit positions keep values steady as units change, for example `001 B/s`, `1.23 KB/s`, `12.3 MB/s` and `123 MB/s` |
| GPU load | Busiest GPU engine reported by Windows performance counters |
| Battery | Charge percentage and power source when Windows reports a battery |
| Processes and idle time | Process and thread counts, time since the last user input |
| Volume | Default output level and mute state |
| Local clock and uptime | Local date, time and elapsed time since Windows started |

The **segment meter** shows a percentage. The **history graph** shows up to 30 recent samples. Both can change sources independently of the large digits. A source with no available data is skipped. CPU and network rates need a second sample before they appear.

With **Local drives** enabled, the HUD cycles through readable drive letters in alphabetical order. The side column shows free space. The main instrument and meter show percent used. Empty media readers, disconnected devices and network shares are skipped. Drive labels and capacity refresh every 30 seconds. **Hold layout** pauses drive rotation.

### Now playing

Play a track and look for the **Now playing** strip. It shares the horizontal row with the history graph and nearby rocket launches. It rotates about every 20 seconds at the default pace. Pause or stop playback and the other readings get the row back. To turn it off, open **Settings → Readings → Now playing**.

![Simulated track with orange level bars, title, blue artist line, progress and elapsed time](docs/now-playing.png)

- **Supported players.** The HUD follows the current [Windows media session](https://learn.microsoft.com/en-us/uwp/api/windows.media.control.globalsystemmediatransportcontrolssessionmanager) on Windows 10 version 1809 or later and Windows 11. Music players, browser tabs, podcasts and videos can all appear if they publish playback details to Windows. When several players are open, Windows chooses the current session.
- **Reading the strip.** The orange digits show elapsed time. The blue time below is the track length. Streams and some players omit timing or the artist. Long text scrolls when **Fade between readings** is on.
- **Level bars.** Each column shows a recent peak on the default audio output. Other sounds from the PC also contribute. The values are sampled once per second and move from right to left.

The screenshot uses a fictional song. You can keep the strip in place with **Hold layout** while it is showing. An imminent launch still takes priority.

### Weather

Choose a city in **Settings → Weather**. The default is **Tokyo, Japan** in **°C**. Use **Show local weather** for current conditions and **Weekly forecast** for a seven-day outlook. You can enable either one or both.

| Current conditions | Weekly forecast |
| :---: | :---: |
| ![Tokyo temperature, conditions, low and high](docs/tokyo.png) | ![Seven days of weather symbols, high and low temperatures and precipitation chances in Tokyo](docs/weekly.png) |

The weekly forecast rotates into the large block. To see it immediately once data arrives, right-click the tray icon and choose **Weekly forecast**. The first row is today in the selected city. Each row shows the day's high and low, then its highest hourly chance of precipitation in blue. A dash means the chance is unavailable.

![Weather settings showing Tokyo, the location search box, unit switch and last forecast update](docs/weather.png)

1. Enter a city or postal code and click **Search**.
2. Choose the correct city and region from the results. Selecting a new city can fetch its forecast immediately. If both weather switches were off, selecting a city turns them on.
3. Turn on **Use Fahrenheit** to change both displays to °F. The date and clock in the footer stay on your PC's local time.

Current conditions and the full week share **one request per hour at most** for the selected city. The HUD waits at least an hour even after a failed request. Restarting the widget, switching units and opening the forecast reuse the saved data.

If an update fails, current conditions show their age and disappear after two hours. The seven-day display shows **CACHED** and expires 24 hours after the last successful update. Local readings keep working offline.

### Flight grid

1. Open **Settings → Aircraft** and turn on **Flight grid**. The switch in **Readings** controls the same feature.
2. Search for a city or postal code and choose the correct result. The grid starts in **Tokyo** and saves its location separately from weather and launches. Selecting a city also enables the grid.
3. Right-click the tray icon and choose **Flight grid** to show it now. Choose **Hold layout** to keep it on screen while the highlighted flight cycles.

| Flight grid with simulated traffic | Aircraft settings |
| :---: | :---: |
| ![Ten aircraft around Tokyo with a blue plane and its call sign and distance below](docs/flight-grid.png) | ![Aircraft switch and independent city search](docs/aircraft.png) |

North is up. The green diamond marks the selected location. The HUD selects up to **ten airborne aircraft within 25 miles**, nearest first. The scale at the top right adjusts to fit them. A blue ring highlights a different aircraft about every three seconds. The lower line shows its rank, broadcast call sign or registration when available, and horizontal distance in miles. Dots represent crowded positions or missing directions.

The green time is the snapshot time on your PC. Positions refresh **every five minutes while the grid is showing**. Switching to another instrument pauses requests. Returning within five minutes reuses the snapshot. Highlighting a flight does not contact the provider. These snapshots can miss traffic or lag actual positions. Use them for display only.

### Nearby launches

The launch tracker starts on, centered on Tokyo. The strip stays hidden when no launches match. You can track launches near Los Angeles while keeping the weather set to Tokyo.

1. Open **Settings → Launches**, enter a city or ZIP code, click **Search** and select a match. This turns on **Show nearby launches**. If you're upgrading, the launch location starts with your saved weather city. The two locations save independently.
2. Choose a **Search radius** from 100 to 2,000 miles. The default covers all providers within **500 miles**. Turn on **SpaceX only** to narrow the results.
3. Watch the horizontal history strip. It scrolls through nearby events in time order and shares that space with the history graph and music. Turn off **History graph** and **Now playing** in Readings for a dedicated launch strip. Turn off **Hide strip when no launches match** to see an empty or offline message.

![Launch settings with a 500-mile search and all providers enabled](docs/launches.png)

| Upcoming launch | Final ten minutes |
| :---: | :---: |
| ![Launch strip with a countdown and local time](docs/launch-strip.png) | ![Red CAUTION strip and diagonal rails around a countdown](docs/launch-caution.png) |

The two launch examples use **simulated schedules**. The strip shows the provider, vehicle, mission, site and approximate straight-line distance from your selected city. **01/03** means the first of three nearby launches. Precise times use your PC's time zone. Day-only estimates show the UTC date.

| Indicator | Meaning |
| --- | --- |
| **GO** and a countdown | The schedule includes a launch time precise to the minute or second. The countdown runs locally. |
| **CAUTION** | An upcoming **GO** launch is within ten minutes. The red striped alert takes priority over music, the graph and other launches, even while the layout is held. |
| **TENTATIVE**, **TIME TBD** or **ON HOLD** | The time is uncertain or the launch is paused. The HUD suppresses the countdown. |
| **CACHED** | The last refresh failed or the schedule is over an hour old. Countdown and caution alerts stop until fresh data arrives. |

The feed refreshes hourly. A last-minute delay may reach the HUD after the countdown ends. Check the launch provider for live confirmation.

### Network and privacy

**Now playing** reads playback details and output levels locally. It does not record audio, save a listening history, send track details to a service or require a streaming account connection. The title and artist are visible to anyone who can see your desktop.

Weather is enabled on first run. [Open-Meteo](https://open-meteo.com/) receives the selected city's coordinates for forecasts and the text you explicitly search for. The app does not look up your physical location or send system readings. Turn off both **Show local weather** and **Weekly forecast** to stop automatic forecast requests.

The most recent weather response, coordinates and request times are stored separately in `%LOCALAPPDATA%\EvangelionHUD.weather.json`. The HUD uses this file to respect the hourly limit across restarts.

The tracker requests up to 100 upcoming launches from [Launch Library 2](https://ll.thespacedevs.com/docs) at startup and hourly while enabled. Turn off **Rocket launches** to stop these requests. All three location searches use Open-Meteo. The HUD filters the schedule on your PC without sending your city or ZIP code to the launch provider. Entries without site coordinates or at least a calendar date are skipped. Cached launch data expires two hours after the last successful refresh.

The flight grid sends the selected aircraft location's coordinates to [adsb.lol](https://www.adsb.lol/docs/open-data/api). It uses the public feed without an account or API key. Only the current snapshot is kept in memory. Selecting a different city can request a new snapshot immediately. Turn off **Flight grid** to stop requests.

## Tray shortcuts

| Command | Effect |
| --- | --- |
| **Settings** | Open Appearance, Readings, Weather, Launches and Aircraft |
| **Corner** | Move the HUD to another corner of the selected display |
| **Click through** | Change whether lit areas accept clicks |
| **Behind desktop icons (experimental)** | Ask Explorer to draw desktop icons above the HUD. This enables click-through. Turn this option off if the HUD disappears |
| **Hold layout** / **Resume shuffle** | Freeze or resume placement and instrument selection. Measurements continue updating |
| **System info** | Show the hardware summary immediately when enabled in Readings |
| **Weekly forecast** | Show all seven days immediately when enabled and available |
| **Flight grid** | Display nearby aircraft immediately when enabled |
| **Next reading** | Advance the main instrument, including while held |
| **Hide HUD** / **Show HUD** | Hide or restore the overlay without exiting |
| **About & credits** | View data sources and third-party notices |
| **Quit** | Remove the overlay and tray icon and close the process |

Preferences are saved in `EvangelionHUD.json` beside the executable after a change. If the folder is read-only, the fallback is `%LOCALAPPDATA%\EvangelionHUD.json`. To move your settings, copy the JSON file with the executable. To reset them, quit and rename the settings file. To uninstall, turn off **Run at startup**, quit and remove the executable, its preferences and the weather cache.

## Build from source

Use PowerShell and a **64-bit MinGW-w64 GCC toolchain with POSIX threads**. The build was tested with GCC 12.2. Put the toolchain's `bin` folder on `PATH` so that `g++`, `windres` and `objdump` are available. Run these commands in the project root.

```powershell
.\build.ps1 -Test
.\dist\EvangelionHUD.exe
```

The build script compiles the manifest, icon and credits with `windres`, compiles the C++17 sources with size optimization, then links a Windows GUI executable with the MinGW runtimes linked statically. It checks the imported libraries and places the portable executable in `dist`. Intermediate objects go in `build`. Both folders are ignored by Git. Quit any copy running from `build` or `dist` before rebuilding.

| Command | Purpose |
| --- | --- |
| ` .\build.ps1 ` | Build without tests |
| ` .\build.ps1 -Test ` | Check Settings visibility, startup shortcuts in a test folder, all seven languages, saved preferences, placement, drive rotation, network formatting, aircraft filtering and timing, music rotation and scrolling, launch alerts, forecast parsing and transparent rendering offline |
| ` .\build.ps1 -TestWeather ` | Also test Tokyo lookup and forecast retrieval over HTTPS |
| ` .\build\tests.exe --aircraft ` | After a test build, check the live Tokyo aircraft feed over HTTPS |
| ` .\build\tests.exe --launches ` | After a test build, check parsing against The Space Devs' development feed |
| ` .\build.ps1 -Screenshots ` | Regenerate the README images in `docs` using live system readings, the Tokyo forecast and simulated playback, aircraft and launch examples. Allow about 30 seconds for history |
| ` .\dist\EvangelionHUD.exe --settings ` | Launch directly into Settings |

After a test build, start the HUD and run ` .\build\desktop-test.exe ` in the same Windows session. It checks placement and whether Windows accepts new frames. Visually check the desktop as well, especially with experimental icon placement enabled.

### How it works

- [main.cpp](src/main.cpp) runs the Win32 tray menu, single-instance host and non-activating layered overlay at the bottom of the application window stack. Optional placement behind icons uses [desktop.cpp](src/desktop.cpp) to detect Explorer's [desktop layers](https://github.com/lively-community/lively/issues/2074) and request a separate wallpaper layer through an undocumented Explorer message.
- [settings.cpp](src/settings.cpp) implements the native settings window, switches and color picker. [startup.cpp](src/startup.cpp) manages the optional per-user sign-in shortcut.
- [language.cpp](src/language.cpp) embeds the translations and checks their formatting arguments at compile time. Switching languages works offline.
- [metrics.cpp](src/metrics.cpp) collects enabled local readings on a worker thread. Most refresh once a second. Drive capacity refreshes every 30 seconds. [system.cpp](src/system.cpp) queries Windows and display details locally. The worker caches those details for a minute and refreshes them when you change monitors or display mode.
- [data.cpp](src/data.cpp) handles preferences, city search, weather, aircraft and launch downloads. WinHTTP requests run separately from rendering.
- [aircraft.cpp](src/aircraft.cpp) manages snapshot expiry, rate limits and local flight highlighting.
- [media.cpp](src/media.cpp) reads Windows media metadata and timing on the sensor worker. It uses MinGW’s WinRT interfaces and the system runtime through `-lruntimeobject`.
- [launch.cpp](src/launch.cpp) filters the schedule by distance, formats local times and controls countdowns, rotation and warnings.
- [layout.cpp](src/layout.cpp) shuffles compatible slots and keeps each reading's history. [render.cpp](src/render.cpp) draws the seven-segment digits, labels and graph using GDI+ and per-pixel alpha.

The [design notes](HUD-PLAN.md) include three early concepts and ideas for future readings.

## Troubleshooting

- **No visible HUD** — Launch the executable again to restore the HUD and open Settings. Right-click the tray icon and uncheck **Behind desktop icons (experimental)** if enabled. In Appearance, choose **Primary display** and **Top left**. Enable CPU and memory in Readings. Move any windows covering that corner.
- **Missing GPU or battery** — These fields depend on Windows hardware and driver support. Try another reading if the machine has no battery or compatible GPU counters.
- **Missing characters** — Install the matching Japanese, Korean or Simplified Chinese fonts in Windows language settings. To hide just the extra captions, turn off **Decorative Japanese text** in Appearance.
- **No weather** — Open **Settings → Weather**. Check the switches, city and last update. If Open-Meteo is unreachable, the HUD waits until the next hourly check.
- **No aircraft** — Check the selected city and **Flight grid** switch in **Settings → Aircraft**. [Receiver coverage](https://www.adsb.lol/docs/open-data/coverage) varies. The HUD skips ground traffic and reports with positions over a minute old at download. If requests are rate limited, it waits for the provider’s retry interval.
- **No song information** — Check **Settings → Readings → Now playing** and choose **Resume shuffle**. If Windows media controls don’t show the title either, the player may not share it. The HUD cannot identify a track from sound alone.
- **No launch strip** — Open **Settings → Launches** and check the nearby count. Allow up to a minute for the first download. If the count is zero, confirm the launch city, widen the radius or turn off **SpaceX only**. With matches available, choose **Resume shuffle** if the layout is held. The graph shares the strip by default.
- **Schedule unavailable** — The HUD retries in an hour. Local readings keep working. Turn off **Hide strip when no launches match** to see schedule messages on the desktop.

## Sources and credits

### Where the readings come from

| Reading | Source | How the HUD uses it |
| --- | --- | --- |
| Current weather and seven-day forecast | [Open-Meteo](https://open-meteo.com/) · [Forecast API](https://open-meteo.com/en/docs) | The HUD rounds temperatures, converts units, draws symbols from weather codes and shows the highest hourly precipitation chance for each day. |
| City and postal code search | [Open-Meteo Geocoding API](https://open-meteo.com/en/docs/geocoding-api) · [GeoNames](https://www.geonames.org/) | Place names, regions and coordinates for the independent weather, aircraft and launch locations. |
| Aircraft positions and flight IDs | [adsb.lol](https://www.adsb.lol/) · [ADS-B API](https://www.adsb.lol/docs/open-data/api) · [ODbL 1.0](https://opendatacommons.org/licenses/odbl/1-0/) | The HUD filters airborne reports, converts nautical miles to miles and plots up to ten nearby aircraft. |
| Upcoming rocket launches | [The Space Devs](https://thespacedevs.com/) · [Launch Library 2](https://thespacedevs.com/llapi) | Mission names, launch providers, pads, schedules and status. The HUD computes distances, countdowns and the ten-minute warning locally. |
| Now playing | [Windows media sessions](https://learn.microsoft.com/en-us/uwp/api/windows.media.control.globalsystemmediatransportcontrolssessionmanager) · [Windows audio meter](https://learn.microsoft.com/en-us/windows/win32/api/endpointvolume/nf-endpointvolume-iaudiometerinformation-getpeakvalue) | The active player supplies the metadata. Windows provides the output level. |
| System info and PC readings | [Microsoft Windows APIs](https://learn.microsoft.com/en-us/windows/win32/) | Windows supplies hardware details, performance counters, drive capacity, network activity, audio, power, date and time on your PC. |

Open-Meteo provides weather data under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). Review its [API service terms](https://open-meteo.com/en/pricing) before commercial use.

### Design and software

- The visual design draws on the instruments in [*Neon Genesis Evangelion*](https://www.evangelion.jp/). [Walabe8](https://www.youtube.com/@walabe8)'s [HUD/GUI 2 video](https://www.youtube.com/watch?v=Y2hiCw8EnnE&t=3s) was a reference for the graph and its guide marks.
- [Winamp](https://winamp.com/) inspired the segmented timer, level bars and scrolling track display.
- [Neofetch](https://github.com/dylanaraps/neofetch) by Dylan Araps inspired the terminal-style **System info** block.
- The [Lively Wallpaper community](https://github.com/lively-community/lively/issues/2074) documented Explorer desktop-layer changes relevant to **Behind desktop icons**.
- [picojson 1.3.0](https://github.com/kazuho/picojson/tree/v1.3.0) by Cybozu Labs and Kazuho Oku parses JSON. Its [license and copyright notice](third_party/picojson-LICENSE.txt) ship in the executable under **About & credits**.
- The Windows build uses [MinGW-w64](https://www.mingw-w64.org/), [GCC](https://gcc.gnu.org/) and [GNU Binutils](https://sourceware.org/binutils/).
