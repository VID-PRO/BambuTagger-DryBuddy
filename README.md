<p align="center">
  <img src="Logo/klein.png" alt="BambuTagger" width="220">
</p>

<h1 align="center">BambuTagger-DryBuddy</h1>

<p align="center">
  <strong>Filament dryer controller for M5Stack Basic / Core (ESP32)</strong><br>
  Temperature &amp; humidity sensor &bull; heater relay/SSR &bull; fan &bull; 2.0&Prime; display &bull; 3 buttons &bull; speaker &bull; web UI &bull; MQTT / Home Assistant &bull; GitHub OTA
</p>

<p align="center">
  <a href="https://www.bambutagger.de"><img alt="BambuTagger Project" src="https://img.shields.io/badge/BambuTagger-Project-00C64D?style=flat-square"></a>
  <img alt="Platform ESP32 (M5Stack Basic)" src="https://img.shields.io/badge/Platform-ESP32%20%28M5Stack%20Basic%29-2D2D2D?style=flat-square">
  <img alt="Framework Arduino" src="https://img.shields.io/badge/Framework-Arduino-00979D?style=flat-square">
  <img alt="Web UI" src="https://img.shields.io/badge/Web_UI-Embedded%20HTML%2FCSS%2FJS-61DAFB?style=flat-square">
  <a href="https://github.com/VID-PRO/BambuTagger-DryBuddy/releases"><img alt="Release" src="https://img.shields.io/github/v/release/VID-PRO/BambuTagger-DryBuddy?style=flat-square"></a>
  <a href="LICENSE"><img alt="License AGPL-3.0" src="https://img.shields.io/badge/License-AGPL--3.0-blue?style=flat-square"></a>
  <a href="https://ko-fi.com/bambutagger"><img alt="Ko-fi" src="https://img.shields.io/badge/Ko--fi-Support-FF5E5B?style=flat-square&logo=ko-fi&logoColor=white"></a>
</p>

<p align="center">
  <a href="docs/screenshots/display.png"><img src="docs/screenshots/display.png" alt="BambuTagger-DryBuddy display showing drying status, temperature, humidity, PETG profile, remaining time and progress in the 3D-printed case" width="720"></a><br>
  <sub><b>DryBuddy display</b> – drying status, temperature/humidity, profile, remaining time, progress and Wi-Fi status in the 3D-printed case</sub>
</p>

**English** | [Deutsch](README-de.md)

