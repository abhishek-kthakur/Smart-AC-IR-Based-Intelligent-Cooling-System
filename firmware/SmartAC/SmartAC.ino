// Smart AC – IR based intelligent cooling controller
// ESP32 + DHT11 + DS3231 + IR LED.  See README.md and docs/.
#include <Arduino.h>
#include <LittleFS.h>

#include "api_server.h"
#include "app_context.h"
#include "config.h"
#include "schedule_store.h"

static AppContext ctx;
static ApiServer api(ctx);

// ---------------------------------------------------------------- actions
// Sets the AC temperature. Falls back to power-on if that temperature
// was never captured, and records which one happened.
static void applyTemperature(int celsius, const char* source) {
  if (ctx.ir.setTemperature(celsius)) {
    ctx.events.add(source, "set AC to " + String(celsius) + "C");
  } else if (ctx.ir.send("poweron")) {
    ctx.events.add(source, "temp_" + String(celsius) + " not captured - sent poweron instead");
  } else {
    ctx.events.add(source, "no usable IR code (need temp_" + String(celsius) + " or poweron)");
  }
}

static void runSchedules() {
  if (!ctx.clock.valid()) return;
  for (const auto& s : ctx.scheduler.due(ctx.clock.now())) {
    if (s.action == smartac::ScheduleAction::PowerOff) {
      const bool ok = ctx.ir.send("poweroff");
      ctx.events.add("schedule", String(s.id.c_str()) + (ok ? ": AC off" : ": poweroff code missing"));
    } else {
      const bool ok = ctx.ir.send("poweron");
      ctx.events.add("schedule", String(s.id.c_str()) + (ok ? ": AC on" : ": poweron code missing"));
      if (ok && s.temperature) {
        delay(SCHEDULE_TEMP_DELAY_MS);  // let the AC wake before sending the set-point
        applyTemperature(s.temperature, "schedule");
      }
    }
  }
}

static void runAutoMode() {
  const smartac::AutoDecision d = ctx.autoCtl.update(ctx.sensors.temperatureC(), millis());
  if (d.sendCommand) {
    const float t = ctx.sensors.temperatureC();
    ctx.events.add("auto", "room " + String(t, 1) + "C above threshold");
    applyTemperature(ctx.autoCtl.config().target, "auto");
  }
}

// Hold BOOT for 5 s: erase Wi-Fi, API key and settings (IR codes are kept).
static void checkFactoryReset() {
  static uint32_t pressedSince = 0;
  if (digitalRead(PIN_RESET_BUTTON) == LOW) {
    if (!pressedSince) pressedSince = millis();
    digitalWrite(PIN_STATUS_LED, (millis() / 100) % 2);  // fast blink while holding
    if (millis() - pressedSince > FACTORY_RESET_HOLD_MS) {
      log_w("Factory reset");
      ctx.settings.factoryReset();
      NetworkManager::eraseCredentials();
      LittleFS.remove(SCHEDULES_PATH);
      delay(300);
      ESP.restart();
    }
  } else {
    pressedSince = 0;
  }
}

static void updateStatusLed() {
  // Solid = online, slow blink = offline
  const bool on = ctx.network.connected() || (millis() / 1000) % 2;
  digitalWrite(PIN_STATUS_LED, on ? HIGH : LOW);
}

// ------------------------------------------------------------ setup/loop
void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.printf("\n=== Smart AC firmware %s ===\n", FIRMWARE_VERSION);

  pinMode(PIN_STATUS_LED, OUTPUT);
  pinMode(PIN_RESET_BUTTON, INPUT_PULLUP);

  if (!LittleFS.begin(true)) log_e("LittleFS mount failed");

  ctx.settings.begin();
  ctx.clock.begin();
  ctx.sensors.begin();
  ctx.ir.begin();
  ctx.autoCtl.configure(ctx.settings.autoConfig());

  std::vector<smartac::Schedule> schedules;
  if (schedule_store::load(schedules)) ctx.scheduler.setSchedules(schedules);

  Serial.printf("Hostname : %s\n", ctx.settings.hostname().c_str());
  Serial.printf("API key  : %s\n", ctx.settings.apiKey().c_str());

  ctx.network.begin();  // blocks until Wi-Fi is configured / connected
  ctx.clock.startNtp();
  api.begin();

  Serial.printf("Ready    : http://%s.local  /  http://%s\n", ctx.settings.hostname().c_str(),
                ctx.network.ip().c_str());
  ctx.events.add("system", String("boot, firmware ") + FIRMWARE_VERSION + ", " + String(ctx.ir.count()) +
                               " IR codes, " + String(schedules.size()) + " schedules");

  enableLoopWDT();  // resets the chip if loop() ever hangs
}

void loop() {
  api.loop();
  ctx.network.loop();
  ctx.sensors.loop();
  ctx.clock.loop();

  static uint32_t lastControl = 0;
  if (millis() - lastControl >= CONTROL_INTERVAL_MS) {
    lastControl = millis();
    runAutoMode();
    runSchedules();
    updateStatusLed();
  }

  checkFactoryReset();

  if (ctx.rebootRequested && (int32_t)(millis() - ctx.rebootAtMs) >= 0) ESP.restart();
}
