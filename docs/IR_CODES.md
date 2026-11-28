# IR codes

## Why raw codes

AC remotes don't send "button pressed" commands. **Every press sends the remote's whole state**: power, mode, temperature, fan, swing and a checksum. So we capture one frame per *state* we want to reproduce, store the raw timings, and replay them.

Code names the firmware and app understand:

| Name | Meaning | Status |
|---|---|---|
| `poweron`, `poweroff` | power | ✅ |
| `mode_cool`, `mode_fan`, `mode_dry`, `mode_auto` | mode | ✅ (`mode_fan` = fan mode at speed I) |
| `fan_low`, `fan_mid`, `fan_high` | fan speed | ✅ captured **in Fan mode**, so pressing them switches the AC to Fan mode |
| `swing_on`, `swing_off` | louvre swing | ✅ |
| `temp_16` … `temp_30` | Cool mode at that set-point | ❌ **capture these next** |

Any other `[a-z0-9_]` name (e.g. `turbo_on`) can be stored and sent through the API.

## Capturing new codes

1. Wire a TSOP1838 to an Arduino Uno: OUT → D3, VCC → 5 V, GND → GND.
2. Flash `tools/ir-capture-uno/ir-capture-uno.ino` (library: **IRremote** by ArminJo, v4.x) and open the Serial Monitor at 9600 baud.
3. Put the remote in the **exact state** you want (e.g. Cool, fan Auto, 24 °C). Then press a button that sends that state, from about 10 cm away.
4. Paste the output into a capture file in the same format as `tools/captures/bluestar_2025-07-13.txt`:
   ```
   Function: AC TEMP 24
   Captured Date: 29-11-2026
   Raw Length: 162

   RawData[] = {
   950, 650, 900, ...
   };
   ```
   Capture each state 2–3 times and keep a version that repeats. ±50 µs jitter is normal.
5. Convert, check and upload:
   ```bash
   python tools/ir_tools.py convert tools/captures/bluestar_temps.txt -o firmware/SmartAC/data/irCodes.json --merge
   python tools/ir_tools.py validate firmware/SmartAC/data/irCodes.json
   python tools/ir_tools.py header   firmware/SmartAC/data/irCodes.json   # build them into the sketch
   ```
   Then **re-upload the sketch** from the Arduino IDE. Or, without re-flashing:
   `python tools/ir_tools.py upload firmware/SmartAC/data/irCodes.json --host 192.168.1.50 --key YOURKEY`.
   Labels like `AC TEMP 24` become `temp_24` automatically.

**Tip for temperatures:** set the remote to Cool mode with the fan speed you normally use. Then step from 16 to 30 and capture each press. Those frames carry Cool mode and your fan speed, so `temp_24` also means "cooling, at my usual fan speed".

## Blue Star protocol analysis

Decoded with `python tools/ir_tools.py decode firmware/SmartAC/data/irCodes.json`.

- **Modulation:** 38 kHz, pulse-distance coding. Mark ≈ 950 µs; space ≈ 600 µs = `0`, ≈ 2600 µs = `1`.
- **No header pulse.** The frame starts straight away with data: 161 timings = 80 marks + 80 spaces = **80 bits = 10 bytes**.
- **Bytes (LSB first):**

| Code | B0 | B1 | B2 | B3 | B4 | B5 | B6 | B7 | B8 | B9 |
|---|---|---|---|---|---|---|---|---|---|---|
| poweron | CC | 47 | 01 | 38 | 91 | 90 | CC | 8E | 00 | 18 |
| poweroff | CC | 47 | 00 | 38 | E1 | E0 | AC | 8E | 00 | 59 |
| swing_on | CC | 47 | E1 | 38 | 61 | 60 | 6C | 8E | 00 | 28 |
| swing_off | CC | 47 | 01 | 38 | 21 | 20 | 1C | 8E | 00 | B8 |
| mode_auto | CC | 47 | 01 | 38 | 5D | 5C | 40 | 06 | 00 | 1F |
| mode_cool | CC | 11 | 01 | 38 | 5D | 5C | 40 | 06 | 00 | 4A |
| mode_dry | CC | 21 | 01 | 38 | 9D | 9C | C0 | 06 | 00 | EA |
| fan_low | CC | 81 | 01 | 08 | ED | EC | A0 | 06 | 00 | 16 |
| fan_mid | CC | 82 | 01 | 08 | 6D | 6C | 60 | 06 | 00 | 95 |
| fan_high | CC | 84 | 01 | 08 | 2D | 2C | 10 | 06 | 00 | D3 |

Observations:
- **B0 = `CC`** in every frame. This is the device / protocol ID.
- **B1** looks like mode + fan: low nibble `1`/`2`/`4` = fan speed I/II/III (`7` in auto); high nibble `1` = cool, `2` = dry, `8` = fan, `4` = auto.
- **B2 bit 0** = power (`00` in poweroff). `E1` in swing_on means the swing bits are in the high nibble.
- **B4 = B5 + 1** in every frame, so B5 is derived from B4 (probably a redundant copy of a field).
- **B9** is a checksum. Plain sum, XOR, nibble sum and their bit-reversed versions over B0–B8 **don't match**, so it's a custom checksum. Until it's worked out, **each temperature has to be captured** instead of generated. Once `temp_*` frames are captured, `ir_tools.py diff` shows which bits carry the temperature, and that may reveal the checksum. That would allow generating every state (see ROADMAP).
