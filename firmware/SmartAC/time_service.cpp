#include "time_service.h"

#include <Wire.h>
#include <esp_sntp.h>
#include <sys/time.h>
#include <time.h>

#include "config.h"

volatile bool TimeService::pendingRtcWrite_ = false;

void TimeService::begin(const String& tz) {
  setTimeZone(tz);

  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
  rtcOk_ = rtc_.begin(&Wire);
  if (!rtcOk_) {
    log_w("DS3231 not found - schedules need NTP");
    return;
  }
  if (rtc_.lostPower()) {
    log_w("RTC lost power - waiting for NTP to set it");
    return;
  }
  const DateTime utc = rtc_.now();
  if ((time_t)utc.unixtime() > kMinValidEpoch) {
    timeval tv{(time_t)utc.unixtime(), 0};
    settimeofday(&tv, nullptr);
    log_i("System clock set from RTC");
  }
}

void TimeService::setTimeZone(const String& tz) {
  tz_ = tz;
  setenv("TZ", tz_.c_str(), 1);
  tzset();
}

void TimeService::startNtp() {
  sntp_set_time_sync_notification_cb(&TimeService::onNtpSync);
  configTzTime(tz_.c_str(), NTP_SERVER_1, NTP_SERVER_2);
}

// Runs in the lwIP task: only set a flag, do I2C from loop().
void TimeService::onNtpSync(struct timeval*) { pendingRtcWrite_ = true; }

void TimeService::loop() {
  if (!pendingRtcWrite_) return;
  pendingRtcWrite_ = false;
  ntpSynced_ = true;
  const time_t utc = time(nullptr);
  if (rtcOk_ && utc > kMinValidEpoch) {
    rtc_.adjust(DateTime((uint32_t)utc));
    log_i("NTP sync - RTC updated");
  }
}

bool TimeService::valid() const { return time(nullptr) > kMinValidEpoch; }

smartac::LocalTime TimeService::now() const {
  const time_t t = time(nullptr);
  struct tm lt;
  localtime_r(&t, &lt);
  return smartac::LocalTime{lt.tm_year + 1900, (uint8_t)(lt.tm_mon + 1), (uint8_t)lt.tm_mday,
                            (uint8_t)lt.tm_hour, (uint8_t)lt.tm_min, (uint8_t)lt.tm_wday};
}

String TimeService::isoLocal() const {
  if (!valid()) return String();
  const time_t t = time(nullptr);
  struct tm lt;
  localtime_r(&t, &lt);
  char buf[32];
  strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%S%z", &lt);  // ...+0530
  String s(buf);
  if (s.length() >= 5) s = s.substring(0, s.length() - 2) + ":" + s.substring(s.length() - 2);
  return s;
}
