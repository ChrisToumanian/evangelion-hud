# Evangelion HUD

Evangelion HUD is a lightweight, portable Windows desktop widget inspired by the anime *Neon Genesis Evangelion*. It shows system activity, local drive space, weather for any city and nearby rocket launch countdowns on a transparent grid. Individual readings move at a pace you choose while the clock stays put.

**[Download EvangelionHUD.exe for Windows x64](https://www.zipfx.net/downloads/EvangelionHUD.exe)** · [Preview the HUD and check the SHA-256](https://www.zipfx.net/evangelion-hud.html)

[Quick start](#start-here) · [Run at startup](#run-at-startup) · [Nearby launches](#nearby-launches) · [Language](#language) · [Readings](#readings) · [Weather](#weather) · [Build from source](#build-from-source) · [Troubleshooting](#troubleshooting)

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
4. Choose your monitor and corner in **Appearance** and switch individual readings on or off in **Readings**. **Weather** and **Launches** each have their own location search.
5. Changes take effect immediately and save automatically. **Done** closes Settings and leaves the HUD running.
6. To exit, right-click the tray icon and choose **Quit**.

## Reading the display

The orange bracket marks the main reading. The four smaller readings can swap places, and the graph and meter can trade rows. Each section has its own label, so a graph marked **CPU / 30s** still shows processor history while the main reading shows the weather.

The clock ticks once per second. Between layout changes, the main reading, side values, meter and graph update at slightly different times over the next 0.8 seconds. The HUD samples the sensors once and skips sections that haven't changed.

To watch one reading, right-click the tray icon and choose **Hold layout**. Use **Next reading** until the one you want appears. The numbers keep updating. Choose **Resume shuffle** to restart rotation.

## Customize the HUD

### Language

Use the **Language** menu at the bottom of any Settings tab. Choose English, 日本語, 한국어, 简体中文, Español, Deutsch or Français. The HUD, tray menu and Settings change immediately. The app remembers your choice.

**Appearance → Decorative Japanese text** controls the extra Japanese captions on the main instrument and meter. It starts on. Switching it off leaves the selected language, city names and drive labels intact. Launch names stay in English as supplied by the feed. The system color picker follows Windows.

### Appearance

Click the color swatch to replace the orange primary color. **Reset** restores `#FF871C`. The clock and lower divider follow the primary color. Blue guides and the green status indicator keep their own colors. Red highlights warnings. Brightness only affects the overlay.

![Appearance settings with the orange color picker, brightness, monitor, corner, 400 px size, edge margin, a 20-second switching pace and Run at startup turned off](docs/appearance.png)

- Choose a monitor and one of four corners. The margin is measured from the usable desktop, clear of the taskbar.
- The default **125%** size is **400 × 400** logical pixels. Windows display scaling applies on top of that. If you've saved a different size, choose **125% · 400 px** under **HUD size** to return to the default.
- **Switching pace** controls four independent timers. Choose an average grid shuffle interval from 4 seconds to 5 minutes. The default is about **20 seconds**. At this pace the main reading changes about every 25–35 seconds, the meter every 40–60 seconds and the graph every 45–65 seconds. Choose the 4-second option for the original speed. This setting leaves sensor and weather refresh rates unchanged.
- Turn off **Shuffle sections** to keep the grid positions fixed while the readings rotate. **Fade between readings** controls the short transition.
- **Let clicks pass through the HUD** is on by default. You can click desktop icons even where the HUD overlaps them. Turn it off to left-click a lit part of the HUD for the next reading or right-click for the tray menu.

### Run at startup

Open **Settings → Appearance** and turn on **Run at startup** to launch the HUD when you sign in to Windows. It starts off. Choose a permanent folder for the executable first.

The switch creates `Evangelion HUD.lnk` in [your Windows Startup folder](https://support.microsoft.com/en-us/windows/experience/startup-boot/configure-startup-applications-in-windows). Turning it off removes that shortcut. This setting belongs to your Windows account and stays out of the portable JSON file.

If you move the executable, turn the switch back on from its new location. If Windows has disabled the entry, check **Task Manager → Startup apps**. You can inspect the shortcut by pressing **Win + R** and entering `shell:startup`.

### Readings

**Every reading except Battery starts on**, including weather and rocket launches. An orange switch is on. Existing installations keep their saved choices. The clock and uptime have reserved positions along the bottom.

Use **Readings → Rocket launches** to show or hide the launch strip. **Launches → Show nearby launches** controls the same setting. Weather works the same way. Keep at least one system or weather reading enabled.

![Readings with Weather and Rocket launches enabled and Battery off](docs/readings.png)

| Reading | What it shows |
| --- | --- |
| CPU load and memory | Processor busy time with a 30-second peak, physical RAM used and total RAM |
| Local drives | Drive letter, volume label, percent used and free space. Each visible drive gets five seconds. Usage above 95% turns that drive's section red |
| Download and upload | Rates across active physical adapters. Three digit positions keep values steady as units change, for example `001 B/s`, `1.23 KB/s`, `12.3 MB/s` and `123 MB/s` |
| GPU load | Busiest GPU engine reported by Windows performance counters |
| Battery | Charge percentage and power source when Windows reports a battery |
| Processes and idle time | Process and thread counts, time since the last user input |
| Volume | Default output level and mute state |
| Local clock and uptime | The PC's local time and elapsed time since Windows started |

The **segment meter** shows a percentage. The **history graph** shows up to 30 recent samples. Both can change sources independently of the large digits. A source with no available data is skipped. CPU and network rates need a second sample before they appear.

With **Local drives** enabled, the HUD cycles through readable drive letters in alphabetical order. The side column shows free space. The main instrument and meter show percent used. Empty media readers, disconnected devices and network shares are skipped. Drive labels and capacity refresh every 30 seconds. **Hold layout** pauses drive rotation.

### Weather

Weather starts in **Tokyo, Japan** in **°C**. The selected city's name appears next to the temperature. The bottom line shows conditions, the day's low and high, and the highest hourly precipitation probability when available.

![Tokyo temperature on the left and the history graph above](docs/tokyo.png)

![Weather settings showing Tokyo, the location search box, unit switch and last forecast update](docs/weather.png)

1. Enter a city or postal code and click **Search**.
2. Choose the correct city and region from the results. Selecting a match turns weather on and requests that city's forecast.
3. Turn on **Use Fahrenheit** for °F. The desktop clock continues to show your computer's local time.

The HUD refreshes the forecast about every 20 minutes. If a refresh fails, it retries with increasing delays. Cached data gets an age label after 30 minutes and disappears after two hours. The local instruments keep working offline.

### Nearby launches

The launch tracker starts on, centered on Tokyo. The strip stays hidden when no launches match. You can track launches near Los Angeles while keeping the weather set to Tokyo.

1. Open **Settings → Launches**, enter a city or ZIP code, click **Search** and select a match. This turns on **Show nearby launches**. If you're upgrading, the launch location starts with your saved weather city. The two locations save independently.
2. Choose a **Search radius** from 100 to 2,000 miles. The default covers all providers within **500 miles**. Turn on **SpaceX only** to narrow the results.
3. Watch the horizontal history strip. It scrolls through nearby events in time order and shares that space with the history graph. Turn off **History graph** in Readings for a dedicated launch strip. Turn off **Hide strip when no launches match** to see an empty or offline message.

![Launch settings with a 500-mile search and all providers enabled](docs/launches.png)

| Upcoming launch | Final ten minutes |
| :---: | :---: |
| ![Launch strip with a countdown and local time](docs/launch-strip.png) | ![Red CAUTION strip and diagonal rails around a countdown](docs/launch-caution.png) |

The two launch examples use **simulated schedules**. The strip shows the provider, vehicle, mission, site and approximate straight-line distance from your selected city. **01/03** means the first of three nearby launches. Precise times use your PC's time zone. Day-only estimates show the UTC date.

| Indicator | Meaning |
| --- | --- |
| **GO** and a countdown | The schedule includes a launch time precise to the minute or second. The countdown runs locally. |
| **CAUTION** | An upcoming **GO** launch is within ten minutes. The red striped alert takes priority over the graph and other launches, even while the layout is held. |
| **TENTATIVE**, **TIME TBD** or **ON HOLD** | The time is uncertain or the launch is paused. The HUD suppresses the countdown. |
| **CACHED** | The last refresh failed or the schedule is over an hour old. Countdown and caution alerts stop until fresh data arrives. |

The feed refreshes hourly. A last-minute delay may reach the HUD after the countdown ends. Check the launch provider for live confirmation.

### Network and privacy

Weather is enabled on first run. [Open-Meteo](https://open-meteo.com/) receives the selected city's coordinates for forecasts and the text you explicitly search for. The app does not look up your physical location or send system readings. Turn off **Show local weather** to stop automatic forecast requests.

The tracker requests up to 100 upcoming launches from [Launch Library 2](https://ll.thespacedevs.com/docs) at startup and hourly while enabled. Turn off **Rocket launches** to stop these requests. Both location searches use Open-Meteo. The HUD filters the schedule on your PC without sending your city or ZIP code to the launch provider. Entries without site coordinates or at least a calendar date are skipped. Cached launch data expires two hours after the last successful refresh.

## Tray shortcuts

| Command | Effect |
| --- | --- |
| **Settings** | Open Appearance, Readings, Weather and Launches |
| **Corner** | Move the HUD to another corner of the selected display |
| **Click through** | Change whether lit areas accept clicks |
| **Behind desktop icons (experimental)** | Ask Explorer to draw desktop icons above the HUD. This enables click-through. Turn this option off if the HUD disappears |
| **Hold layout** / **Resume shuffle** | Freeze or resume placement and instrument selection. Measurements continue updating |
| **Next reading** | Advance the main instrument, including while held |
| **Hide HUD** / **Show HUD** | Hide or restore the overlay without exiting |
| **About & credits** | View data sources and third-party notices |
| **Quit** | Remove the overlay and tray icon and close the process |

Preferences are saved in `EvangelionHUD.json` beside the executable after a change. If the folder is read-only, the fallback is `%LOCALAPPDATA%\EvangelionHUD.json`. To move your settings, copy the JSON file with the executable. To reset them, quit and rename the settings file. To uninstall, turn off **Run at startup**, quit and remove the executable and its preferences.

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
| ` .\build.ps1 -Test ` | Check startup shortcuts in a test folder, all seven languages, saved preferences, placement, drive rotation, network formatting, launch alerts, forecast parsing and transparent rendering offline |
| ` .\build.ps1 -TestWeather ` | Also test Tokyo lookup and forecast retrieval over HTTPS |
| ` .\build\tests.exe --launches ` | After a test build, check parsing against The Space Devs' development feed |
| ` .\build.ps1 -Screenshots ` | Regenerate the README images in `docs` using live system readings, the Tokyo forecast and simulated launch examples. Allow about 30 seconds for history |
| ` .\dist\EvangelionHUD.exe --settings ` | Launch directly into Settings |

After a test build, start the HUD and run ` .\build\desktop-test.exe ` in the same Windows session. It checks placement and whether Windows accepts new frames. Visually check the desktop as well, especially with experimental icon placement enabled.

### How it works

- [main.cpp](src/main.cpp) runs the Win32 tray menu, single-instance host and non-activating layered overlay at the bottom of the application window stack. Optional placement behind icons uses [desktop.cpp](src/desktop.cpp) to detect Explorer's [desktop layers](https://github.com/lively-community/lively/issues/2074) and request a separate wallpaper layer through an undocumented Explorer message.
- [settings.cpp](src/settings.cpp) implements the native settings window, switches and color picker. [startup.cpp](src/startup.cpp) manages the optional per-user sign-in shortcut.
- [language.cpp](src/language.cpp) embeds the translations and checks their formatting arguments at compile time. Switching languages works offline.
- [metrics.cpp](src/metrics.cpp) collects enabled local readings on a worker thread. Most refresh once a second. Drive capacity refreshes every 30 seconds.
- [data.cpp](src/data.cpp) handles preferences, city search, weather and launch downloads. WinHTTP requests run separately from rendering.
- [launch.cpp](src/launch.cpp) filters the schedule by distance, formats local times and controls countdowns, rotation and warnings.
- [layout.cpp](src/layout.cpp) shuffles compatible slots and keeps each reading's history. [render.cpp](src/render.cpp) draws the seven-segment digits, labels and graph using GDI+ and per-pixel alpha.

The [design notes](HUD-PLAN.md) include three early concepts and ideas for future readings.

## Troubleshooting

- **No visible HUD** — Launch the executable again to restore the HUD and open Settings. Right-click the tray icon and uncheck **Behind desktop icons (experimental)** if enabled. In Appearance, choose **Primary display** and **Top left**. Enable CPU and memory in Readings. Move any windows covering that corner.
- **Missing GPU or battery** — These fields depend on Windows hardware and driver support. Try another reading if the machine has no battery or compatible GPU counters.
- **Missing characters** — Install the matching Japanese, Korean or Simplified Chinese fonts in Windows language settings. To hide just the extra captions, turn off **Decorative Japanese text** in Appearance.
- **No weather** — Check the Weather tab for status, confirm a city is selected and verify access to Open-Meteo. An offline build test does not require a network connection.
- **No launch strip** — Open **Settings → Launches** and check the nearby count. Allow up to a minute for the first download. If the count is zero, confirm the launch city, widen the radius or turn off **SpaceX only**. With matches available, choose **Resume shuffle** if the layout is held. The graph shares the strip by default.
- **Schedule unavailable** — The HUD retries in an hour. Local readings keep working. Turn off **Hide strip when no launches match** to see schedule messages on the desktop.

## Credits

Launch schedules and status data by [The Space Devs, Launch Library 2](https://thespacedevs.com/llapi).

Weather data by [Open-Meteo](https://open-meteo.com/en/docs) under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). The HUD rounds values, converts units and summarizes weather codes. City search uses [Open-Meteo geocoding](https://open-meteo.com/en/docs/geocoding-api) with data from [GeoNames](https://www.geonames.org/). Review [service terms](https://open-meteo.com/en/pricing) before commercial use.

The repository includes [picojson 1.3.0](https://github.com/kazuho/picojson/tree/v1.3.0) and its [license](third_party/picojson-LICENSE.txt). The executable embeds the notice in **About & credits**.
