#include "network_manager.h"

#include <ArduinoOTA.h>
#include <ESPmDNS.h>
#include <WiFi.h>

#include "config.h"
#include "settings.h"

namespace {
constexpr uint32_t kReconnectKickMs = 60000UL;  // nudge the Wi-Fi driver if auto-reconnect stalls
constexpr int kApiKeyFieldLength = 33;          // 32 chars + NUL
}  // namespace

WifiService::WifiService(Settings& settings)
    : settings_(settings),
      keyParam_("apikey", "Device API key (8-32 letters/digits; enter this in the app)", "", kApiKeyFieldLength) {}

void WifiService::begin() {
  WiFi.mode(WIFI_STA);
  WiFi.setHostname(settings_.hostname().c_str());
  WiFi.setAutoReconnect(true);

  wm_.setConfigPortalBlocking(false);
  wm_.setTitle("Smart AC Setup");
  wm_.setShowPassword(false);
  wm_.addParameter(&keyParam_);
  wm_.setSaveParamsCallback([this] { applyPortalApiKey(); });
  wm_.setSaveConfigCallback([this] { applyPortalApiKey(); });

  if (wm_.getWiFiIsSaved()) {
    log_i("Connecting to saved Wi-Fi in the background");
    WiFi.begin();  // uses the credentials stored in NVS by the portal
  } else {
    log_i("No Wi-Fi saved - starting first-time setup portal");
    startPortal(true);
  }
  lastChangeMs_ = millis();
}

void WifiService::openPortal() {
  if (portal_) return;
  startPortal(false);
}

void WifiService::startPortal(bool firstSetup) {
  // Physical access (BOOT button) or a factory-fresh device: showing the key is fine.
  keyParam_.setValue(settings_.apiKey().c_str(), kApiKeyFieldLength);
  // First setup waits forever; an on-demand portal closes itself.
  wm_.setConfigPortalTimeout(firstSetup ? 0 : SETUP_PORTAL_TIMEOUT_S);
  const String apName = String(SETUP_AP_PREFIX) + settings_.hostname().substring(8);
  log_i("Setup portal open: join Wi-Fi \"%s\", then http://192.168.4.1", apName.c_str());
  wm_.startConfigPortal(apName.c_str());
  portal_ = true;
}

void WifiService::applyPortalApiKey() {
  const String newKey = keyParam_.getValue();
  if (newKey.isEmpty() || newKey == settings_.apiKey()) return;
  if (settings_.setApiKey(newKey)) {
    log_i("API key updated from setup portal");
    updateOtaPassword();
  } else {
    log_w("API key from setup portal rejected (must be 8-32 letters/digits)");
  }
}

void WifiService::onConnected() {
  log_i("Online: http://%s.local  (%s)", settings_.hostname().c_str(), WiFi.localIP().toString().c_str());
  if (servicesStarted_) return;
  servicesStarted_ = true;

  if (MDNS.begin(settings_.hostname().c_str())) {
    MDNS.addService("http", "tcp", HTTP_PORT);
    MDNS.addServiceTxt("http", "tcp", "device", "smartac");
    MDNS.addServiceTxt("http", "tcp", "version", FIRMWARE_VERSION);
  }

  ArduinoOTA.setHostname(settings_.hostname().c_str());
  updateOtaPassword();
  ArduinoOTA.onStart([]() { log_i("OTA update started"); });
  ArduinoOTA.onEnd([]() { log_i("OTA update finished"); });
  ArduinoOTA.onError([](ota_error_t e) { log_e("OTA error %u", (unsigned)e); });
  ArduinoOTA.begin();
}

void WifiService::updateOtaPassword() { ArduinoOTA.setPassword(settings_.apiKey().c_str()); }

void WifiService::loop() {
  if (portal_) {
    wm_.process();
    if (!wm_.getConfigPortalActive()) {
      portal_ = false;
      log_i("Setup portal closed");
      if (!connected() && wm_.getWiFiIsSaved()) WiFi.begin();
    }
  }
  if (servicesStarted_) ArduinoOTA.handle();

  const bool c = connected();
  if (c != wasConnected_) {
    wasConnected_ = c;
    lastChangeMs_ = millis();
    if (c) onConnected();
    else log_w("Wi-Fi lost - auto-reconnecting (schedules keep running)");
  }
  // Safety net: if auto-reconnect has not worked for a while, kick it.
  if (!c && !portal_ && wm_.getWiFiIsSaved() && millis() - lastChangeMs_ > kReconnectKickMs) {
    lastChangeMs_ = millis();
    log_i("Retrying Wi-Fi");
    WiFi.reconnect();
  }
}

bool WifiService::connected() const { return WiFi.status() == WL_CONNECTED; }
String WifiService::ip() const { return connected() ? WiFi.localIP().toString() : String(); }
int WifiService::rssi() const { return connected() ? WiFi.RSSI() : 0; }
String WifiService::ssid() const { return connected() ? WiFi.SSID() : String(); }

void WifiService::eraseCredentials() {
  WiFiManager wm;
  wm.resetSettings();
}
