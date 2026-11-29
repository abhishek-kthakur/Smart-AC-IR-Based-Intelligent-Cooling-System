<h1 align="center">❄️ Smart AC · IR Based Intelligent Cooling System</h1>

<h3 align="center">Turn any remote-controlled air conditioner into a smart, self-regulating one, with no changes to the AC</h3>

<p align="center">
An <b>ESP32</b> speaks the AC remote's infrared language, watches the room with a <b>DHT11</b>, keeps time with a battery-backed <b>DS3231</b>,
and runs <b>automatic cooling</b> and <b>timers</b> on its own. A <b>TypeScript / Expo</b> app controls it over Wi-Fi. Everything stays local; no cloud is needed.
</p>

<p align="center"><b>Sense the room → decide on the device → replay the exact IR frame → the AC obeys.</b></p>

<p align="center">
  <a href="https://github.com/abhishek-kthakur/Smart-AC-IR-Based-Intelligent-Cooling-System/actions/workflows/ci.yml"><img alt="CI" src="https://github.com/abhishek-kthakur/Smart-AC-IR-Based-Intelligent-Cooling-System/actions/workflows/ci.yml/badge.svg"></a>
  <img alt="License MIT" src="https://img.shields.io/badge/license-MIT-blue">
  <img alt="Version" src="https://img.shields.io/badge/version-2.0.0-informational">
</p>
<p align="center">
  <img alt="MCU" src="https://img.shields.io/badge/MCU-ESP32--WROOM--32-E7352C?logo=espressif&logoColor=white">
  <img alt="Arduino core" src="https://img.shields.io/badge/Arduino_core-2.0.x_|_3.3.x-00878F?logo=arduino&logoColor=white">
  <img alt="IR" src="https://img.shields.io/badge/IR-38_kHz_raw_replay-8A2BE2">
  <img alt="Sensors" src="https://img.shields.io/badge/sensors-DHT11_·_DS3231-2E7D32">
  <img alt="API" src="https://img.shields.io/badge/API-REST_v1_+_API_key-0A7EA4">
  <br>
  <img alt="App" src="https://img.shields.io/badge/app-Expo_58_·_React_Native-000020?logo=expo&logoColor=white">
  <img alt="TypeScript" src="https://img.shields.io/badge/TypeScript-strict-3178C6?logo=typescript&logoColor=white">
  <img alt="Tests" src="https://img.shields.io/badge/tests-15_firmware_·_13_app_·_9_tools-success">
</p>

<p align="center">
  <a href="#-at-a-glance">At a glance</a> ·
  <a href="#-system-architecture">Architecture</a> ·
  <a href="#-one-command-end-to-end">End to end</a> ·
  <a href="#-automatic-cooling">Auto cooling</a> ·
  <a href="#-the-app">App</a> ·
  <a href="#-hardware">Hardware</a> ·
  <a href="#-cracking-the-blue-star-remote">IR protocol</a> ·
  <a href="#-quick-start">Quick start</a> ·
  <a href="#-project-status">Status</a>
</p>

<p align="center">
  <img src="docs/images/v2-home.png" alt="Home screen" width="23%">
  <img src="docs/images/v2-control.png" alt="Device control" width="23%">
  <img src="docs/images/v2-auto.png" alt="Automatic cooling" width="23%">
  <img src="docs/images/v2-timers.png" alt="Timers" width="23%">
</p>
<p align="center"><sub>The v2 app: home · manual control · automatic cooling · timers. Captured from the real app connected to the <a href="tools/device_simulator.py">device simulator</a>.</sub></p>

---

## ✨ At a glance

| | |
|---|---|
| 📡 **Universal IR control** | Replays the AC remote's exact raw frames (38 kHz, 80-bit Blue Star protocol): power, 4 modes, 3 fan speeds, swing and temperature. Works with any IR AC once its codes are captured. |
| 🌡️ **Live climate** | Room temperature and humidity every 3 s. Out-of-range readings are rejected, and the sensor is flagged unhealthy after 30 s without a good reading, so decisions never use stale data. |
| 🤖 **Automatic cooling** | A thermostat state machine **on the ESP32**: above the threshold → set the AC to the target, with hysteresis against flapping and a 10-min cooldown before re-sending. Works with the phone switched off. |
| ⏰ **Timers that survive power cuts** | Up to 16 ON/OFF timers per weekday, with optional temperature. Stored on the device and run from the **DS3231 RTC** (±2 ppm, coin-cell backed); NTP corrects it when online. |
| 🔐 **Secure by default** | Per-device API key, required on every call and compared in constant time; stored in the phone's OS keystore. Captive-portal Wi-Fi setup, so no credentials in source. |
| 🛠️ **Production habits** | OTA updates, watchdogs, atomic flash writes, an event log explaining every action, a versioned REST API with OpenAPI spec, CI on every push. |
| 🧪 **Tested without hardware** | Scheduling, thermostat and IR validation are pure C++ with **15 host tests**; app client and utils have **13 Jest tests**; IR tools have **9**. A [device simulator](tools/device_simulator.py) runs the full API on a PC. |

