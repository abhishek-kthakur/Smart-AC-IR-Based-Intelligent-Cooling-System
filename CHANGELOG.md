# Changelog

All notable changes are listed here. Format: [Keep a Changelog](https://keepachangelog.com/), versioning: [SemVer](https://semver.org/).

## [Unreleased]

### Fixed
- Firmware: renamed the Wi-Fi class `NetworkManager` → `WifiService`. ESP32 Arduino core 3.x defines its own global `NetworkManager`, which broke the core 3.3.12 build
- App: the API client called the global `fetch` detached, which browsers reject ("Illegal invocation"), so web builds always showed devices as offline

### Added
- `tools/device_simulator.py`: the full REST API v1 on a PC (same API-key check, validation and errors), to run the app without hardware
- Docs: end-to-end walkthrough (`docs/HOW_IT_WORKS.md`), wiring diagram, power-system section, v2 app screenshots, 2025 prototype photos

## [2.0.0] – 2026-11-28

Full rebuild of the 2025 ELITE project, after the original source code was lost.

### Firmware
- Arduino IDE sketch (`firmware/SmartAC`); hardware-independent logic with 15 PC unit tests (`firmware/tests`)
- Own 38 kHz IR transmitter (LEDC) replacing IRremoteESP8266, which fails on ESP32 core 3.x; builds on cores 2.x and 3.x
- IR codes built into the firmware (`default_ir_codes.h`, generated) and merged into flash on boot, so no file-system upload is needed
- Wi-Fi setup through a captive portal (WiFiManager), so no credentials are in the source
- Per-device API key (auto-generated, stored in NVS) required on every API call except `/health`
- Versioned REST API `/api/v1` with consistent JSON errors (see `docs/API.md`)
- Schedules stored on the device and fired from the DS3231 RTC (system clock seeded from the RTC, corrected by NTP)
- Auto mode with hysteresis + cooldown; falls back to `poweron` if a `temp_N` code is missing
- OTA firmware updates, mDNS (`smartac-xxxxxx.local`), loop watchdog, factory reset (hold BOOT 5 s)
- LittleFS with atomic writes for IR codes and schedules; event log at `/api/v1/events`
- DHT11 moved from GPIO 15 (strapping pin) to GPIO 27

### App
- Expo SDK 58 + Expo Router + TypeScript (strict)
- API keys stored in the OS keystore (expo-secure-store)
- Buttons are disabled when the device lacks the matching IR code
- Polling pauses when the screen is hidden or the app is in the background
- Device info and activity log screen; ESLint + Prettier + Jest (13 tests)

### Tools
- `tools/ir_tools.py`: convert captures, validate, decode, diff, generate firmware header, upload (9 tests)
- Blue Star capture of 13-07-2025 committed as source of truth for `irCodes.json`

## [1.0.0] – 2025
- Original ELITE Project Scheme submission (ESP32 + DHT11 + DS3231 + React Native app).
