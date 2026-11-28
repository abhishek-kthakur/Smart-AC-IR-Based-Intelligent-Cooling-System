#include "network_manager.h"

#include <ArduinoOTA.h>
#include <ESPmDNS.h>
#include <WiFi.h>
#include <WiFiManager.h>

#include "config.h"
#include "settings.h"

void NetworkManager::begin() {
  WiFi.mode(WIFI_STA);
  WiFi.setHostname(settings_.hostname().c_str());
  WiFi.setAutoReconnect(true);

  WiFiManager wm;
  // Let the user see / change the API key during setup.
  WiFiManagerParameter keyParam("apikey", "Device API key (8-32 letters/digits; enter this in the app)",
                                settings_.apiKey().c_str(), 32);
  wm.addParameter(&keyParam);
  wm.setConfigPortalTimeout(SETUP_PORTAL_TIMEOUT_S);
  wm.setTitle("Smart AC Setup");
  wm.setShowPassword(false);

  const String apName = String(SETUP_AP_PREFIX) + settings_.hostname().substring(8);
  log_i("Connecting to Wi-Fi (setup AP if needed: %s)", apName.c_str());
  if (!wm.autoConnect(apName.c_str())) {
    log_e("Wi-Fi setup timed out - restarting");
    delay(1000);
    ESP.restart();
  }

  const String newKey = keyParam.getValue();
  if (newKey != settings_.apiKey()) {
    if (settings_.setApiKey(newKey)) log_i("API key updated from setup portal");
    else log_w("API key from setup portal rejected (must be 8-32 letters/digits)");
  }

  if (MDNS.begin(settings_.hostname().c_str())) {
    MDNS.addService("http", "tcp", HTTP_PORT);
    MDNS.addServiceTxt("http", "tcp", "device", "smartac");
    MDNS.addServiceTxt("http", "tcp", "version", FIRMWARE_VERSION);
  }

  ArduinoOTA.setHostname(settings_.hostname().c_str());
  ArduinoOTA.setPassword(settings_.apiKey().c_str());
  ArduinoOTA.onStart([]() { log_i("OTA update started"); });
  ArduinoOTA.onEnd([]() { log_i("OTA update finished"); });
  ArduinoOTA.onError([](ota_error_t e) { log_e("OTA error %u", (unsigned)e); });
  ArduinoOTA.begin();

  wasConnected_ = true;
  log_i("Online: http://%s.local  (%s)", settings_.hostname().c_str(), WiFi.localIP().toString().c_str());
}

void NetworkManager::loop() {
  ArduinoOTA.handle();

  const bool c = connected();
  if (c != wasConnected_) {
    wasConnected_ = c;
    lastChangeMs_ = millis();
    if (c) log_i("Wi-Fi reconnected: %s", WiFi.localIP().toString().c_str());
    else log_w("Wi-Fi lost - auto-reconnecting");
  }
  // Safety net: if auto-reconnect has not worked for 2 minutes, kick it.
  if (!c && millis() - lastChangeMs_ > 120000UL) {
    lastChangeMs_ = millis();
    WiFi.reconnect();
  }
}

bool NetworkManager::connected() const { return WiFi.status() == WL_CONNECTED; }
String NetworkManager::ip() const { return WiFi.localIP().toString(); }
int NetworkManager::rssi() const { return WiFi.RSSI(); }

void NetworkManager::eraseCredentials() {
  WiFiManager wm;
  wm.resetSettings();
}