---

## 🧭 System architecture

```mermaid
flowchart LR
  subgraph PHONE["📱 Mobile app · Expo / TypeScript"]
    direction TB
    SCR["Screens<br/>home · control · auto · timers · info"] --> CLI["DeviceClient<br/>typed REST · 5 s timeout"]
    KS[("OS keystore<br/>API keys")] --> CLI
  end

  subgraph ESP["🔲 ESP32 controller · firmware v2"]
    direction TB
    API["ApiServer<br/>/api/v1 · X-API-Key"]
    IRC["IrController<br/>codes · 250 ms gap"]
    TX["IrTransmitter<br/>LEDC 38 kHz · 33 % duty"]
    AUTO["AutoController<br/>hysteresis · cooldown"]
    SCH["ScheduleRunner<br/>once per minute"]
    SEN["SensorManager<br/>DHT11 · every 3 s"]
    CLK["TimeService<br/>DS3231 + NTP"]
    NET["WifiService<br/>portal · mDNS · OTA"]
    FS[("LittleFS<br/>irCodes.json<br/>schedules.json")]
    NVS[("NVS<br/>Wi-Fi · key · auto")]
    API --> IRC
    API --> AUTO
    API --> SCH
    SEN --> AUTO --> IRC
    CLK --> SCH --> IRC
    IRC --> TX
    FS --- IRC
    FS --- SCH
    NVS --- API
  end

  CLI -- "HTTP · home Wi-Fi" --> API
  TX -- "GPIO 4 → 2N2222 → IR LED 940 nm" --> AC[("❄️ Blue Star AC")]
  UNO["🔧 Uno + TSOP1838<br/>capture rig"] -. "raw timings → irCodes.json" .-> FS
```

| Layer | Role | Key parts |
|---|---|---|
| **App** | UI, device list, sends commands, edits auto settings and timers | Expo SDK 58, Expo Router, TypeScript strict, expo-secure-store |
| **Firmware** | REST API, IR replay, sensing, auto cooling, timers, self-healing | ESP32, Arduino core 2.x/3.x, ArduinoJson 7, WiFiManager, RTClib, DHT |
| **Hardware** | Drives the IR LED, senses the room, keeps time | ESP32 DevKit, 2N2222 + IR LED, DHT11, DS3231, TP4056 + 18650 |
| **Tools** | Capture, convert, decode, validate and upload IR codes; simulate the device | Uno + TSOP1838, `ir_tools.py`, `device_simulator.py` |

Module-by-module design and decisions: **[docs/ARCHITECTURE.md](docs/ARCHITECTURE.md)**

---

## 🔁 One command, end to end

```mermaid
sequenceDiagram
  autonumber
  actor U as User
  participant A as App
  participant S as ESP32 · ApiServer
  participant I as IrController
  participant T as IrTransmitter
  participant AC as Blue Star AC

  U->>A: tap "Power ON"
  A->>S: POST /api/v1/ir/send {"code":"poweron"} + X-API-Key
  S->>S: constant-time key check
  S->>I: send("poweron")
  I->>I: 161 raw timings · wait ≥ 250 ms since last frame
  I->>T: sendRaw()
  loop 80 marks + 80 spaces · 178.6 ms
    T->>AC: 38 kHz burst (mark ≈ 950 µs) / dark (600 µs = 0, 2600 µs = 1)
  end
  AC-->>U: beep · AC starts
  S-->>A: 200 {"ok":true,"code":"poweron"} · event logged
```

