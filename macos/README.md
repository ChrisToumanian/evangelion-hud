# NORAD@home on macOS

The `feature/macos` branch is a test port for macOS 13 or later. The universal app includes Apple silicon and Intel code. The Windows release continues to come from `main`.

## Try a build

1. Sign in to GitHub and open [Mac test builds](https://github.com/ChrisToumanian/norad-at-home/actions/workflows/mac.yml?query=branch%3Afeature%2Fmacos). Choose a successful run and download **NORAD-at-home-mac** under **Artifacts**. The builds expire after 14 days.
2. Expand the download, then open the inner `NORAD-at-home-mac.zip`. Move **NORAD@home.app** into Applications. The previews and checksum can stay in Downloads.
3. Open the app and look for **N@** in the menu bar. The widget starts near the upper-left corner. It allows clicks to pass through to the desktop. Use the menu bar to make changes or quit.

Test builds use an ad hoc signature. They do not yet have an Apple Developer ID signature or Apple notarization. macOS may decline to open the download. You can build a copy from source below. See [Apple’s guidance on downloaded apps](https://support.apple.com/en-us/102445) before deciding whether to open a downloaded build.

## First things to try

- Choose **Skin** to switch between Default, Evangelion, Polar, Techtronic, Frutiger Aero, Amp and Jet. Each skin starts with its own primary color.
- Choose **Settings → Location** to change Tokyo. Feeds use the selected city. The clock follows the computer’s time zone unless you enable UTC.
- Choose an operating mode, adjust **Readings** and try **Lock readings**. Auto restores the original selection. **Settings → Appearance** controls size, corner, brightness, display and grid dimensions.
- Turn on **Full size map** to give the map the entire widget below its top strips. Give the first feeds time to arrive. The map uses the same coverage and provider limits as the Windows build.
- Select **Start screen saver**. Move the pointer or press a key to return. This is an in-app display. It cannot lock your Mac or replace the system screen saver.
- Quit and reopen the app to check the saved settings. **Open at login** is optional and may require approval in System Settings.

The widget starts live requests for enabled readings, including alerts and upcoming views. The network adapter reading can query a public IP service. Turn off **Settings → Show public IP** before sharing your desktop if you want to keep that address private. See the [reading directory](../READINGS.md) for sources.

## Mac coverage

The two builds share the C++ map projections, astronomical calculations, skin files, feed parsers, screen saver effects and layout engine. macOS uses AppKit with Core Graphics and Core Text. Installed fonts, text metrics and some menu labels differ. The Mac controls are grouped in the menu bar.

The Mac samples CPU, estimated memory usage, local volumes, transfer rates, process activity, idle time, battery, output volume and system information where available. Some audio devices have no software volume control. Process statistics are limited to information macOS makes available.

The Mac build currently skips GPU utilization, native temperature and fan sensors, disk throughput, ping, the audio spectrum, Now Playing and direct smart plug polling. Power and energy readings, GPU memory, drive health and local AI statistics can use the [optional CSV feeds](../INSTRUMENTS.md). The app does not request administrator access for sensors.

Settings and caches live in `~/Library/Application Support/NORAD@home/`. Put edited skin JSON in its `Skins` subfolder and optional data files in `HUD-sources`. Relaunch to load skin changes. Editing files inside the app bundle invalidates its signature.

## Build and verify

Install the [Apple Command Line Tools](https://developer.apple.com/documentation/xcode/installing-the-command-line-tools) if needed with `xcode-select --install`. A recent Xcode toolchain with the macOS SDK works too. No third-party package manager is needed.

```sh
git clone --branch feature/macos --single-branch https://github.com/ChrisToumanian/norad-at-home.git
cd norad-at-home
bash macos/build.sh --test
open build/NORAD@home.app
```

The build verifies the architectures and local code signature, writes a ZIP and checksum into `build/`, and renders transparent and desktop previews in `build/previews/`. The aircraft and graph history in the previews are fixtures. Production uses the configured providers.

The CI window test opens and dismisses the full-screen view. Run it manually with `build/NORAD@home.app/Contents/MacOS/NORAD --smoke` after quitting the app. The optional `--check-weather` argument requests one forecast for Tokyo.

## Where to contribute

| File | Responsibility |
| --- | --- |
| [main.mm](main.mm) | Menu, click-through window, screen selection and full-screen input |
| [engine.hpp](engine.hpp) | Background scheduling, sample collection and frame delivery |
| [metrics.mm](metrics.mm) | Native host and process statistics |
| [platform.mm](platform.mm) | Time zones, preferences, bundled resources, HTTPS and sound |
| [quartz.hpp](quartz.hpp) and [text.mm](text.mm) | Core Graphics drawing and Core Text labels for the shared painters |
| [preview.mm](preview.mm) | Repeatable rendering and data checks |
| [Shared sources](../src) | Reading definitions, layout, map, animation, screensaver and skin parsing |

Keep layout and feed changes in the shared sources when possible. Use the platform files for operating system calls. Run `./build.ps1 -Test` on Windows and `bash macos/build.sh --test` on macOS before merging changes to shared code.
