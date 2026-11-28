// Compile-time configuration. Runtime settings (Wi-Fi, API key, auto mode)
// are stored in NVS and set through the setup portal / REST API.
#pragma once

#define FIRMWARE_VERSION "2.0.0"

// ---- Pins (ESP32 DevKit v1) ----
#define PIN_IR_LED        4   // -> 1k -> 2N2222 base
#define PIN_DHT          27   // DHT11 data (avoid strapping pins 0/2/5/12/15)
#define PIN_I2C_SDA      21   // DS3231
#define PIN_I2C_SCL      22
#define PIN_STATUS_LED    2   // on-board LED
#define PIN_RESET_BUTTON  0   // BOOT button: hold 5 s for factory reset

#define DHT_MODEL DHT11

// ---- Time ----
// POSIX TZ string. India: "IST-5:30". See docs/FIRMWARE.md for others.
#define TZ_INFO "IST-5:30"
#define NTP_SERVER_1 "pool.ntp.org"
#define NTP_SERVER_2 "time.google.com"

// ---- Timing ----
#define SENSOR_INTERVAL_MS       3000UL    // DHT11 needs >= 1 s between reads
#define SENSOR_STALE_MS         30000UL    // report no data after this long without a good read
#define CONTROL_INTERVAL_MS      1000UL
#define IR_MIN_GAP_MS             250UL    // gap between consecutive IR frames
#define SCHEDULE_TEMP_DELAY_MS   1500UL    // wait after power-on before setting temperature
#define FACTORY_RESET_HOLD_MS    5000UL
#define SETUP_PORTAL_TIMEOUT_S    300

// ---- Network ----
#define HTTP_PORT 80
#define SETUP_AP_PREFIX "SmartAC-Setup-"

// ---- Files (LittleFS) ----
#define IR_CODES_PATH  "/irCodes.json"
#define SCHEDULES_PATH "/schedules.json"