The LEDC peripheral generates the carrier in hardware. The CPU only flips the duty cycle at each edge, on core 1, while Wi-Fi runs on core 0. The resulting jitter is a few µs, against the receiver's roughly ±190 µs tolerance.
Every timing and state, traced step by step: **[docs/HOW_IT_WORKS.md](docs/HOW_IT_WORKS.md)**

---

## 🤖 Automatic cooling

The ESP32 evaluates this every second. The phone isn't involved.

```mermaid
stateDiagram-v2
  direction LR
  [*] --> Disabled
  Disabled --> NoData: user enables auto
  NoData --> Idle: reading ≤ threshold
  NoData --> Cooling: reading > threshold / send temp_target
  Idle --> Cooling: room > threshold / send temp_target
  Cooling --> Idle: room < threshold − hysteresis
  Cooling --> Cooling: still hot after 10 min cooldown / re-send
  Idle --> NoData: sensor stale > 30 s
  Cooling --> NoData: sensor stale > 30 s
```

Example with the defaults (threshold **28 °C**, hysteresis **1 °C**, target **22 °C**):

| Room | State | Action |
|---|---|---|
| 27.0 °C | idle | — |
| 28.4 °C | **cooling** | sends `temp_22` once |
| 27.6 °C | cooling | nothing: not yet below 27.0, so no flapping |
| 26.8 °C | idle | re-armed |
| 28.6 °C after AC was switched off by hand | cooling | re-sends after the 10-min cooldown |

If `temp_22` hasn't been captured, it sends `poweron` instead and logs why.

### ⏰ Timers

```mermaid
flowchart LR
  B["Boot"] --> R["System clock ← DS3231<br/>(battery-backed)"]
  R --> N{"Wi-Fi + internet?"}
  N -- yes --> P["NTP sync → write DS3231"]
  N -- no --> K["keep RTC time"]
  P --> L["Every 1 s: ScheduleRunner.due(local time)"]
  K --> L
  L --> D{"enabled · today · hh:mm match ·<br/>not yet fired this minute?"}
  D -- "ON" --> ON["poweron → wait 1.5 s → temp_N"]
  D -- "OFF" --> OFF["poweroff"]
  ON --> E["event log"]
  OFF --> E
```

---

## 📱 The app

<p align="center">
  <img src="docs/images/v2-home.png" alt="Home" width="19%">
  <img src="docs/images/v2-control.png" alt="Control" width="19%">
  <img src="docs/images/v2-auto.png" alt="Auto" width="19%">
  <img src="docs/images/v2-timers.png" alt="Timers" width="19%">
  <img src="docs/images/v2-info.png" alt="Device info" width="19%">
</p>

| Screen | What it does |
|---|---|
| **Home** | Saved devices with a live online/offline check (`/health`), add / edit / remove |
| **Control** | Live temperature and humidity, power, mode, fan, swing and temperature. Buttons are **greyed out automatically** when the device lacks that IR code |
| **Automatic** | Threshold and target steppers, live auto state, warning if the target's IR code is missing |
| **Timers** | ON/OFF timers per weekday with optional temperature; stored **on the device**, so every phone sees the same list |
| **Device info** | Firmware, IP, signal, uptime, clock source, activity log, remote restart |

Built with Expo Router (file-based routes) and strict TypeScript. Polling pauses when the screen is hidden or the app is in the background. Requests time out after 5 s and errors are typed. Guide: **[docs/APP.md](docs/APP.md)**

---

## 🔌 Hardware

<p align="center"><img src="docs/images/wiring.svg" alt="Wiring diagram" width="92%"></p>

| Part | Purpose | Pin |
|---|---|---|
| ESP32 DevKit v1 (ESP-WROOM-32) | Wi-Fi, web server, IR timing, logic | — |
| IR LED 940 nm + 2N2222 + 1 kΩ + 47 Ω | IR transmitter, ≈ 75 mA peak from the 5 V rail | GPIO 4 |
| DHT11 | Room temperature / humidity | GPIO 27 |
| DS3231 + CR2032 | Real-time clock for timers | GPIO 21 SDA · 22 SCL |
| TP4056 + 18650 + 5 V boost *(or USB 5 V)* | Power with battery backup | VIN |
| Status LED · BOOT button | Online indicator · hold 5 s = factory reset | GPIO 2 · GPIO 0 |

The device never touches mains: it talks to the AC only through light.
BOM, LED-current maths, power system, placement and bring-up tests: **[docs/HARDWARE.md](docs/HARDWARE.md)**

