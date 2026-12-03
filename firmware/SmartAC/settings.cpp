#include "settings.h"

#include <Preferences.h>

#include "config.h"
#include "tz.h"
#if __has_include(<esp_random.h>)
#include <esp_random.h>
#else
#include <esp_system.h>
#endif

namespace {
constexpr const char* kNs = "smartac";
}

void Settings::begin() {
  // Hostname derived from the chip MAC, e.g. "smartac-a1b2c3"
  const uint64_t mac = ESP.getEfuseMac();
  char host[24];
  snprintf(host, sizeof(host), "smartac-%02x%02x%02x",
           (uint8_t)(mac >> 24), (uint8_t)(mac >> 32), (uint8_t)(mac >> 40));
  hostname_ = host;

  Preferences p;
  p.begin(kNs, false);
  apiKey_ = p.getString("apiKey", "");
  if (!isValidApiKey(apiKey_)) {
    apiKey_ = generateApiKey();
    p.putString("apiKey", apiKey_);
    log_i("Generated new API key");
  }
  auto_.enabled = p.getBool("autoEn", false);
  auto_.threshold = p.getFloat("autoThr", 28.0f);
  auto_.hysteresis = p.getFloat("autoHys", 1.0f);
  auto_.target = p.getUChar("autoTgt", 22);
  timeZone_ = p.getString("tz", TZ_INFO);
  p.end();

  if (!smartac::isValidPosixTz(timeZone_.c_str())) {
    log_w("Stored timezone invalid, using %s", TZ_INFO);
    timeZone_ = TZ_INFO;
  }

  if (!smartac::validateAutoConfig(auto_)) {
    log_w("Stored auto config invalid, using defaults");
    auto_ = smartac::AutoConfig{};
  }
}

bool Settings::isValidApiKey(const String& key) {
  if (key.length() < 8 || key.length() > 32) return false;
  for (size_t i = 0; i < key.length(); ++i) {
    if (!isalnum((unsigned char)key[i])) return false;
  }
  return true;
}

bool Settings::setApiKey(const String& key) {
  if (!isValidApiKey(key)) return false;
  apiKey_ = key;
  Preferences p;
  p.begin(kNs, false);
  p.putString("apiKey", key);
  p.end();
  return true;
}

String Settings::rotateApiKey() {
  const String key = generateApiKey();
  setApiKey(key);
  return key;
}

bool Settings::setTimeZone(const String& tz) {
  if (!smartac::isValidPosixTz(tz.c_str())) return false;
  timeZone_ = tz;
  Preferences p;
  p.begin(kNs, false);
  p.putString("tz", tz);
  p.end();
  return true;
}

void Settings::saveAutoConfig(const smartac::AutoConfig& c) {
  auto_ = c;
  Preferences p;
  p.begin(kNs, false);
  p.putBool("autoEn", c.enabled);
  p.putFloat("autoThr", c.threshold);
  p.putFloat("autoHys", c.hysteresis);
  p.putUChar("autoTgt", c.target);
  p.end();
}

void Settings::factoryReset() {
  Preferences p;
  p.begin(kNs, false);
  p.clear();
  p.end();
}

String Settings::generateApiKey() {
  static const char kChars[] = "abcdefghijkmnpqrstuvwxyzABCDEFGHJKLMNPQRSTUVWXYZ23456789";
  String key;
  for (int i = 0; i < 16; ++i) key += kChars[esp_random() % (sizeof(kChars) - 1)];
  return key;
}
