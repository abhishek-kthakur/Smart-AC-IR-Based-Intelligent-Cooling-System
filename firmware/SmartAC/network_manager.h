// Wi-Fi provisioning (captive portal), auto-reconnect, mDNS and OTA updates.
//
// Never blocks loop(): schedules and auto mode keep running from the RTC
// even when the router is down (e.g. after a power cut, routers usually boot
// slower than the ESP32).
//
// The setup portal (an open "SmartAC-Setup-xxxxxx" hotspot that shows the
// API key) opens only when
//   * no Wi-Fi credentials are stored yet (first setup), or
//   * someone holds the BOOT button for 2-5 s (physical access).
// It never opens by itself on a configured device, so a router outage does
// not expose the API key to people nearby.
#pragma once

#include <Arduino.h>
#include <WiFiManager.h>

class Settings;

// Named WifiService (not NetworkManager): ESP32 Arduino core 3.x already
// defines a global class NetworkManager in its Network library.
class WifiService {
 public:
  explicit WifiService(Settings& settings);

  void begin();  // returns immediately
  void loop();

  // Opens the setup portal for SETUP_PORTAL_TIMEOUT_S (settings are kept).
  void openPortal();
  bool portalActive() const { return portal_; }

  bool connected() const;
  String ip() const;
  int rssi() const;
  String ssid() const;

  // Call after the API key changed, so OTA uses the new password.
  void updateOtaPassword();

  // Erases stored Wi-Fi credentials.
  static void eraseCredentials();

 private:
  void startPortal(bool firstSetup);
  void onConnected();
  void applyPortalApiKey();

  Settings& settings_;
  WiFiManager wm_;
  WiFiManagerParameter keyParam_;
  bool portal_ = false;
  bool servicesStarted_ = false;
  bool wasConnected_ = false;
  uint32_t lastChangeMs_ = 0;
};
