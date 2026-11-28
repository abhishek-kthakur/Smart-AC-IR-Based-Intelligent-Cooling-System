# Firmware guide (Arduino IDE)

The firmware is a normal Arduino sketch: `firmware/SmartAC/SmartAC.ino` plus its `.h` / `.cpp` files in the same folder. The Arduino IDE opens all of them as tabs.

## 1. One-time setup

1. Install **Arduino IDE 2.x** from arduino.cc.
2. **Add ESP32 boards.** Go to *File → Preferences → Additional boards manager URLs* and add:
   ```
   https://espressif.github.io/arduino-esp32/package_esp32_index.json
   ```
3. **Install the core.** In *Tools → Board → Boards Manager*, search **esp32** (by Espressif Systems) and install **version 3.3.x**.
   Version 2.0.17 also works. Version 4.x is very new, and the libraries below haven't been confirmed on it yet.
4. **Install the libraries** from *Tools → Manage Libraries…* (click "Install all" if it asks about dependencies):

   | Library | Author |
   |---|---|
   | **ArduinoJson** (v7.x) | Benoit Blanchon |
   | **WiFiManager** | tzapu |
   | **RTClib** | Adafruit (also installs Adafruit BusIO) |
   | **DHT sensor library** | Adafruit |
   | **Adafruit Unified Sensor** | Adafruit |

   You **don't** need IRremoteESP8266. The sketch has its own IR transmitter (`ir_transmitter.cpp`), because that library doesn't compile on ESP32 core 3.x.
5. Install the USB driver for your board if it doesn't show up as a port (CP210x or CH340).

## 2. Board settings (Tools menu)

| Setting | Value |
|---|---|
| Board | **ESP32 Dev Module** |
| Partition Scheme | **Minimal SPIFFS (1.9MB APP with OTA/190KB SPIFFS)** |
| Core Debug Level | **Info**, to see log messages (or *None* for quiet) |
| Upload Speed | 921600 (try 115200 if uploads fail) |
| Port | your board's COM / tty port |

## 3. Upload

1. Open `firmware/SmartAC/SmartAC.ino`.
2. Click **Upload** (→). If it stays on `Connecting…`, hold the **BOOT** button until uploading starts.
3. Open **Serial Monitor** at **115200** baud and press the board's EN/RST button:
   ```
   === Smart AC firmware 2.0.0 ===
   Hostname : smartac-a1b2c3
   API key  : Hk3mP9xQ2rT7vW4n
   Ready    : http://smartac-a1b2c3.local  /  http://192.168.1.50
   ```
   Write down the **API key**. The app needs it.

**IR codes are built into the sketch** (`default_ir_codes.h`), so there's no file system to upload. On boot, the device adds any built-in code it doesn't already have.

## 4. First-time Wi-Fi setup

1. If there are no saved credentials (or they fail), the device opens the **`SmartAC-Setup-xxxxxx`** hotspot for 5 minutes.
2. Join it from your phone. The setup page opens by itself; if it doesn't, go to `http://192.168.4.1`.
3. Choose your Wi-Fi and enter the password. Change the **Device API key** here if you want (8–32 letters/digits).
4. The device joins your Wi-Fi and is ready. If setup times out, it restarts and opens the hotspot again.

> The ESP32 only supports **2.4 GHz** Wi-Fi.

Check it: open `http://<device-ip>/api/v1/health` in a browser.

## Adding or changing IR codes

1. Capture new buttons (see [IR_CODES.md](IR_CODES.md)) and add them to `firmware/SmartAC/data/irCodes.json`:
   ```bash
   python tools/ir_tools.py convert tools/captures/my_capture.txt -o firmware/SmartAC/data/irCodes.json --merge
   ```
2. Regenerate the built-in header:
   ```bash
   python tools/ir_tools.py header firmware/SmartAC/data/irCodes.json
   ```
3. Upload the sketch again. New codes are added on boot, and existing ones are kept.

