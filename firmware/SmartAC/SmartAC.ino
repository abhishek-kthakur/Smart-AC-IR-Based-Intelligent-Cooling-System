// Smart AC – IR based intelligent cooling controller
// ESP32 + DHT11 + DS3231 + IR LED.  See README.md and docs/.
#include <Arduino.h>
#include <LittleFS.h>
#include <esp_attr.h>
#include <esp_system.h>

#include "api_server.h"
#include "app_context.h"
#include "button_gesture.h"
#include "config.h"
#include "schedule_store.h"

static AppContext ctx;
static ApiServer api(ctx);
static smartac::ButtonGesture button;

// Survives software resets (watchdog, OTA, API reboot) but not power loss.
// Remembers which minute the scheduler already handled, so a reboot inside a
// schedule's minute does not fire that schedule a second time.
static constexpr uint32_t kRtcMagic = 0x5AC0FFEE;
RTC_NOINIT_ATTR static uint32_t rtcMagic;
RTC_NOINIT_ATTR static int64_t rtcLastMinuteKey;

static smartac::HasCode hasCode() {
  return [](const std::string& name) { return ctx.ir.has(name.c_str()); };
}

// ---------------------------------------------------------------- actions
static void queuePlan(const std::vector<smartac::IrStep>& steps, const char* source) {
  if (steps.empty()) return;
  if (!ctx.irQueue.push(steps, millis())) {
    ctx.events.add(source, "IR queue full - command dropped");
  }
}

// Sends at most one due IR step per loop pass, so loop() never blocks for long.
static void drainIrQueue() {
  smartac::IrStep step;
  if (!ctx.irQueue.pop(millis(), step)) return;
  const bool ok = ctx.ir.send(step.code.c_str());
  ctx.events.add(step.source.c_str(), ok ? String(step.note.c_str()) : "IR code '" + String(step.code.c_str()) + "' missing");
}

static void runSchedules() {
  if (!ctx.clock.valid()) return;
  for (const auto& s : ctx.scheduler.due(ctx.clock.now())) {
    std::string problem;
    const auto steps = smartac::planSchedule(s, hasCode(), &problem);
    if (steps.empty()) ctx.events.add("schedule", problem.c_str());
    queuePlan(steps, "schedule");
  }
  rtcLastMinuteKey = ctx.scheduler.lastMinuteKey();
}

static void runAutoMode() {
  const smartac::AutoDecision d = ctx.autoCtl.update(ctx.sensors.temperatureC(), millis());
  if (!d.sendCommand) return;
  const int target = ctx.autoCtl.config().target;
  ctx.events.add("auto", "room " + String(ctx.sensors.temperatureC(), 1) + "C above threshold");
  const auto steps = smartac::planCooling(target, "auto", hasCode());
  if (steps.empty()) ctx.events.add("auto", "no usable IR code (need temp_" + String(target) + ", mode_cool or poweron)");
  queuePlan(steps, "auto");
}

// Erase Wi-Fi, API key, settings and schedules (IR codes are kept).
static void factoryReset() {
  log_w("Factory reset");
  ctx.settings.factoryReset();
  WifiService::eraseCredentials();
  LittleFS.remove(SCHEDULES_PATH);
  rtcMagic = 0;
  delay(300);
  ESP.restart();
}

static void checkButton() {
  switch (button.update(digitalRead(PIN_RESET_BUTTON) == LOW, millis())) {
    case smartac::ButtonAction::OpenPortal:
      ctx.events.add("system", "setup portal opened from BOOT button");
      ctx.network.openPortal();
      break;
    case smartac::ButtonAction::FactoryReset:
      factoryReset();
      break;
    case smartac::ButtonAction::None:
      break;
  }
}

// Status LED:
//   solid on          online
//   slow blink (1 Hz) Wi-Fi offline
//   double flash      setup portal open
//   button held:      dim flicker <2 s, steady on 2-5 s (release = portal), fast blink 5-10 s (keep holding = reset)
static void updateStatusLed() {
  const uint32_t now = millis();
  bool on;
  switch (button.feedback(now)) {
    case smartac::ButtonFeedback::Holding: on = (now / 50) % 4 == 0; break;
    case smartac::ButtonFeedback::PortalArmed: on = true; break;
    case smartac::ButtonFeedback::ResetCountdown: on = (now / 100) % 2; break;
    default:
      if (ctx.network.portalActive()) {
        const uint32_t phase = now % 1500;
        on = phase < 100 || (phase > 250 && phase < 350);
      } else {
        on = ctx.network.connected() || (now / 1000) % 2;
      }
  }
  digitalWrite(PIN_STATUS_LED, on ? HIGH : LOW);
}

// The setup portal runs its own web server on port 80.
static void syncApiWithPortal() {
  if (ctx.network.portalActive()) api.suspend();
  else api.resume();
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
  ctx.clock.begin(ctx.settings.timeZone());
  ctx.sensors.begin();
  ctx.ir.begin();
  ctx.autoCtl.configure(ctx.settings.autoConfig());

  std::vector<smartac::Schedule> schedules;
  if (schedule_store::load(schedules)) ctx.scheduler.setSchedules(schedules);

  const esp_reset_reason_t reason = esp_reset_reason();
  if (rtcMagic == kRtcMagic && reason != ESP_RST_POWERON && reason != ESP_RST_BROWNOUT) {
    ctx.scheduler.restoreLastMinuteKey(rtcLastMinuteKey);
  }
  rtcMagic = kRtcMagic;
  rtcLastMinuteKey = ctx.scheduler.lastMinuteKey();

  Serial.printf("Hostname : %s\n", ctx.settings.hostname().c_str());
  Serial.printf("API key  : %s\n", ctx.settings.apiKey().c_str());
  Serial.printf("Timezone : %s\n", ctx.settings.timeZone().c_str());

  ctx.network.begin();  // returns at once; connects in the background
  ctx.clock.startNtp();
  api.begin();
  syncApiWithPortal();

  Serial.printf("Ready    : http://%s.local (IP is printed when Wi-Fi connects)\n", ctx.settings.hostname().c_str());
  ctx.events.add("system", String("boot, firmware ") + FIRMWARE_VERSION + ", " + String(ctx.ir.count()) +
                               " IR codes, " + String(schedules.size()) + " schedules");

  enableLoopWDT();  // resets the chip if loop() ever hangs
}

void loop() {
  api.loop();
  ctx.network.loop();
  syncApiWithPortal();
  ctx.sensors.loop();
  ctx.clock.loop();

  static uint32_t lastControl = 0;
  if (millis() - lastControl >= CONTROL_INTERVAL_MS) {
    lastControl = millis();
    runAutoMode();
    runSchedules();
  }
  drainIrQueue();

  checkButton();
  updateStatusLed();

  if (ctx.rebootRequested && (int32_t)(millis() - ctx.rebootAtMs) >= 0) ESP.restart();
}
