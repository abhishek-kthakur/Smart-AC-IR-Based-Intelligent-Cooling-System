// Wall-clock time: DS3231 RTC (kept in UTC) + NTP, exposed as local time.
// On boot the system clock is seeded from the RTC, so schedules work without
// internet. Whenever NTP syncs, the RTC is corrected.
#pragma once

#include <Arduino.h>
#include <RTClib.h>

#include "schedule.h"

class TimeService {
 public:
  void begin();      // call before Wi-Fi
  void startNtp();   // call after Wi-Fi connects
  void loop();       // writes NTP time to the RTC when a sync happened

  bool valid() const;
  bool rtcPresent() const { return rtcOk_; }
  bool ntpSynced() const { return ntpSynced_; }
  smartac::LocalTime now() const;
  String isoLocal() const;  // "2026-11-28T23:30:00+05:30"

 private:
  static void onNtpSync(struct timeval* tv);
  static volatile bool pendingRtcWrite_;
  RTC_DS3231 rtc_;
  bool rtcOk_ = false;
  bool ntpSynced_ = false;
};
