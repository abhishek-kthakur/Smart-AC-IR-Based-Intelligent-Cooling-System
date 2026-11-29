# Architecture

## System overview

```mermaid
flowchart LR
  subgraph Phone["Mobile app (Expo / TypeScript)"]
    UI[Screens<br/>Expo Router] --> Client[DeviceClient<br/>typed REST client]
    Keys[(SecureStore<br/>API keys)] --> Client
  end

  subgraph ESP32["ESP32 controller"]
    API[ApiServer<br/>/api/v1 + API key] --> IR[IrController]
    API --> Auto[AutoController]
    API --> Sched[ScheduleRunner]
    Sensors[SensorManager<br/>DHT11] --> Auto
    Clock[TimeService<br/>DS3231 + NTP] --> Sched
    Auto --> IR
    Sched --> IR
    FS[(LittleFS<br/>irCodes.json<br/>schedules.json)] --- IR
    FS --- Sched
    NVS[(NVS<br/>Wi-Fi, API key,<br/>auto settings)] --- API
    Net[WifiService<br/>WiFiManager, mDNS, OTA]
  end

  Client -- "HTTP + X-API-Key<br/>(home Wi-Fi)" --> API
  IR -- "38 kHz IR, 940 nm" --> AC[(Blue Star AC)]
```

## Design decisions

| Decision | Why |
|---|---|
| **Logic in the device, not the phone.** Schedules and auto mode run on the ESP32. | In v1, alarms fired from the phone and Android killed them in the background (listed as a challenge in the report). The device runs all the time and has a battery-backed clock. |
| **Core logic is platform-independent** (`schedule.cpp`, `auto_controller.cpp`, `ir_code.cpp`: no `Arduino.h`) | Scheduling, thermostat and validation rules are unit-tested on a PC in milliseconds, without hardware. |
| **Own IR transmitter** instead of IRremoteESP8266 | The library doesn't compile on ESP32 core 3.x (the Arduino IDE default). We only need raw replay: about 40 lines with LEDC. The loop runs on core 1 while Wi-Fi runs on core 0, so timing jitter is a few µs. |
| **Raw IR replay** instead of a protocol encoder | The Blue Star frame has an unknown checksum (see IR_CODES.md). Raw replay works for every captured button. |
| **REST over local HTTP**, polled by the app | Simple, debuggable with `curl`, and needs no broker or cloud. MQTT is on the roadmap for remote access. |
| **Per-device API key** | Stops anyone else on the Wi-Fi from controlling the AC by accident or on purpose. See SECURITY.md for its limits. |
| **Capabilities come from the device** | The app reads `ir.codes` from `/status` and disables buttons whose code isn't captured, instead of failing when tapped. |
| **Synchronous `WebServer`** | Small and reliable. Requests are short, and one IR frame takes 170–185 ms to send. |

## Firmware modules

| Module | Responsibility |
|---|---|
| `SmartAC.ino` | Startup order, main loop, action wiring (auto/schedule → IR), factory reset, status LED |
| `settings` | NVS: API key, hostname, auto-mode config |
| `network_manager` (`WifiService`) | Captive-portal provisioning, auto-reconnect, mDNS, ArduinoOTA |
| `api_server` | Routes, authentication, JSON (de)serialisation, error format |
| `ir_controller` | Load/validate/atomically replace codes, merge built-in codes on boot, transmit with minimum gap |
| `ir_transmitter` | 38 kHz carrier from LEDC PWM, mark/space timing with `delayMicroseconds` (works on cores 2.x and 3.x) |
| `sensor_manager` | DHT11 polling, range checks, stale-data detection |
| `time_service` | RTC → system clock at boot, NTP → RTC on sync, local time |
| `schedule_store` | Schedule JSON ⇄ structs, validation, atomic persistence |
| `event_log` | 32-entry ring buffer of what the device did and why |
| `schedule`, `auto_controller`, `ir_code` | `ScheduleRunner`, `AutoController`, IR code validation (pure C++, tested in `firmware/tests`) |

## Main loop timing

```
loop():
  api.loop()           – serve HTTP requests
  network.loop()       – OTA, Wi-Fi state
  sensors.loop()       – DHT11 every 3 s
  clock.loop()         – write RTC after NTP sync
  every 1 s:
    auto mode          – AutoController.update(temp) → maybe send temp_<target>
    schedules          – ScheduleRunner.due(now)   → poweron/poweroff (+temp)
    status LED
  factory-reset button
```
The loop watchdog (`enableLoopWDT`) restarts the chip if one iteration blocks for more than about 5 s.

## Auto-mode state machine

```mermaid
stateDiagram-v2
  [*] --> Disabled
  Disabled --> NoData: enabled
  NoData --> Idle: reading ≤ threshold
  NoData --> Cooling: reading > threshold / send temp
  Idle --> Cooling: temp > threshold / send temp
  Cooling --> Cooling: still > threshold after cooldown / resend
  Cooling --> Idle: temp < threshold − hysteresis
```

## Data stored on the device

| Where | What | Survives |
|---|---|---|
| NVS `smartac` | apiKey, autoEn, autoThr, autoHys, autoTgt | reflash ✔, factory reset ✘ |
| NVS (Wi-Fi) | SSID / password | reflash ✔, factory reset ✘ |
| LittleFS `/irCodes.json` | raw IR timings (built-in codes are merged in on boot) | reflash ✔, factory reset ✔ |
| LittleFS `/schedules.json` | timers | reflash ✔, factory reset ✘ |
