# How it works, end to end

This page follows a single command from the moment a finger touches the phone screen to the moment the AC beeps. Then it covers the two things the device does by itself: auto cooling and timers. Every number comes from the code or from the captured Blue Star frames.

```mermaid
sequenceDiagram
  autonumber
  participant U as User
  participant App as App (DeviceClient)
  participant API as ESP32 ApiServer
  participant IR as IrController
  participant TX as IrTransmitter (LEDC)
  participant LED as 2N2222 + IR LED
  participant AC as Blue Star AC

  U->>App: tap "Power On"
  App->>API: POST /api/v1/ir/send {"code":"poweron"}<br/>X-API-Key: ••••
  API->>API: check key (constant-time compare)
  API->>IR: send("poweron")
  IR->>IR: look up 161 timings, wait for 250 ms gap
  IR->>TX: sendRaw(timings)
  loop 80 marks + 80 spaces (~179 ms)
    TX->>LED: 38 kHz carrier on (mark) / off (space)
  end
  LED-->>AC: 940 nm IR frame
  AC-->>U: beep, AC starts
  API-->>App: 200 {"ok":true,"code":"poweron"}
  App-->>U: button highlighted
```

## 1. The app sends a request

- The control screen ([`device/[id]/index.tsx`](../app/src/app/device/[id]/index.tsx)) calls `client.sendIr("poweron")`.
- [`DeviceClient`](../app/src/api/client.ts) builds `http://<device>/api/v1/ir/send` and adds the `X-API-Key` header. The key is read from the phone's secure keystore (expo-secure-store), never from plain storage.
- The request has a **5 s timeout** (`AbortController`). If the device can't be reached, the app shows *"Device not reachable. Check the address and Wi-Fi."* instead of hanging.
- Error responses are mapped to typed errors (`unauthorized`, `not_found`, `validation`, `server`), so each screen can show a precise message.

## 2. The ESP32 receives it

- `WebServer` (port 80) runs inside `loop()` on **core 1**. Wi-Fi and the TCP/IP stack run on **core 0**.
- [`ApiServer::requireAuth()`](../firmware/SmartAC/api_server.cpp) compares the header with the stored key **in constant time**, so the key can't be guessed by measuring response times. A wrong key → `401 unauthorized`.
- The JSON body is parsed with ArduinoJson. A missing `code` → `400`, and an unknown code → `404 unknown_code`.

## 3. The IR code is looked up

- [`IrController`](../firmware/SmartAC/ir_controller.cpp) keeps every code in RAM as `name → [timings in µs]`, loaded at boot from `/irCodes.json` on LittleFS.
- On boot it also **merges in the codes compiled into the firmware** ([`default_ir_codes.h`](../firmware/SmartAC/default_ir_codes.h), generated from [`data/irCodes.json`](../firmware/SmartAC/data/irCodes.json)). Existing codes are never overwritten, so codes uploaded later through the API survive a re-flash.
- AC receivers drop frames that arrive back to back, so `send()` waits until at least **250 ms** (`IR_MIN_GAP_MS`) have passed since the previous frame.

## 4. The 38 kHz carrier is generated

An IR receiver in the AC (a TSOP-style demodulator) only reacts to light flashing at **38 kHz**. So each "mark" is a burst of 38 kHz pulses, and each "space" is darkness.

| What | Value | Where |
|---|---|---|
| Carrier | 38 kHz (period 26.3 µs) | LEDC PWM peripheral |
| Duty cycle | 85/256 ≈ **33 %** (standard for IR) | `kDutyOn` in [`ir_transmitter.cpp`](../firmware/SmartAC/ir_transmitter.cpp) |
| Mark (carrier on) | ≈ 950 µs → about 36 carrier cycles | captured frames |
| Space for bit `0` | ≈ 600 µs | captured frames |
| Space for bit `1` | ≈ 2600 µs | captured frames |
| Frame | 161 timings = 80 bits = 10 bytes, no header | captured frames |
| Frame duration | 170–185 ms (`poweron` = 178.6 ms) | measured from `irCodes.json` |

The LEDC hardware produces the carrier by itself. The CPU only switches the duty between 33 % and 0 % at each mark/space edge, timed with `delayMicroseconds()` (busy-wait). Because the main loop runs on core 1 and Wi-Fi on core 0, the timing error is a few microseconds. AC receivers tolerate about ±20 %, which is ~190 µs on a 950 µs mark, so there is a large safety margin.

The code supports both ESP32 Arduino cores: core 3.x uses `ledcAttach(pin, freq, bits)` and core 2.x uses `ledcSetup` + `ledcAttachPin`, selected at compile time with `ESP_ARDUINO_VERSION_MAJOR`.

## 5. The transistor drives the LED

An ESP32 pin can only supply about 20–40 mA at 3.3 V, which is too weak for a range of several metres. So GPIO 4 switches a **2N2222** transistor through a **1 kΩ** base resistor, and the transistor pulls the IR LED's current from the **5 V** rail through a **47 Ω** resistor:

```
I_LED ≈ (5 V − 1.3 V LED drop − 0.2 V transistor) / 47 Ω ≈ 75 mA peak
```

Because the carrier is on only 33 % of the time, and only during marks, the average current is far below the LED's 100 mA continuous rating. Full wiring: [HARDWARE.md](HARDWARE.md).

## 6. The AC decodes the frame

The AC's receiver strips the 38 kHz carrier and gives its microcontroller the envelope: long or short gaps → bits → 10 bytes. **Every Blue Star frame carries the complete remote state** (power, mode, fan, swing, temperature) plus a checksum in byte 9. This is why the project stores and replays complete frames instead of single "button" codes. The decoded byte table is in [IR_CODES.md](IR_CODES.md#blue-star-protocol-analysis).

## 7. The answer goes back

`ApiServer` replies `200 {"ok":true,"code":"poweron"}`, logs `api: sent poweron` in the event log, and the app highlights the button. The AC has no way to report back, so the app shows the **last command that was sent successfully**, not a measured AC state.

---

## Things the device does by itself

The phone does **not** need to be on for these. In v1 they ran on the phone, and Android killed the background alarms. In v2 they run on the ESP32.

### Climate sensing

[`SensorManager`](../firmware/SmartAC/sensor_manager.cpp) reads the DHT11 every **3 s** (the sensor needs at least 1 s between reads). Readings outside −5…60 °C or 0…100 %RH are rejected as noise. If there has been no good reading for **30 s**, the sensor is reported as unhealthy and `temperatureC` becomes `null`, so the auto mode never acts on stale data.

### Auto cooling

Every second, `loop()` passes the room temperature to [`AutoController`](../firmware/SmartAC/auto_controller.cpp), a small state machine:

| State | Meaning | Leaves when |
|---|---|---|
| `disabled` | auto mode off | user enables it |
| `no_data` | no healthy sensor reading | a reading arrives |
| `idle` | room ≤ threshold | room > threshold → send `temp_<target>`, go to `cooling` |
| `cooling` | command sent | room < threshold − hysteresis → `idle`; still hot after the 10 min cooldown → send again |

Example with the defaults (threshold 28 °C, hysteresis 1 °C, target 22 °C):

```
room 27.0 → idle
room 28.4 → cooling, sends temp_22 (AC set to 22 °C)
room 27.6 → still cooling (not yet below 27.0, so no flapping)
room 26.8 → idle
```

- **Hysteresis** stops the device from sending commands over and over when the temperature hovers around the threshold.
- **Cooldown** (10 min) resends the command only if the room is still hot, for example because someone switched the AC off with the normal remote.
- If `temp_22` hasn't been captured yet, the device sends `poweron` instead and records that in the event log.

### Timers

- Timers are stored on the device in `/schedules.json` (at most 16). Each has an action (`on`/`off`), hour, minute, weekdays and an optional temperature.
- **Time keeping:** at boot, the system clock is set from the **DS3231** (battery-backed, ±2 ppm). Once Wi-Fi is up, **NTP** corrects it and the corrected time is written back to the DS3231. So timers keep working after a power cut, even without internet.
- Every second, [`ScheduleRunner`](../firmware/SmartAC/schedule.cpp) checks for timers due at the current local minute. Each timer fires **at most once per minute**, even if the list is edited during that minute.
- An ON timer with a temperature sends `poweron`, waits **1.5 s** for the AC to wake up, then sends `temp_<N>`.

### Keeping itself healthy

| Mechanism | What it does |
|---|---|
| Loop watchdog | restarts the chip if one `loop()` iteration blocks for more than ~5 s |
| Wi-Fi watchdog | auto-reconnects, and forces a reconnect if still offline after 2 min |
| Atomic file writes | writes `*.tmp` first, then renames, so a power cut never leaves a half-written file |
| Event log | last 32 actions with their reason (`api`, `auto`, `schedule`, `system`) at `GET /api/v1/events` |
| Status LED | solid = online, slow blink = offline, fast blink = factory reset button held |

---

## First boot

```mermaid
flowchart TD
  A[Power on] --> B[Mount LittleFS]
  B --> C[Load settings from NVS<br/>generate API key on first boot]
  C --> D[Set clock from DS3231]
  D --> E[Start DHT11]
  E --> F[Load IR codes + merge built-in ones]
  F --> G[Load timers]
  G --> H{Saved Wi-Fi works?}
  H -- yes --> J[Start mDNS + OTA]
  H -- no --> I[Open SmartAC-Setup-xxxxxx hotspot<br/>captive portal, 5 min]
  I -- configured --> J
  I -- timeout --> R[Restart]
  J --> K[Start NTP]
  K --> L[Start REST API on port 80]
  L --> M[Enable loop watchdog → main loop]
```
