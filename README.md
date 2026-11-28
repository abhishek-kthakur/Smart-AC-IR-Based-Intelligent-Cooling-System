# Smart AC – IR Based Intelligent Cooling System

[![CI](https://github.com/abhishek-kthakur/Smart-AC-IR-Based-Intelligent-Cooling-System/actions/workflows/ci.yml/badge.svg)](https://github.com/abhishek-kthakur/Smart-AC-IR-Based-Intelligent-Cooling-System/actions/workflows/ci.yml)
![Firmware](https://img.shields.io/badge/firmware-ESP32%20%7C%20Arduino%20IDE-orange)
![App](https://img.shields.io/badge/app-Expo%2058%20%7C%20TypeScript-blue)
![License](https://img.shields.io/badge/license-MIT-green)

This project turns any conventional, remote-controlled air conditioner into a smart, energy-efficient appliance, with no changes to the AC itself.

An **ESP32** learns to "speak" the AC remote's infrared language. It measures the room with a **DHT11** sensor and keeps time with a battery-backed **DS3231** clock. A **React Native (Expo)** app controls it over Wi-Fi: manually, on timers, or automatically based on the room temperature. Everything runs locally, with no cloud service.

Built for a **Blue Star** split AC under the ELITE Project Scheme, Department of Electronics, Acharya Narendra Dev College, University of Delhi (2025).

<p align="center">
  <img src="docs/images/v1-breadboard.jpg" alt="Breadboard prototype: ESP32, DS3231 RTC, DHT11 and IR LED module" width="62%">
</p>
<p align="center"><em>The 2025 prototype: ESP32 DevKit, DS3231 RTC, DHT11 and an IR LED transmitter on a breadboard.</em></p>

---

## Contents

- [What it does](#what-it-does)
- [How it works](#how-it-works)
- [Hardware](#hardware)
- [The mobile app](#the-mobile-app)
- [Cracking the AC remote](#cracking-the-ac-remote)
- [Getting started](#getting-started)
- [Project status](#project-status)
- [Repository layout](#repository-layout) · [Documentation](#documentation) · [Team](#team)

## What it does

| Feature | Details |
|---|---|
| **Remote control** | Power, mode (cool / fan / dry / auto), fan speed, swing and temperature from the phone |
| **Live climate** | Room temperature and humidity every 3 s, with sensor-fault detection |
| **Automatic cooling** | When the room goes above a threshold (e.g. 28 °C), the ESP32 sets the AC to a target (e.g. 22 °C). Hysteresis and a 10-minute cooldown prevent command spam. Runs on the device, so it works with the phone off |
| **Timers** | ON/OFF timers per weekday, with an optional temperature. Stored on the ESP32 and run from the battery-backed RTC, so they survive power cuts and work without internet |
| **Zero-config setup** | Captive-portal Wi-Fi setup, `smartac-xxxxxx.local` name, auto-generated API key |
| **Secure by default** | Every API call needs the device's API key; the app keeps keys in the phone's secure keystore |
| **Maintainable** | Over-the-air firmware updates, event log, factory reset, watchdogs, versioned REST API, CI and unit tests |

## How it works

```mermaid
flowchart LR
  subgraph Phone["📱 Mobile app (Expo / TypeScript)"]
    UI[Screens] --> Client[Typed REST client]
  end
  subgraph ESP32["ESP32 controller"]
    API[REST API /api/v1<br/>API-key auth] --> IR[IR controller]
    Sensor[DHT11<br/>temp + humidity] --> Auto[Auto-cooling<br/>state machine]
    Clock[DS3231 RTC + NTP] --> Timers[Timer runner]
    Auto --> IR
    Timers --> IR
    IR --> TX[38 kHz carrier<br/>LEDC PWM]
  end
  Client -- "HTTP over home Wi-Fi" --> API
  TX -- "2N2222 → IR LED, 940 nm" --> AC[(❄️ Blue Star AC)]
```

1. **The app** sends a JSON request such as `POST /api/v1/ir/send {"code":"poweron"}` with the device's API key.
2. **The ESP32** checks the key, looks up the captured raw frame for `poweron` (161 pulse timings), and plays it back.
3. **The IR transmitter** uses the ESP32's LEDC hardware to generate a 38 kHz carrier and switches it on and off for each pulse. A 2N2222 transistor drives the IR LED at about 75 mA, for a range of several metres.
4. **The AC** receives exactly the same light pattern its own remote sends, and responds.

Meanwhile the ESP32 reads the room every 3 s, runs the auto-cooling logic every second, and fires timers on time.

👉 Full walkthrough with every timing, state and boot step: **[docs/HOW_IT_WORKS.md](docs/HOW_IT_WORKS.md)**

## Hardware

<p align="center">
  <img src="docs/images/wiring.svg" alt="Wiring diagram" width="90%">
</p>

| Part | Purpose | ESP32 pin |
|---|---|---|
| ESP32 DevKit v1 | Controller: Wi-Fi, web server, IR timing | — |
| IR LED 940 nm + 2N2222 + 1 kΩ + 47 Ω | Transmits the AC's IR codes | GPIO 4 |
| DHT11 | Room temperature and humidity | GPIO 27 |
| DS3231 RTC + CR2032 | Keeps time across power cuts, for timers | GPIO 21 (SDA), 22 (SCL) |
| TP4056 + 18650 + 5 V boost (or USB 5 V) | Power, with battery backup | VIN |
| Arduino Uno + TSOP1838 *(only for capturing codes)* | Records the remote's IR signals | — |

Bill of materials, LED-current calculation, power system, placement tips and hardware tests: **[docs/HARDWARE.md](docs/HARDWARE.md)**

<details>
<summary>Original 2025 circuit diagram (Fritzing)</summary>
<p align="center"><img src="docs/images/v1-fritzing.png" alt="Original Fritzing circuit diagram" width="60%"></p>
</details>

## The mobile app

The 2025 app, as demonstrated in the project report:

<p align="center">
  <img src="docs/images/v1-app-home.png" alt="Home screen" width="23%">
  <img src="docs/images/v1-app-devices.png" alt="Devices screen" width="23%">
  <img src="docs/images/v1-app-control.png" alt="Device control screen" width="23%">
  <img src="docs/images/v1-app-timers.png" alt="Alarm timers screen" width="23%">
</p>
<p align="center"><em>Home · Devices · Device control (auto/manual, mode, fan, temperature) · ON/OFF timers</em></p>

For v2 the app was rewritten in **TypeScript with Expo Router**. It has the same flows (devices, control, timers) and adds a device-info and activity-log screen. API keys are stored in the OS keystore, buttons are disabled automatically for IR codes the device doesn't have, and polling pauses when the app is in the background. Details: **[docs/APP.md](docs/APP.md)**

## Cracking the AC remote

AC remotes don't send simple "button" codes like TV remotes. **Every press sends the remote's entire state.** The team captured the Blue Star remote with an Arduino Uno and a TSOP1838 receiver:

<p align="center"><img src="docs/images/ir-capture-uno.png" alt="Arduino Uno + TSOP1838 capture setup" width="55%"></p>

Decoding the captures showed the protocol's structure:

- 38 kHz carrier, pulse-distance coding: **mark ≈ 950 µs**, space **≈ 600 µs = 0**, **≈ 2600 µs = 1**
- **No header**, 80 bits = **10 bytes** per frame, frame length 170–185 ms
- Byte 0 is always `0xCC` (device ID), byte 1 holds mode and fan speed, byte 2 holds power and swing, and byte 9 is a custom checksum

11 codes are captured: power on/off, 4 modes, 3 fan speeds and swing on/off. The full byte table and the capture procedure are in **[docs/IR_CODES.md](docs/IR_CODES.md)**. [`tools/ir_tools.py`](tools/ir_tools.py) converts, validates, decodes, diffs and uploads codes.

## Getting started

1. **Wire the hardware:** [docs/HARDWARE.md](docs/HARDWARE.md)
2. **Flash the firmware** with the Arduino IDE: install the ESP32 core and 5 libraries, open `firmware/SmartAC/SmartAC.ino`, choose *ESP32 Dev Module* + *Minimal SPIFFS*, and click Upload. The IR codes are built in. Note the API key printed in the Serial Monitor (115200 baud). Step by step: [docs/FIRMWARE.md](docs/FIRMWARE.md)
3. **Connect it to Wi-Fi:** join the `SmartAC-Setup-xxxxxx` hotspot from your phone and pick your network.
4. **Check it:** `curl http://<device-ip>/api/v1/health`
5. **Run the app:**
   ```bash
   cd app && npm ci && npx expo start
   ```
   Tap **Add Device** and enter the IP address and API key.

## Project status

| Part | Status |
|---|---|
| **v1 prototype (2025)** | ✅ Built on a breadboard, IR codes captured from the Blue Star remote, app demonstrated; submitted and certified under the ELITE scheme |
| **v2 firmware** | ✅ Rebuilt from scratch (the v1 source was lost): modular, 15 unit tests, compiles in CI for ESP32 core 2.0.17 |
| **v2 app** | ✅ Rewritten in TypeScript; type-checked, linted and unit-tested in CI |
| **IR tools** | ✅ 9 tests; all 11 captured codes validate |
| **v2 on real hardware** | ⏳ Not yet re-tested on the physical device. The v2 firmware replays the same captured frames as v1 |
| **Temperature codes** | ❌ `temp_16` … `temp_30` still need capturing. Until then, auto mode and timers fall back to `poweron` |

What's planned next: [docs/ROADMAP.md](docs/ROADMAP.md). Version history: [CHANGELOG.md](CHANGELOG.md)

## Repository layout

```
firmware/
  SmartAC/             Arduino sketch (open SmartAC.ino)
    data/irCodes.json  captured IR codes (built into the firmware via default_ir_codes.h)
  tests/               PC unit tests for the hardware-independent logic
app/                   mobile app (Expo SDK 58, Expo Router, TypeScript)
tools/                 ir_tools.py, Uno capture sketch, raw Blue Star captures
docs/                  guides, API spec (OpenAPI) and images
```

## Documentation

| Guide | What's inside |
|---|---|
| [How it works](docs/HOW_IT_WORKS.md) | one command traced from phone to AC; auto mode, timers and boot sequence |
| [Architecture](docs/ARCHITECTURE.md) | modules, design decisions, main loop, stored data |
| [Hardware](docs/HARDWARE.md) | BOM, wiring, LED current, power system, placement, tests |
| [Firmware](docs/FIRMWARE.md) | Arduino IDE setup, flashing, Wi-Fi setup, OTA, configuration, troubleshooting |
| [IR codes](docs/IR_CODES.md) | capturing codes, Blue Star protocol analysis |
| [App](docs/APP.md) | running, building an APK, code structure |
| [REST API](docs/API.md) · [OpenAPI](docs/openapi.yaml) | every endpoint with examples |
| [Security](SECURITY.md) · [Contributing](CONTRIBUTING.md) | threat model and limits; how to contribute |

## Development

| Task | Command |
|---|---|
| Firmware unit tests (PC) | `make -C firmware/tests` |
| Regenerate built-in IR codes | `python tools/ir_tools.py header firmware/SmartAC/data/irCodes.json` |
| App checks | `cd app && npm run check` (typecheck + lint + tests) |
| IR tools tests | `python -m unittest discover tools` |
| OTA firmware update | Arduino IDE → *Tools → Port → Network port* → Upload (password = API key) |

CI runs all of these on every push ([`.github/workflows/ci.yml`](.github/workflows/ci.yml)).

## Team

| Member | Area |
|---|---|
| Abhishek Kumar Thakur | Embedded firmware, RTC, IR transmission; v2 rebuild |
| Kartik Maheshwari | Hardware, wiring, power system |
| Love Upadhyay | Mobile app, UI/UX, coordination |
| Shaswat Shukla | App logic, ESP32 request handling |

Guided by Prof. Anju Agrawal, Prof. Ravneet Kaur and Dr. Monika Bhattacharya, Department of Electronics, Acharya Narendra Dev College.

## License

[MIT](LICENSE)
