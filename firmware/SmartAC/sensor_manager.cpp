#include "sensor_manager.h"

#include "config.h"

SensorManager::SensorManager() : dht_(PIN_DHT, DHT_MODEL) {}

void SensorManager::begin() {
  dht_.begin();
  lastReadMs_ = millis();  // DHT needs ~1 s after power-up
}

void SensorManager::loop() {
  const uint32_t now = millis();
  if (now - lastReadMs_ < SENSOR_INTERVAL_MS) return;
  lastReadMs_ = now;

  const float t = dht_.readTemperature();
  const float h = dht_.readHumidity();
  // DHT11 range: 0-50 °C, 20-90 %RH. Reject obvious garbage.
  if (!isnan(t) && !isnan(h) && t > -5 && t < 60 && h >= 0 && h <= 100) {
    temp_ = t;
    hum_ = h;
    lastOkMs_ = now;
    everOk_ = true;
    failures_ = 0;
  } else {
    ++failures_;
    if (failures_ == 3 || failures_ % 20 == 0) log_w("DHT11 read failed (%u in a row)", failures_);
  }
}

bool SensorManager::healthy() const {
  return everOk_ && (millis() - lastOkMs_) < SENSOR_STALE_MS;
}

float SensorManager::temperatureC() const { return healthy() ? temp_ : NAN; }
float SensorManager::humidityPct() const { return healthy() ? hum_ : NAN; }
uint32_t SensorManager::ageMs() const { return everOk_ ? millis() - lastOkMs_ : UINT32_MAX; }