---

## 📡 Cracking the Blue Star remote

AC remotes don't send "button" codes. **Every press sends the remote's entire state.** The frames were captured with an Arduino Uno and a TSOP1838, then decoded with [`tools/ir_tools.py`](tools/ir_tools.py):

| Property | Value |
|---|---|
| Carrier | 38 kHz |
| Coding | pulse-distance: mark ≈ 950 µs, space ≈ 600 µs = `0`, ≈ 2600 µs = `1` |
| Frame | no header · 80 bits = **10 bytes**, LSB first · 170–185 ms |
| Byte 0 | always `0xCC`: device / protocol ID |
| Byte 1 | mode (high nibble) + fan speed (low nibble) |
| Byte 2 | power (bit 0) + swing (high nibble) |
| Byte 9 | custom checksum (not sum / XOR), still to be reverse-engineered |

```mermaid
flowchart LR
  R["Blue Star remote"] --> T["TSOP1838<br/>38 kHz demodulator"] --> U["Arduino Uno<br/>capture sketch"]
  U --> C["captures/*.txt"] --> J["ir_tools.py convert<br/>→ irCodes.json"]
  J --> V["validate · decode · diff"]
  J --> H["header → default_ir_codes.h<br/>(built into firmware)"]
  J --> UP["upload → PUT /api/v1/ir/codes<br/>(no re-flash)"]
```

Byte table for all 11 captured codes and the capture procedure: **[docs/IR_CODES.md](docs/IR_CODES.md)**

---

## 🚀 Quick start

```mermaid
flowchart LR
  A["1 · Wire<br/>HARDWARE.md"] --> B["2 · Flash<br/>Arduino IDE<br/>ESP32 core 3.3.x"] --> C["3 · Wi-Fi<br/>join SmartAC-Setup-xxxxxx"] --> D["4 · Check<br/>GET /api/v1/health"] --> E["5 · App<br/>Add Device: IP + API key"]
```

```bash
# Try everything on a PC first: no hardware needed
python tools/device_simulator.py          # full REST API on :8080, key "simulator1"
cd app && npm ci && npx expo start         # then Add Device → <PC-IP>:8080, key simulator1

make -C firmware/tests                     # 15 firmware logic tests
python -m unittest discover tools          # 9 IR-tool tests
cd app && npm run check                    # typecheck + lint + 13 tests
```

<details>
<summary>🔧 <b>Full setup on real hardware</b></summary>

1. **Wire it:** [docs/HARDWARE.md](docs/HARDWARE.md).
2. **Arduino IDE 2.x:** add the board URL `https://espressif.github.io/arduino-esp32/package_esp32_index.json`, install **esp32 3.3.x**, then install the libraries **ArduinoJson**, **WiFiManager** (tzapu), **RTClib**, **DHT sensor library** and **Adafruit Unified Sensor**.
3. Open `firmware/SmartAC/SmartAC.ino`, select **ESP32 Dev Module** + **Minimal SPIFFS**, and click **Upload**. The IR codes are compiled in.
4. **Serial Monitor (115200):** note the **API key**.
5. Join the **`SmartAC-Setup-xxxxxx`** hotspot from your phone, then pick your 2.4 GHz Wi-Fi.
6. `curl http://<device-ip>/api/v1/health` → `{"status":"ok",...}`
7. In the app, **Add Device** → IP + API key.

Step by step with troubleshooting: [docs/FIRMWARE.md](docs/FIRMWARE.md) · API reference: [docs/API.md](docs/API.md)
</details>

---

## 🗂️ Repository map

```mermaid
mindmap
  root((Smart AC))
    Firmware
      SmartAC sketch
      pure-logic modules
      host unit tests
    App
      Expo Router screens
      typed REST client
      Jest tests
    Tools
      ir_tools.py
      device_simulator.py
      Uno capture sketch
      raw Blue Star captures
    Docs
      How it works
      Architecture
      Hardware
      Firmware
      IR codes
      REST API + OpenAPI
```

| Path | What it is |
|---|---|
| [`firmware/SmartAC/`](firmware/SmartAC) | Arduino sketch: API server, IR controller/transmitter, sensors, clock, auto mode, timers, network |
| [`firmware/tests/`](firmware/tests) | Host unit tests for the hardware-independent logic: no ESP32 needed |
| [`app/`](app) | Expo / React Native app in strict TypeScript |
| [`tools/`](tools) | `ir_tools.py` (convert · validate · decode · diff · header · upload), `device_simulator.py`, Uno capture sketch, captures |
| [`docs/`](docs) | How it works, architecture, hardware, firmware, IR codes, app, REST API + OpenAPI, roadmap |

