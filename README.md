# Dagglimt ESP32

A Swedish-language dashboard for the NM-EPD-420. The ESP32-S3 displays the next three entries from a Dagglimt calendar, highlights birthdays and shows weather and Finnish electricity prices. It wakes around each quarter-hour, refreshes the 400 × 300 tri-colour panel and returns to deep sleep.

## Hardware

The firmware targets the GDEY042Z98 panel with PSRAM. Check the wiring before using this build on any other board.

| Function | GPIO |
| --- | --- |
| SPI clock / MOSI | 2 / 1 |
| Display CS / DC | 46 / 4 |
| Display reset / busy | 5 / 6 |
| Setup button | 45 |
| External wake | 0 |

## Build

Open the folder in VS Code with PlatformIO or use PlatformIO Core. Run `pio run -e panel` to compile with the Arduino framework. The build produces `.pio/build/panel/firmware.bin`. Flashing is a separate step. Keep an original device backup privately before replacing firmware.

## Configure

1. Run a Dagglimt server on a trusted network. The panel reads `GET /api/events?days=14&birthdays=1&from=YYYY-MM-DD` over local HTTP. The server must be reachable from the display. Keep the calendar endpoint off the public internet.
2. On first boot, connect to the temporary Wi-Fi network shown on the panel. Open the displayed address, enter a 2.4 GHz network and supply the server as a hostname or IPv4 address with an optional port, for example `calendar.local:3001`. Omit the URL scheme and path.
3. Hold USER while pressing RESET to reconfigure. The portal stays open for ten minutes. Settings are saved in device preferences. Keep flash dumps and photos of the setup screen private.

The example weather location is Helsinki. To change it, copy the four definitions from [config.h](include/config.h) to `include/local.h`, edit the values and rebuild. The local header is ignored by Git. DEFAULT_SERVER is used for USB setup and as a fallback. A saved address takes precedence.

## Data flow

The calendar stays on the local network. Open-Meteo receives the configured weather coordinates. Pörssisähkö provides quarter-hour prices. Time comes from NTP with Finnish daylight saving rules. [roots.h](src/roots.h) contains public CA certificates for HTTPS. If a provider changes its certificate chain, check the trust roots before rebuilding.

This repository contains source and build settings. To restore a device, supply your own local configuration and Wi-Fi credentials. It does not contain a device memory image.

## Windows build paths

The ESP32 compiler expands a large set of include directories. If Windows reports a CreateProcess error while compiling main.cpp, use short paths for both the project and the PlatformIO core. For example, from a short project folder in PowerShell, run the following in a fresh shell. A new core directory downloads its own tools on first use.

```powershell
$env:PLATFORMIO_CORE_DIR = 'C:\pio'
pio run -e panel
```
