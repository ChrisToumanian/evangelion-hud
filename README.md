# Evangelion HUD

Evangelion HUD is a portable Windows desktop widget inspired by the anime *Neon Genesis Evangelion*. It sits behind your windows, lets the wallpaper show through and rearranges individual readings at a pace you choose. The clock stays put.

| Processor and network activity | Weather in Tokyo |
| :---: | :---: |
| ![HUD showing CPU load, RAM, drive space, transfer rates and history](docs/windshield.png) | ![The same HUD with the columns swapped, Tokyo temperature on the left and the history graph above](docs/tokyo.png) |

These captures use a dark backdrop for readability. On the desktop, the spaces around and between the instruments are transparent.

## Start here

1. On **64-bit Windows 10 or 11**, put `EvangelionHUD.exe` in a folder you can write to. If you downloaded the source code, [build it first](#build-from-source).
2. Double-click the executable. There is no installer. Look in the **upper-left corner of your desktop**. Minimize any windows covering it.
3. Find the **orange bars** in the Windows notification area near the clock. If the icon is hidden, open the up-arrow menu. Right-click the icon and choose **Settings**. You can also left-click the icon or launch the executable again.
4. Pick your layout, readings and weather location. Changes take effect immediately. **Done** closes Settings and leaves the HUD running.
5. To exit, right-click the tray icon and choose **Quit**.

## Reading the display

The orange bracket marks the main reading. The four smaller readings can swap places, and the graph and meter can trade rows. Each section has its own label, so a graph marked **CPU / 30s** still shows processor history while the main reading shows the weather.

The clock ticks once per second. Between layout changes, the main reading, side values, meter and graph update at slightly different times over the next 0.8 seconds. The HUD samples the sensors once and skips sections that haven't changed.

To watch one reading, right-click the tray icon and choose **Hold layout**. Use **Next reading** until the one you want appears. The numbers keep updating. Choose **Resume shuffle** to restart rotation.

## Customize the HUD

### Appearance

Click the color swatch to replace the orange primary color. **Reset** restores `#FF871C`. The blue guides, green status indicator and red clock keep their own colors. Brightness only affects the overlay.

![Appearance settings with the orange color picker, brightness, monitor, corner, 400 px size, edge margin and a 20-second switching pace](docs/appearance.png)

- Choose a monitor and one of four corners. The margin is measured from the usable desktop, clear of the taskbar.
- The default **125%** size is **400 × 400** logical pixels. Windows display scaling applies on top of that. If you've saved a different size, choose **125% · 400 px** under **HUD size** to return to the default.
- **Switching pace** controls four independent timers. Choose an average grid shuffle interval from 4 seconds to 5 minutes. The default is about **20 seconds**. At this pace the main reading changes about every 25–35 seconds, the meter every 40–60 seconds and the graph every 45–65 seconds. Choose the 4-second option for the original speed. This setting leaves sensor and weather refresh rates unchanged.
- Turn off **Shuffle sections** to keep the grid positions fixed while the readings rotate. **Fade between readings** controls the short transition.
- **Let clicks pass through the HUD** is on by default. You can click desktop icons even where the HUD overlaps them. Turn it off to left-click a lit part of the HUD for the next reading or right-click for the tray menu. The HUD stays behind other applications either way.

### Readings

Turn switches on to include readings in the rotation. An orange switch is on. Keep at least one reading enabled. The clock and uptime have reserved positions along the bottom.

![Readings settings with separate switches for twelve readings, the segmented meter and the history graph](docs/readings.png)

| Reading | What it shows |
| --- | --- |
| CPU load and memory | Processor busy time with a 30-second peak, physical RAM used and total RAM |
| System drive | Space used as a percentage and free space on the Windows drive |
| Download and upload | Transfer rates across active physical adapters, in bytes per second |
| GPU load | Busiest GPU engine reported by Windows performance counters |
| Battery | Charge percentage and power source when Windows reports a battery |
| Processes and idle time | Process and thread counts, time since the last user input |
| Volume | Default output level and mute state |
| Local clock and uptime | The PC's local time and elapsed time since Windows started |

The **segment meter** shows a percentage. The **history graph** shows up to 30 recent samples. Both can change sources independently of the large digits. A source with no available data is skipped. CPU and network rates need a second sample before they appear.

### Weather

Weather starts in **Tokyo, Japan** in **°C**. The selected city's name appears next to the temperature. The bottom line shows conditions, the day's low and high, and the highest hourly precipitation probability when available.

![Weather settings showing Tokyo, the location search box, unit switch and last forecast update](docs/weather.png)

1. Enter a city or postal code and click **Search**.
2. Choose the correct city and region from the results. Selecting a match turns weather on and requests that city's forecast.
3. Turn on **Use Fahrenheit** for °F. The desktop clock continues to show your computer's local time.

The HUD refreshes the forecast about every 20 minutes. If a refresh fails, it retries with increasing delays. Cached data gets an age label after 30 minutes and disappears after two hours. The local instruments keep working offline.

### Network and privacy

Weather is enabled on first run. [Open-Meteo](https://open-meteo.com/) receives the selected city's coordinates for forecasts and the text you explicitly search for. The app does not look up your physical location or send system readings. Turn off **Show local weather** to stop automatic forecast requests.

## Tray shortcuts

| Command | Effect |
| --- | --- |
| **Settings** | Open the three settings tabs |
| **Corner** | Move the HUD to another corner of the selected display |
| **Click through** | Change whether lit areas accept clicks |
| **Behind desktop icons (experimental)** | Ask Explorer to draw desktop icons above the HUD. This enables click-through. Turn this option off if the HUD disappears |
| **Hold layout** / **Resume shuffle** | Freeze or resume placement and instrument selection. Measurements continue updating |
| **Next reading** | Advance the main instrument, including while held |
| **Hide HUD** / **Show HUD** | Hide or restore the overlay without exiting |
| **About & credits** | View data sources and third-party notices |
| **Quit** | Remove the overlay and tray icon and close the process |

Preferences are saved in `EvangelionHUD.json` beside the executable after a change. If the folder is read-only, the fallback is `%LOCALAPPDATA%\EvangelionHUD.json`. To move your settings, copy the JSON file with the executable. To reset them, quit and rename the settings file. To uninstall, quit and remove the executable and its preferences.

## Build from source

Use PowerShell and a **64-bit MinGW-w64 GCC toolchain with POSIX threads**. The build was tested with GCC 12.2. Put the toolchain's `bin` folder on `PATH` so that `g++`, `windres` and `objdump` are available. Run these commands in the project root.

```powershell
.\build.ps1 -Test
.\dist\EvangelionHUD.exe
```

The build script compiles the manifest, icon and credits with `windres`, compiles the C++17 sources with size optimization, then links a Windows GUI executable with the MinGW runtimes linked statically. It checks the imported libraries and places the portable executable in `dist`. Intermediate objects go in `build`. Both folders are ignored by Git. Quit a running copy in `dist` before rebuilding.

| Command | Purpose |
| --- | --- |
| ` .\build.ps1 ` | Build without tests |
| ` .\build.ps1 -Test ` | Check settings persistence, placement, sampling, layout changes, forecast parsing and transparent rendering offline |
| ` .\build.ps1 -TestWeather ` | Also test Tokyo lookup and forecast retrieval over HTTPS |
| ` .\build.ps1 -Screenshots ` | Regenerate the five README images in `docs` using live system readings and the Tokyo forecast. Allow about 30 seconds for history |
| ` .\dist\EvangelionHUD.exe --settings ` | Launch directly into Settings |

After a test build, start the HUD and run ` .\build\desktop-test.exe ` in the same Windows session. It checks placement and whether Windows accepts new frames. Visually check the desktop as well, especially with experimental icon placement enabled.

### How it works

- [main.cpp](src/main.cpp) runs the Win32 tray menu, single-instance host and non-activating layered overlay at the bottom of the application window stack. Optional placement behind icons uses [desktop.cpp](src/desktop.cpp) to detect Explorer's [desktop layers](https://github.com/lively-community/lively/issues/2074) and request a separate wallpaper layer through an undocumented Explorer message.
- [settings.cpp](src/settings.cpp) implements the native settings window, switches and color picker.
- [metrics.cpp](src/metrics.cpp) collects enabled local readings on a worker thread. Most refresh once a second. Drive capacity refreshes every 30 seconds.
- [data.cpp](src/data.cpp) handles preferences, city search and weather. WinHTTP requests run separately from rendering.
- [layout.cpp](src/layout.cpp) shuffles compatible slots and keeps each reading's history. [render.cpp](src/render.cpp) draws the seven-segment digits, labels and graph using GDI+ and per-pixel alpha.

The [design notes](HUD-PLAN.md) include three early concepts and ideas for future readings.

## Troubleshooting

- **No visible HUD** — Launch the executable again to restore the HUD and open Settings. Right-click the tray icon and uncheck **Behind desktop icons (experimental)** if enabled. In Appearance, choose **Primary display** and **Top left**. Enable CPU and memory in Readings. Move any windows covering that corner.
- **Missing GPU or battery** — These fields depend on Windows hardware and driver support. Try another reading if the machine has no battery or compatible GPU counters.
- **Missing Japanese characters** — Install Japanese supplemental fonts through Windows language settings. Numeric readings and English labels remain available.
- **No weather** — Check the Weather tab for status, confirm a city is selected and verify access to Open-Meteo. An offline build test does not require a network connection.

## Credits

Weather data by [Open-Meteo](https://open-meteo.com/en/docs) under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). The HUD rounds values, converts units and summarizes weather codes. City search uses [Open-Meteo geocoding](https://open-meteo.com/en/docs/geocoding-api) with data from [GeoNames](https://www.geonames.org/). Review [service terms](https://open-meteo.com/en/pricing) before commercial use.

The repository includes [picojson 1.3.0](https://github.com/kazuho/picojson/tree/v1.3.0) and its [license](third_party/picojson-LICENSE.txt). The executable embeds the notice in **About & credits**.
