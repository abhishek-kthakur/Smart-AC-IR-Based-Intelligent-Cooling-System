# Security model

Smart AC is designed for a **trusted home or lab Wi-Fi network**. It is not meant to be exposed to the internet.

| Area | What is done | Known limitation |
|---|---|---|
| Wi-Fi credentials | Entered in the setup portal and stored in ESP32 NVS. Never in source code. | NVS is not encrypted unless flash encryption is enabled. |
| API access | Every endpoint except `GET /api/v1/health` needs the `X-API-Key` header. The key is compared in constant time. | Plain HTTP, so anyone sniffing the same Wi-Fi can read the key. |
| API key on phone | Stored in the Android Keystore / iOS Keychain via `expo-secure-store`. | — |
| OTA updates | Protected by the same API key (`ArduinoOTA` password). | Firmware images are not signed. |
| Input validation | IR codes, schedules and auto settings are validated on the device before saving. Files are written atomically. | — |

**Do not port-forward the device.** For remote access, use a VPN to your home network (e.g. WireGuard / Tailscale), or the MQTT/cloud option in `docs/ROADMAP.md`.

**Rotating the API key:** hold BOOT for 5 seconds (factory reset), set Wi-Fi again in the portal and choose a new key, then update the key in the app (long-press the device → Edit).

To report a problem, open a private issue or contact the maintainers.