---

## 📏 Engineering conventions

- **Pure logic is hardware-free.** `schedule`, `auto_controller` and `ir_code` don't include `Arduino.h` and are tested on a PC. The other tabs only connect them to pins and the network.
- **The device is the source of truth.** Auto mode and timers live on the ESP32, so they work with every phone off, and two phones always agree.
- **Fail safe, explain everything.** Stale sensor → auto mode does nothing. Missing IR code → disabled button or logged fallback. Every automatic action is written to the event log with its reason.
- **Atomic persistence.** Write `*.tmp`, then rename, so a power cut never corrupts codes or timers.
- **Secrets never enter git.** Wi-Fi comes from the setup portal; the API key is generated per device and kept in NVS.
- **One source for IR codes.** `irCodes.json` → `default_ir_codes.h` is generated, never edited by hand.

---

## 📍 Project status

```mermaid
timeline
  title From prototype to v2
  2025 · v1 prototype : breadboard build : Blue Star codes captured : React Native app : ELITE scheme report
  2026 · v2 rebuild : modular firmware + host tests : TypeScript app : secure REST API : on-device auto mode and timers : CI
  Next : temp_16 … temp_30 capture : hardware re-validation of v2 : PCB + enclosure : checksum decode
```

| Area | State |
|---|---|
| v1 prototype: ESP32 + DHT11 + DS3231 + IR on a Blue Star AC | ✅ built and demonstrated (2025) |
| IR capture and protocol decode | ✅ 11 codes captured and validated |
| v2 firmware logic | ✅ 15 host tests passing in CI |
| v2 firmware build | ✅ compiles for ESP32 Arduino core 2.0.17 and 3.3.12 in CI |
| v2 app | ✅ typecheck · lint · 13 tests in CI; verified end to end against the simulator |
| v2 on the physical device | ⏳ next: re-flash and bench check |
| Temperature codes `temp_16` … `temp_30` | ⏳ next capture session |

Roadmap: [docs/ROADMAP.md](docs/ROADMAP.md) · Changes: [CHANGELOG.md](CHANGELOG.md)

---

## 🏛️ Where it started: the 2025 prototype

v2 is built on the original **ELITE Project Scheme** work (Department of Electronics, Acharya Narendra Dev College, University of Delhi). The team built the first working system on a breadboard, captured and decoded the Blue Star remote, and built the first React Native app:

<p align="center">
  <img src="docs/images/v1-breadboard.jpg" alt="2025 breadboard prototype" width="48%">
  <img src="docs/images/v1-fritzing.png" alt="2025 circuit diagram" width="34%">
</p>

<details>
<summary>📱 The v1 app (2025)</summary>
<p align="center">
  <img src="docs/images/v1-app-home.png" alt="v1 home" width="22%">
  <img src="docs/images/v1-app-devices.png" alt="v1 devices" width="22%">
  <img src="docs/images/v1-app-control.png" alt="v1 control" width="22%">
  <img src="docs/images/v1-app-timers.png" alt="v1 timers" width="22%">
</p>
</details>

**What v2 changed:** timers and auto mode moved from the phone, where Android killed background alarms, onto the ESP32 with its RTC. The firmware gained its own IR transmitter so it builds on ESP32 core 3.x, plus Wi-Fi provisioning, an API key, OTA, watchdogs and tests, and the app was rewritten in TypeScript.

## 👥 Team

| Member | Area |
|---|---|
| **Abhishek Kumar Thakur** | Embedded firmware, RTC, IR transmission · **v2 rebuild** |
| Kartik Maheshwari | Hardware, wiring, power system |
| Love Upadhyay | Mobile app, UI/UX, coordination |
| Shaswat Shukla | App logic, ESP32 request handling |

Mentors: Prof. Anju Agrawal, Prof. Ravneet Kaur and Dr. Monika Bhattacharya.

## 📄 License

[MIT](LICENSE) · [Security policy](SECURITY.md) · [Contributing](CONTRIBUTING.md)

<p align="center"><sub>Built so any old AC can be a smart one.</sub></p>
