# Smart AC – IR Based Intelligent Cooling System

[![CI](https://github.com/abhishek-kthakur/Smart-AC-IR-Based-Intelligent-Cooling-System/actions/workflows/ci.yml/badge.svg)](https://github.com/abhishek-kthakur/Smart-AC-IR-Based-Intelligent-Cooling-System/actions/workflows/ci.yml)
![Firmware](https://img.shields.io/badge/firmware-ESP32%20%7C%20Arduino%20IDE-orange)
![App](https://img.shields.io/badge/app-Expo%2058%20%7C%20TypeScript-blue)
![License](https://img.shields.io/badge/license-MIT-green)

Turns any IR-remote air conditioner into a smart AC. An **ESP32** replays the AC remote's infrared signals. It also watches the room with a **DHT11**, keeps time with a **DS3231** RTC, and exposes a secured REST API. The **Expo / React Native** app controls it over Wi-Fi.

The project was built for a Blue Star split AC under the ELITE Project Scheme, Department of Electronics, Acharya Narendra Dev College (University of Delhi).

<p align="center"><em>Phone app ⇄ Wi-Fi (REST, API key) ⇄ ESP32 ⇄ 38 kHz IR ⇄ AC</em></p>

## Features

| | |
|---|---|
| **Remote control** | Power, mode (cool / fan / dry / auto), fan speed, swing, temperature |
| **Live climate** | Room temperature & humidity, with sensor health detection |
| **Automatic cooling** | Thermostat logic on the device, with hysteresis and cooldown; works with the phone off |
| **Timers** | ON/OFF timers per weekday, stored on the device and run from the battery-backed RTC |
| **Zero-config setup** | Captive-portal Wi-Fi setup, mDNS name, auto-generated API key |
| **Maintainable** | OTA updates, event log, factory reset, watchdog, versioned API, CI, unit tests |

## Repository layout

```
firmware/
  SmartAC/           Arduino IDE sketch (open SmartAC.ino)
    data/irCodes.json  IR codes; built into the firmware via default_ir_codes.h
  tests/             PC unit tests for the hardware-independent logic (make)
app/               Mobile app (Expo SDK 58, Expo Router, TypeScript)
tools/             ir_tools.py (convert / validate / decode / upload), Uno capture sketch, raw captures
docs/              architecture, API (+ OpenAPI), hardware, IR codes, firmware, app guides
```

## Quick start

1. **Wire the hardware.** See [docs/HARDWARE.md](docs/HARDWARE.md).
2. **Flash the firmware with the Arduino IDE.** Install the ESP32 core and 5 libraries, open `firmware/SmartAC/SmartAC.ino`, select *ESP32 Dev Module* and the *Minimal SPIFFS* partition scheme, then click Upload. The IR codes are built in. Note the API key printed in the Serial Monitor (115200). Step-by-step: [docs/FIRMWARE.md](docs/FIRMWARE.md)
3. **Connect it to Wi-Fi.** Join the `SmartAC-Setup-xxxxxx` hotspot from your phone, pick your Wi-Fi, and keep or change the API key.
4. **Check it works:** `curl http://<device-ip>/api/v1/health`
5. **Run the app**
   ```bash
   cd app && npm ci && npx expo start
   ```
   Then tap **Add Device** and enter the IP address and API key.

Detailed guides: [Firmware](docs/FIRMWARE.md) · [App](docs/APP.md) · [IR codes](docs/IR_CODES.md) · [API](docs/API.md) · [Architecture](docs/ARCHITECTURE.md) · [Security](SECURITY.md)

## Development

| Task | Command |
|---|---|
| Firmware build / upload | Arduino IDE → open `firmware/SmartAC/SmartAC.ino` → Upload |
| OTA update | Arduino IDE → *Tools → Port → Network port* → Upload (password = API key) |
| Firmware unit tests (PC) | `make -C firmware/tests` |
| Built-in IR codes | `python tools/ir_tools.py header firmware/SmartAC/data/irCodes.json` |
| App checks | `cd app && npm run check` (typecheck + lint + tests) |
| IR tools tests | `python -m unittest discover tools` |

CI runs all of the above on every push (see `.github/workflows/ci.yml`).

## IR code status

| Captured ✅ | Still needed ❌ |
|---|---|
| poweron, poweroff, swing_on/off, mode_cool/fan/dry/auto, fan_low/mid/high | `temp_16` … `temp_30` |

See [docs/IR_CODES.md](docs/IR_CODES.md) for how to capture them, and for the decoded Blue Star protocol.

## Team

| Member | Area |
|---|---|
| Abhishek Kumar Thakur | Embedded firmware, RTC, IR transmission (v2 rebuild) |
| Kartik Maheshwari | Hardware, wiring, power system |
| Love Upadhyay | Mobile app, UI/UX, coordination |
| Shaswat Shukla | App logic, ESP32 request handling |

Guided by Prof. Anju Agrawal, Prof. Ravneet Kaur and Dr. Monika Bhattacharya.

## License

[MIT](LICENSE)
