// Persistent device settings stored in NVS (survive reflashing the app).
#pragma once

#include <Arduino.h>

#include "auto_controller.h"

class Settings {
 public:
  void begin();

  const String& apiKey() const { return apiKey_; }
  bool setApiKey(const String& key);  // validates: 8-32 chars [A-Za-z0-9]

  const String& hostname() const { return hostname_; }

  const smartac::AutoConfig& autoConfig() const { return auto_; }
  void saveAutoConfig(const smartac::AutoConfig& c);

  // Erases all settings in this namespace (Wi-Fi credentials are erased separately).
  void factoryReset();

  static bool isValidApiKey(const String& key);

 private:
  static String generateApiKey();
  String apiKey_;
  String hostname_;
  smartac::AutoConfig auto_;
};
