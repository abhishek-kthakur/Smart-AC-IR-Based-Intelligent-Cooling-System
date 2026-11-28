# Hardware

## Bill of materials

| Qty | Part | Notes |
|---|---|---|
| 1 | ESP32 DevKit v1 (ESP-WROOM-32, 4 MB flash) | any 38-pin or 30-pin DevKit |
| 1 | DHT11 module (3-pin, with pull-up) | bare 4-pin sensor: add a 10 kΩ pull-up from DATA to 3.3 V |
| 1 | DS3231 RTC module + CR2032 cell | keeps time across power cuts |
| 1–2 | IR LED, 940 nm, 5 mm | two in series widen coverage (then use 22–33 Ω) |
| 1 | 2N2222 (or BC547 / S8050) NPN transistor | drives the LED at about 70 mA peak |
| 1 | 1 kΩ resistor | transistor base |
| 1 | 47 Ω resistor (100 Ω for shorter range) | LED current limit |
| — | Power: 5 V USB adapter, **or** TP4056 + 18650 + 5 V boost | the boost module must supply ≥ 500 mA |
| — | **For capturing codes only:** Arduino Uno + TSOP1838 (38 kHz receiver) | see IR_CODES.md |

## Wiring

![Wiring diagram](images/wiring.svg)

![The 2025 breadboard prototype](images/v1-breadboard.jpg)

| From | To | Note |
|---|---|---|
| ESP32 **GPIO 4** | 1 kΩ → 2N2222 **base** | IR output |
| 2N2222 **emitter** | GND | |
| 2N2222 **collector** | IR LED **cathode (−, short leg, flat side)** | |
| IR LED **anode (+)** | 47 Ω → **5 V (VIN)** | uses the 5 V rail, not 3.3 V |
| DHT11 **DATA** | ESP32 **GPIO 27** | moved from GPIO 15 in v1: 15 is a boot-strapping pin |
| DHT11 VCC / GND | 3.3 V / GND | |
| DS3231 **SDA / SCL** | ESP32 **GPIO 21 / 22** | |
| DS3231 VCC / GND | 3.3 V / GND | |
| On-board LED (GPIO 2) | — | status: solid = online, slow blink = offline, fast blink = reset button held |
| BOOT button (GPIO 0) | — | hold 5 s → factory reset |

```
            5V ──[47Ω]──►|── IR LED ──┐
                                      │ C
 GPIO4 ──[1kΩ]───────────────────── B │ 2N2222
                                      │ E
                                     GND
```

Pins can be changed in the `config.h` tab of the sketch. Avoid GPIO 0, 2, 5, 12 and 15, which are strapping pins, and GPIO 34–39, which are input only.

## IR LED current

The transistor saturates (V<sub>CE</sub> ≈ 0.2 V) and the IR LED drops V<sub>F</sub> ≈ 1.3 V:
I ≈ (5 − 1.3 − 0.2) / 47 Ω ≈ **75 mA peak**. The 38 kHz carrier has about a 33 % duty cycle and frames last 170–185 ms, so the average current is far below the LED's 100 mA continuous rating. This is what gives reliable control from 5–7 m.

## Power system

The device runs from either a 5 V USB adapter or a battery pack. The battery pack keeps it running through power cuts and lets it sit anywhere in the room.

```
 USB 5V ──► TP4056 (charger + DW01 protection) ──► 18650 cell (3.0–4.2 V)
                                │ OUT+ / OUT−
                                ▼
                       5 V boost module (≥ 500 mA)
                                │
                                ▼
                 ESP32 VIN (5 V) ──► on-board 3.3 V regulator ──► ESP32, DHT11, DS3231
                       │
                       └──► 47 Ω ──► IR LED (5 V rail, switched by the 2N2222)
```

| Part | Role | Notes |
|---|---|---|
| TP4056 module **with protection** (the version with DW01 + 8205A chips, 6 pins) | charges the 18650 at up to 1 A to 4.2 V and protects it from over-discharge (~2.5 V), overcharge and short circuits | take the load from **OUT+ / OUT−**, never directly from the B+ / B− cell pads |
| 18650 Li-ion cell | energy store | use a genuine cell (e.g. 2500–3000 mAh); never a cell with a dented or torn wrapper |
| 5 V boost converter | raises 3.0–4.2 V to the 5 V the ESP32 board and IR LED need | must supply ≥ 500 mA: Wi-Fi transmit peaks are ~250–400 mA |

**Rough battery life (estimate, not measured).** The ESP32 with Wi-Fi connected averages about 100–130 mA at 5 V. With a 2600 mAh cell and ~85 % boost efficiency:
2.6 Ah × 3.7 V × 0.85 ÷ (5 V × 0.12 A) ≈ **13–14 hours**. That's enough to ride out power cuts, but the battery pack is a backup supply, not something to run on all the time. For permanent installation use a 5 V USB adapter and keep the battery as a UPS.

**Safety:** the device never touches mains power. It talks to the AC only by infrared, so there is no wiring inside the AC.

## Placement

- Point the LED at the AC's receiver window (usually behind the display). Line of sight is best, but a bounce off a light-coloured wall usually works.
- Keep the DHT11 **away from the AC's air flow and from the ESP32 itself**. Otherwise the auto mode reacts to cold air instead of the room temperature. About 1 m below the AC on a side wall works well.
- Use an enclosure with vents. The ESP32 warms up the air inside a sealed box by 2–4 °C.

## Testing the hardware

1. **IR LED:** look at it through a phone camera while sending a code. It should flash purple. (Many front cameras show IR better.)
2. **Sensor:** `GET /api/v1/status` → `sensor.healthy` must be `true`.
3. **RTC:** `time.rtc` must be `true`. After one boot with internet, unplug for a minute: the clock should still be right on the next boot.