To **replace** codes that are already on the device (e.g. a better capture of `poweron`), upload over Wi-Fi without re-flashing:
```bash
python tools/ir_tools.py upload firmware/SmartAC/data/irCodes.json --host 192.168.1.50 --key YOURKEY
```

## Factory reset

Hold **BOOT** for 5 seconds while the device is running (the LED blinks fast). This erases the Wi-Fi credentials, the API key, the auto settings and the timers. IR codes are kept.

## Wireless (OTA) upload

After the first USB upload, the device shows up as a network port:
1. *Tools → Port → Network ports → `smartac-xxxxxx at 192.168.1.50`*.
2. Click **Upload**. When it asks for a password, enter the device's **API key**.

Your computer must be on the same Wi-Fi. The Minimal SPIFFS partition scheme has two app slots, so an interrupted or failed update leaves the running firmware untouched.

## Configuration (`config.h` tab)

| Setting | Default | Meaning |
|---|---|---|
| `PIN_IR_LED` / `PIN_DHT` / `PIN_I2C_*` | 4 / 27 / 21, 22 | wiring |
| `TZ_INFO` | `IST-5:30` | POSIX time zone, e.g. `GMT0BST,M3.5.0/1,M10.5.0` for the UK |
| `SENSOR_INTERVAL_MS` | 3000 | DHT11 read period |
| `SENSOR_STALE_MS` | 30000 | report "no data" after this long without a good read |
| `IR_MIN_GAP_MS` | 250 | gap between consecutive IR frames |
| `SCHEDULE_TEMP_DELAY_MS` | 1500 | wait after a timer's power-on before sending its temperature |

Runtime settings (auto mode, timers, API key) are changed through the API or app, not by recompiling.

## Sketch files

| Tab | Purpose |
|---|---|
| `SmartAC.ino` | `setup()` / `loop()`, wires everything together |
| `config.h` | pins, time zone, timings |
| `schedule.*`, `auto_controller.*`, `ir_code.*` | **hardware-independent logic**, unit-tested on a PC |
| `ir_transmitter.*` | 38 kHz carrier (LEDC) + raw mark/space timing |
| `ir_controller.*` | stores, validates and sends IR codes |
| `default_ir_codes.h` | built-in codes, **generated**: don't edit by hand |
| `api_server.*` | REST API v1 |
| `network_manager.*` | Wi-Fi setup portal, mDNS, OTA |
| `sensor_manager.*`, `time_service.*` | DHT11; DS3231 + NTP clock |
| `settings.*`, `schedule_store.*`, `event_log.*` | saved settings, timers, activity log |
| `data/irCodes.json` | source of the built-in codes (not compiled) |

## Unit tests (optional, on your PC)

The hardware-independent logic has 15 tests that run without an ESP32:
```bash
cd firmware/tests
make            # needs g++ (Linux/macOS; on Windows use WSL or MSYS2)
```
CI runs these, and also compiles the sketch with arduino-cli on ESP32 cores 2.0.17 and 3.3.12.

## Adding a feature

1. Put the decision logic in a hardware-independent file (no `Arduino.h`) and add tests to `firmware/tests/test_main.cpp`.
2. Connect it to the hardware/network in the other tabs.
3. Add any endpoint to `api_server.cpp`, `docs/API.md`, `docs/openapi.yaml` and `app/src/api/`.
4. Bump `FIRMWARE_VERSION` in `config.h` and add a line to `CHANGELOG.md`.

## Troubleshooting

| Problem | Fix |
|---|---|
| `xxx.h: No such file or directory` | A library is missing (see step 1.4) |
| `Sketch too big` | Set Partition Scheme to **Minimal SPIFFS** |
| `IRremoteESP8266 … timerBegin` errors | This sketch doesn't use that library. Make sure you opened `firmware/SmartAC/SmartAC.ino` and not an old v1 sketch |
| Stuck at `Connecting….` | Hold **BOOT** while the upload starts |
| No log lines, only the banner | Set *Core Debug Level* to **Info** |
| AC doesn't respond | Check the LED through a phone camera; aim at the AC; use the 47 Ω resistor (HARDWARE.md) |
