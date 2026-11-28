// Wi-Fi provisioning (captive portal), mDNS and OTA updates.
#pragma once

#include <Arduino.h>

class Settings;

class NetworkManager {
 public:
  explicit NetworkManager(Settings& settings) : settings_(settings) {}

  // Blocks until connected. If no credentials are stored (or they fail),
  // opens the "SmartAC-Setup-xxxxxx" access point with a setup page.
  void begin();
  void loop();

  bool connected() const;
  String ip() const;
  int rssi() const;

  // Erases stored Wi-Fi credentials.
  static void eraseCredentials();

 private:
  Settings& settings_;
  bool wasConnected_ = false;
  uint32_t lastChangeMs_ = 0;
};
