# Roadmap

| Priority | Item | Notes |
|---|---|---|
| High | Capture `temp_16` … `temp_30` | Unlocks the temperature picker, auto mode and timer temperatures |
| High | Custom PCB / enclosure | Replace the breadboard; KiCad design with vents and sensor away from the ESP32 |
| Medium | Reverse-engineer the Blue Star checksum (B9) | Then generate any state instead of capturing each one; see IR_CODES.md |
| Medium | In-app IR learning | TSOP1838 on the ESP32 (e.g. GPIO 14) read with the RMT peripheral; capture straight from the app, no Uno needed |
| Medium | MQTT + Home Assistant discovery | Remote control without port-forwarding, and voice assistants through HA |
| Medium | Energy monitoring | Non-invasive current transformer (SCT-013) for usage stats; isolated, no mains work |
| Low | Feedback sensor | Light sensor on the AC's display LED to confirm power state |
| Low | Multi-AC / other IR devices | Already supported by the API (any code name); app UI for custom buttons |
| Low | Signed OTA + HTTPS | See SECURITY.md |
