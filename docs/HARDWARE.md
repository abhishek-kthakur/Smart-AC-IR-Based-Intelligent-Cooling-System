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
I ≈ (5 − 1.3 − 0.2) / 47 Ω ≈ **75 mA peak**. The 38 kHz carrier has about a 33 % duty cycle and frames last about 150 ms, so the average current is far below the LED's 100 mA continuous rating. This is what gives reliable control from 5–7 m.

## Placement

- Point the LED at the AC's receiver window (usually behind the display). Line of sight is best, but a bounce off a light-coloured wall usually works.
- Keep the DHT11 **away from the AC's air flow and from the ESP32 itself**. Otherwise the auto mode reacts to cold air instead of the room temperature. About 1 m below the AC on a side wall works well.
- Use an enclosure with vents. The ESP32 warms up the air inside a sealed box by 2–4 °C.

## Testing the hardware

1. **IR LED:** look at it through a phone camera while sending a code. It should flash purple. (Many front cameras show IR better.)
2. **Sensor:** `GET /api/v1/status` → `sensor.healthy` must be `true`.
3. **RTC:** `time.rtc` must be `true`. After one boot with internet, unplug for a minute: the clock should still be right on the next boot.
