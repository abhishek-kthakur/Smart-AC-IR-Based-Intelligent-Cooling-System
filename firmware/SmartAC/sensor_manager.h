// DHT11 polling with staleness detection.
#pragma once

#include <Arduino.h>
#include <DHT.h>

class SensorManager {
 public:
  SensorManager();
  void begin();
  void loop();

  // NAN when no valid reading within SENSOR_STALE_MS
  float temperatureC() const;
  float humidityPct() const;
  bool healthy() const;
  uint32_t ageMs() const;             // time since last good reading
  uint32_t consecutiveFailures() const { return failures_; }

 private:
  DHT dht_;
  float temp_ = NAN;
  float hum_ = NAN;
  uint32_t lastReadMs_ = 0;
  uint32_t lastOkMs_ = 0;
  bool everOk_ = false;
  uint32_t failures_ = 0;
};