> [!NOTE]
> Independent community project. Not affiliated with Bambu Lab, M5Stack or the manufacturers of heaters, relays, fans or sensors. This firmware is not a certified safety device. Heating and mains-voltage hardware require proper electrical safety measures (see [Safety](#safety)).

---

## Overview

DryBuddy turns an M5Stack Basic (the original ESP32-based 2.0&Prime; controller with three buttons and a speaker) into a local filament dryer controller for DIY drying boxes and filament dryers.

It reads a temperature/humidity sensor on the Grove port, controls a heater relay/SSR and a fan, provides a clear status screen with three-button operation and a speaker for completion/error alerts, and exposes a web UI with MQTT/Home Assistant integration and GitHub OTA updates.

**Project status:** The firmware builds cleanly with PlatformIO and fits the 2 MB OTA slot. A real-hardware test with an actual heater/fan setup is still recommended before unattended use.

---

## Features

| Area | Details |
| --- | --- |
| Controller | M5Stack Basic / Core (ESP32-D0WDQ6, 4 MB flash, 520 KB SRAM, no PSRAM) |
| Display | 2.0&Prime; 320&times;240 TFT (ILI9342C, SPI) with drying status, temperature, humidity, profile, progress and remaining time |
| Controls | Three hardware buttons (A/B/C): profile selection, start, pause/resume, stop, target temperature +/&minus;1&nbsp;&deg;C |
| Speaker | Alert melodies for drying complete and errors; button beeps; volume configurable |
| Climate sensor | Auto-detection on Grove Port A (I&sup2;C): BME280 (0x76/0x77), SHT31/SHT35, SHT40/SHT41/SHT45 (0x44/0x45), SHT21/Si7021 (0x40), AHT20/AHT21 (0x38) |
| Heater output | Relay/SSR control on GPIO26 (Grove Port B or M5-Bus), active high, fail-safe off at boot |
| Fan output | Fan control on GPIO16 (Grove Port C or M5-Bus), active high, runs during drying and for a 120 s cooldown |
| Drying profiles | Eight presets (PLA, PETG, ABS, TPU, PA, PC, ASA, PVA), name, target temperature and duration editable in the web UI |
| Web UI | Dark BambuTagger interface: overview/control, profiles, settings, live log and firmware update |
| Network | 2.4 GHz Wi-Fi, setup AP fallback with captive DNS, mDNS (`bambutagger-drybuddy.local`), ArduinoOTA and GitHub OTA |
| MQTT | Optional MQTT broker (plain TCP 1883), Home Assistant MQTT Discovery for sensors and heater/fan binary sensors, command topic |
| Safety | Sensor timeout supervision, hard over-temperature cutoff at 75&nbsp;&deg;C, latched error state, fan cooldown, 2 s minimum relay switching interval, OTA interlocks |
| Storage | Settings and profiles stored in NVS (no PSRAM required) |

---

## Hardware and wiring

### Required hardware

- **M5Stack Basic / Core** (ESP32-D0WDQ6, 4 MB flash, 2.0&Prime; 320&times;240 display, 3 buttons, speaker). The firmware uses the `m5stack-core-esp32` board definition. Core2 / CoreS3 / other ESP32 boards are not supported by this build.
- **Temperature/humidity sensor module** with 3.3 V supply and I&sup2;C pull-ups on **Grove Port A (red)** or the equivalent M5-Bus pins.
- **Heater relay / solid-state relay (SSR)** with a 3.3 V-compatible control input on **GPIO26** (Grove Port B / M5-Bus).
- **DC fan** driven through a MOSFET or relay module with flyback diode on **GPIO16** (Grove Port C / M5-Bus). Use a separate supply for the fan if it draws more than a few milliamps.
- **Hardware safety components** for the heater circuit (thermal fuse, thermostat, fuse, suitable enclosure and wiring).

### Pin assignment

| Function | M5Stack Basic connector | ESP32 GPIO | Notes |
| --- | --- | --- | --- |
| Climate sensor SDA | Grove A (red), SDA | GPIO21 | Shared M5Stack internal I&sup2;C bus; 100 kHz |
| Climate sensor SCL | Grove A (red), SCL | GPIO22 | 3.3 V sensor module only |
| Heater relay / SSR | Grove B (black), pin 2 / M5-Bus | GPIO26 | Active high, 3.3 V logic |
| Fan MOSFET / relay | Grove C (blue), pin 2 / M5-Bus | GPIO16 | Active high, 3.3 V logic |
| Display, buttons, speaker | internal | on-board | Initialised by M5Unified |

Grove port voltage: use **3.3 V logic** on GPIO26/GPIO16. If your relay/SSR or MOSFET module is active-low, change `HEATER_ACTIVE_HIGH` / `FAN_ACTIVE_HIGH` in `include/config.h` and rebuild. Never connect a heater, fan or mains load directly to a GPIO pin.

### Supported climate sensors

All sensors are detected automatically at boot and polled every second. If no sensor is found, the firmware keeps retrying, displays `No sensor found`, and refuses to start a drying cycle.

| Sensor | I&sup2;C address |
| --- | --- |
| BME280 | `0x76` or `0x77` |
| SHT31 / SHT35 | `0x44` or `0x45` |
| SHT40 / SHT41 / SHT45 | `0x44` or `0x45` |
| SHT21 / Si7021 | `0x40` |
| AHT20 / AHT21 | `0x38` |

Use a **3.3 V** sensor module. Do not connect 5 V sensor modules to the Grove port.

### Safety

> [!WARNING]
> Heating elements and 230 V mains wiring can cause fire, electric shock and serious injury. Only operate the heater through a suitable relay/SSR and a properly rated, enclosed heater assembly. Installation and modification of mains-voltage equipment must be performed by a qualified electrician. Prefer a low-voltage DC heater if possible.

The firmware provides the following software safeguards, but they are **not a substitute for certified hardware safety**:

- Heater and fan outputs are forced off during reset/boot before any other initialisation.
- The heater can only be enabled while a drying cycle is running and the sensor reading is valid and fresh.
- **Hard over-temperature cutoff at 75&nbsp;&deg;C**; target temperatures are limited to 30&ndash;70&nbsp;&deg;C.
- If the sensor reading fails or becomes stale for more than 5 seconds during drying/pause, the heater is switched off immediately and the device enters the latched **ERROR** state.
- On over-temperature or sensor error, the heater stays off and the fan runs continuously until the error is acknowledged.
- After pause, manual stop, or completion, the fan continues for a **120 s cooldown** before switching off.
- Minimum heater relay switching interval of 2 s to reduce relay wear.
- An active OTA firmware update aborts a running drying cycle for safety.
- Still required externally: thermal fuse / thermal cutoff in series with the heater, independent over-temperature protection, correctly rated fuse, fire-resistant enclosure, strain relief, and separation of mains and low-voltage wiring.

---

## Drying profiles

Eight default profiles (name up to 16 characters, target temperature and duration editable in the web UI; limits: 30&ndash;70&nbsp;&deg;C, 15&ndash;1440 min):

| Profile | Target temperature | Duration |
| --- | --- | --- |
| PLA | 45&nbsp;&deg;C | 4:00 h |
| PETG | 55&nbsp;&deg;C | 6:00 h |
| ABS | 65&nbsp;&deg;C | 6:00 h |
| TPU | 45&nbsp;&deg;C | 4:00 h |
| PA | 70&nbsp;&deg;C | 8:00 h |
| PC | 70&nbsp;&deg;C | 6:00 h |
| ASA | 65&nbsp;&deg;C | 6:00 h |
| PVA | 45&nbsp;&deg;C | 4:00 h |

The profiles are starting points. Always follow the filament manufacturer's drying recommendations and make sure the heater/box is rated for the selected temperature.

---

## Operation

### Display and buttons

The 2.0&Prime; display shows:

- current temperature and humidity (or `--.-` / `No sensor found`)
- selected profile, target temperature and duration
- large state badge (`READY`, `DRYING`, `PAUSED`, `COOLING`, `DONE`, `ERROR`)
- progress bar, remaining time, heater/fan state and live status/error line
- Wi-Fi signal icon in the top-right header (signal strength when connected, crossed out when disconnected)
- rejected actions (e.g. starting without a sensor or while already running) shown as a temporary error message above the button hints, scrolling if the text is long
- button hints for the current state

Button functions:

| State | Button A | Button B | Button C |
| --- | --- | --- | --- |
| `READY` | previous profile | start drying | next profile |
| `DRYING` | target &minus;1&nbsp;&deg;C | short press: pause; hold &ge;1.5 s: stop | target +1&nbsp;&deg;C |
| `PAUSED` | target &minus;1&nbsp;&deg;C | short press: resume; hold &ge;1.5 s: stop | target +1&nbsp;&deg;C |
| `COOLING` | &mdash; | &mdash; | &mdash; |
| `DONE` | acknowledge + previous profile | acknowledge (return to `READY`) | acknowledge + next profile |
| `ERROR` | &mdash; | acknowledge error (return to `READY`) | &mdash; |

After starting, the heater is controlled with a hysteresis of &minus;0.8&nbsp;&deg;C / +0.3&nbsp;&deg;C around the target temperature.

**Screensaver:** After 5 minutes without input the backlight dims to 20 %, after 10 minutes the display turns off. A button press wakes the display and is consumed without triggering the button action. Both timeouts can be configured in the web UI (0 = never); an active OTA update keeps the display awake.

### First setup (web UI)

1. On first boot (or if no Wi-Fi is configured), DryBuddy creates the setup access point **`BambuTagger-DryBuddy`** with password **`987654321`**. Open **http://192.168.4.1/**.
2. Open **Settings**, select or enter your 2.4 GHz Wi-Fi credentials, and optionally configure an MQTT broker.
3. Save &amp; restart. After connecting, the device is reachable at `http://bambutagger-drybuddy.local/` or its DHCP IP address. If the configured Wi-Fi is unavailable for 15 seconds, the setup AP is opened again.
4. Open **Profiles** and adjust target temperature/duration if needed.
5. Connect the sensor, heater and fan, then test carefully without filament first (observe temperature and switching behavior).

### Web UI pages

- **Overview:** status, big temperature/humidity cards, heater/fan pills, profile selector, progress, start/pause/resume/stop/acknowledge, target &plusmn;1&nbsp;&deg;C, live log.
- **Profiles:** edit name, target temperature and duration for all eight profiles.
- **Settings:** Wi-Fi scan and credentials, MQTT broker settings, Home Assistant discovery prefix, speaker volume, sound test, screensaver timeouts (dim/sleep, 0 = never), reboot.
- **Firmware:** system information, GitHub OTA check/update with progress and SHA-256 verification.

<p align="center">
  <a href="docs/screenshots/web-overview.png"><img src="docs/screenshots/web-overview.png" alt="BambuTagger-DryBuddy web UI overview with status, temperature/humidity, heater/fan and drying progress" width="760"></a><br>
  <sub><b>Web UI → Overview</b> – status, temperature/humidity, heater/fan and drying progress</sub>
</p>

---

## MQTT and Home Assistant

Configure the broker in the web UI under **Settings &rarr; MQTT / Home Assistant**. MQTT uses plain TCP (default port 1883, no TLS). Leave the broker host empty to disable MQTT.

Topics use the device suffix `mac6` (last 24 bits of the ESP32 MAC, lower-case hex):

| Topic | Direction | Payload / meaning |
| --- | --- | --- |
| `drybuddy/<mac6>/availability` | out | `online` / `offline` (LWT, retained) |
| `drybuddy/<mac6>/temperature` | out | temperature in &deg;C |
| `drybuddy/<mac6>/humidity` | out | relative humidity in % |
| `drybuddy/<mac6>/target_temperature` | out | active target temperature in &deg;C |
| `drybuddy/<mac6>/remaining_s` | out | remaining drying time in seconds |
| `drybuddy/<mac6>/mode` | out | `idle`, `running`, `paused`, `cooldown`, `done`, `error` |
| `drybuddy/<mac6>/profile` | out | current profile name (default: `PLA` &hellip; `PVA`) |
| `drybuddy/<mac6>/heater` | out | `ON` / `OFF` |
| `drybuddy/<mac6>/fan` | out | `ON` / `OFF` |
| `drybuddy/<mac6>/error` | out | current error text (empty when none) |
| `drybuddy/<mac6>/command` | in | plain-text commands (see below) |

Command payloads:

- `start` &ndash; start current profile
- `start 0` &ndash; `start 7` &ndash; start with profile index 0&ndash;7
- `pause`, `resume`, `stop`, `ack`
- `profile 0` &ndash; `profile 7` &ndash; select profile while idle/done
- `temp 55` &ndash; set target temperature while running/paused (clamped to 30&ndash;70&nbsp;&deg;C)

Home Assistant MQTT Discovery publishes sensors for temperature, humidity, target temperature, remaining time, mode, profile and error, plus binary sensors for heater and fan. The discovery topic prefix defaults to `homeassistant` and can be changed in the settings.

---

## Flashing

### PlatformIO (development)

```bash
pio run -e m5stack-basic -t upload
```

Requires PlatformIO with `espressif32@6.8.0`. Copy `include/secrets.example.h` to `include/secrets.h` if you want to preconfigure Wi-Fi or the ArduinoOTA password at build time (optional; runtime configuration via the web UI is preferred).

### Factory image (release)

Download `BambuTagger-DryBuddy.bin` from the GitHub releases and flash it at address `0x0` with esptool:

```bash
python -m esptool --chip esp32 write-flash 0x0 BambuTagger-DryBuddy.bin
```

The M5Stack Basic uses a CP2104 USB-to-UART bridge. Select the matching COM port; if flashing fails, hold the reset button while connecting or use a known-good USB data cable.

### GitHub OTA

Open **Firmware** in the web UI and click **Check for update**. The device fetches `firmware.json` and `firmware.bin` from the latest GitHub release, verifies the SHA-256 checksum and writes the app image to the inactive OTA slot. A running drying cycle is rejected for OTA updates and the firmware also aborts heating if an update starts unexpectedly. OTA progress (percentage, progress bar and target version) is shown on the M5Stack display for the entire update, whether it was started from the web UI, GitHub OTA or ArduinoOTA.

The ArduinoOTA password defaults to `drybuddy`; change `OTA_PASSWORD` in `include/secrets.h` or `include/config.h` before use.

---

## Web API

The built-in web server exposes a JSON API used by the UI:

| Endpoint | Method | Description |
| --- | --- | --- |
| `/api/status` | GET | full device, sensor, dryer, profile and MQTT status |
| `/api/control` | POST | `{ "action": "start" \| "pause" \| "resume" \| "stop" \| "ack" \| "select" \| "adjust_target" \| "set_target", ... }` |
| `/api/profiles` | GET/POST | read or replace the eight profiles (name, target temperature, duration) |
| `/api/settings` | GET/POST | Wi-Fi, MQTT, discovery prefix, volume, screensaver timeouts (`dim_timeout_min`, `sleep_timeout_min`) |
| `/api/wifi/scan` | POST | scan 2.4 GHz networks |
| `/api/audio/test` | POST | play a test sound |
| `/api/reboot` | POST | restart the device |
| `/api/log` | GET | recent RAM log lines |
| `/api/ota/status` | GET | OTA state, version and progress |
| `/api/ota/check` | POST | check latest GitHub release |
| `/api/ota/update` | POST | install latest firmware |

---

## Repository structure

```text
include/
  config.h              pins, limits, defaults
  secrets.example.h     optional compile-time credentials template
  build_version.h       generated from git tags / release version
src/
  main.cpp              setup and main loop
  sensors.cpp/.h        I2C auto-detection and climate sensor drivers
  dryer.cpp/.h          state machine, heating/fan control, safety logic
  ui.cpp/.h             M5Stack display and button handling
  audio.cpp/.h          speaker alert task
  settings.cpp/.h       NVS persistence
  wifi_portal.cpp/.h    station connection and setup AP fallback
  mqtt_bridge.cpp/.h    MQTT client and Home Assistant discovery
  web_server.cpp/.h     JSON API and embedded web UI server
  ota.cpp/.h            GitHub OTA updater
  log.cpp/.h            RAM event log
  web_assets.cpp/.h     generated embedded web/index.html and icons
web/
  index.html            web UI source (embedded by scripts/embed_web.py)
scripts/
  version.py            injects git tag/release version
  embed_web.py          embeds web UI and logo icons
  make_manifest.py      creates dist/firmware.json for OTA
  export_readme_pdf.py  exports README.md/README-de.md to PDFs
partitions.csv          4 MB flash layout with two 0x1F0000 OTA slots
platformio.ini          PlatformIO build definition
```

### Rebuild docs/assets

```bash
python scripts/embed_web.py
python scripts/export_readme_pdf.py --lang en
python scripts/export_readme_pdf.py --lang de
```

The release workflow verifies that `src/web_assets.cpp` is up to date before building.

---

## License

[AGPL-3.0](LICENSE) &ndash; see the repository license file. The bundled BambuTagger logos are part of the BambuTagger project.

---

<p align="center">
  <sub><a href="https://www.bambutagger.de">bambutagger.de</a> · <a href="https://ko-fi.com/bambutagger">Support on Ko-fi</a></sub>
</p>
