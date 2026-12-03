#include "api_server.h"

#include <WiFi.h>
#include <esp_system.h>

#include "ac_plan.h"
#include "app_context.h"
#include "config.h"
#include "schedule_store.h"
#include "tz.h"

namespace {
constexpr const char* kApiKeyHeader = "X-API-Key";

// Constant-time compare so the key can't be guessed by timing.
bool safeEquals(const String& a, const String& b) {
  if (a.length() != b.length()) return false;
  uint8_t diff = 0;
  for (size_t i = 0; i < a.length(); ++i) diff |= (uint8_t)(a[i] ^ b[i]);
  return diff == 0;
}

const char* resetReasonString() {
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON: return "power_on";
    case ESP_RST_SW: return "software";
    case ESP_RST_PANIC: return "panic";
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT: return "watchdog";
    case ESP_RST_BROWNOUT: return "brownout";
    case ESP_RST_DEEPSLEEP: return "deep_sleep";
    case ESP_RST_EXT: return "external";
    default: return "other";
  }
}
}  // namespace

ApiServer::ApiServer(AppContext& ctx) : ctx_(ctx), server_(HTTP_PORT) {}

void ApiServer::begin() {
  const char* headers[] = {kApiKeyHeader};
  server_.collectHeaders(headers, 1);

  server_.on("/api/v1/health", HTTP_GET, [this] { handleHealth(); });
  server_.on("/api/v1/status", HTTP_GET, [this] { handleStatus(); });
  server_.on("/api/v1/ir/send", HTTP_POST, [this] { handleSendIr(); });
  server_.on("/api/v1/ir/codes", HTTP_GET, [this] { handleListCodes(); });
  server_.on("/api/v1/ir/codes/raw", HTTP_GET, [this] { handleGetRawCodes(); });
  server_.on("/api/v1/ir/codes", HTTP_PUT, [this] { handlePutCodes(); });
  server_.on("/api/v1/auto", HTTP_GET, [this] { handleGetAuto(); });
  server_.on("/api/v1/auto", HTTP_PUT, [this] { handlePutAuto(); });
  server_.on("/api/v1/schedules", HTTP_GET, [this] { handleGetSchedules(); });
  server_.on("/api/v1/schedules", HTTP_PUT, [this] { handlePutSchedules(); });
  server_.on("/api/v1/events", HTTP_GET, [this] { handleEvents(); });
  server_.on("/api/v1/system/reboot", HTTP_POST, [this] { handleReboot(); });
  server_.on("/api/v1/settings", HTTP_GET, [this] { handleGetSettings(); });
  server_.on("/api/v1/settings", HTTP_PUT, [this] { handlePutSettings(); });
  server_.on("/api/v1/settings/rotate-key", HTTP_POST, [this] { handleRotateKey(); });

  server_.onNotFound([this] {
    if (server_.method() == HTTP_OPTIONS) {  // CORS preflight
      addCors();
      server_.send(204);
      return;
    }
    sendError(404, "not_found", "No such endpoint: " + server_.uri());
  });
  resume();
}

void ApiServer::suspend() {
  if (!running_) return;
  server_.stop();
  running_ = false;
  log_i("API paused while the setup portal is open");
}

void ApiServer::resume() {
  if (running_) return;
  server_.begin();
  running_ = true;
}

// ------------------------------------------------------------------ helpers
void ApiServer::addCors() {
  server_.sendHeader("Access-Control-Allow-Origin", "*");
  server_.sendHeader("Access-Control-Allow-Methods", "GET, POST, PUT, OPTIONS");
  server_.sendHeader("Access-Control-Allow-Headers", "Content-Type, X-API-Key");
}

void ApiServer::sendJson(int status, const JsonDocument& doc) {
  String out;
  serializeJson(doc, out);
  addCors();
  server_.send(status, "application/json", out);
}

void ApiServer::sendError(int status, const char* code, const String& message) {
  JsonDocument doc;
  doc["error"]["code"] = code;
  doc["error"]["message"] = message;
  sendJson(status, doc);
}

bool ApiServer::authorized() {
  return safeEquals(server_.header(kApiKeyHeader), ctx_.settings.apiKey());
}

bool ApiServer::requireAuth() {
  if (authorized()) return true;
  sendError(401, "unauthorized", "Missing or wrong X-API-Key header");
  return false;
}

bool ApiServer::parseBody(JsonDocument& doc) {
  if (!server_.hasArg("plain")) {
    sendError(400, "bad_request", "Request body is required");
    return false;
  }
  const DeserializationError err = deserializeJson(doc, server_.arg("plain"));
  if (err) {
    sendError(400, "bad_json", String("Invalid JSON: ") + err.c_str());
    return false;
  }
  return true;
}

void ApiServer::writeAuto(JsonObject o) {
  const auto& c = ctx_.settings.autoConfig();
  o["enabled"] = c.enabled;
  o["threshold"] = c.threshold;
  o["hysteresis"] = c.hysteresis;
  o["target"] = c.target;
  o["state"] = smartac::autoStateString(ctx_.autoCtl.state());
  o["targetCodeAvailable"] = ctx_.ir.has(("temp_" + String(c.target)));
  // The code auto mode will really send: temp_N, else mode_cool, else poweron.
  const std::string code = smartac::chooseCoolingCode(c.target, [this](const std::string& n) { return ctx_.ir.has(n.c_str()); });
  if (code.empty()) o["effectiveCode"] = nullptr; else o["effectiveCode"] = code.c_str();
}

// ----------------------------------------------------------------- handlers
void ApiServer::handleHealth() {
  JsonDocument doc;
  doc["status"] = "ok";
  doc["version"] = FIRMWARE_VERSION;
  doc["uptimeS"] = millis() / 1000;
  sendJson(200, doc);
}

void ApiServer::handleStatus() {
  if (!requireAuth()) return;
  JsonDocument doc;

  JsonObject dev = doc["device"].to<JsonObject>();
  dev["hostname"] = ctx_.settings.hostname();
  dev["version"] = FIRMWARE_VERSION;
  dev["ip"] = ctx_.network.ip();
  dev["rssi"] = ctx_.network.rssi();
  dev["uptimeS"] = millis() / 1000;
  dev["freeHeap"] = ESP.getFreeHeap();
  dev["resetReason"] = resetReasonString();

  JsonObject net = doc["network"].to<JsonObject>();
  net["ssid"] = ctx_.network.ssid();
  net["connected"] = ctx_.network.connected();

  JsonObject s = doc["sensor"].to<JsonObject>();
  const float t = ctx_.sensors.temperatureC();
  const float h = ctx_.sensors.humidityPct();
  if (isnan(t)) s["temperatureC"] = nullptr; else s["temperatureC"] = t;
  if (isnan(h)) s["humidityPct"] = nullptr; else s["humidityPct"] = h;
  s["healthy"] = ctx_.sensors.healthy();

  JsonObject tm = doc["time"].to<JsonObject>();
  tm["valid"] = ctx_.clock.valid();
  tm["local"] = ctx_.clock.isoLocal();
  tm["rtc"] = ctx_.clock.rtcPresent();
  tm["ntpSynced"] = ctx_.clock.ntpSynced();
  tm["timezone"] = ctx_.settings.timeZone();

  writeAuto(doc["auto"].to<JsonObject>());

  JsonObject ir = doc["ir"].to<JsonObject>();
  ir["lastCommand"] = ctx_.ir.lastCommand();
  ir["pending"] = (uint32_t)ctx_.irQueue.size();
  JsonArray codes = ir["codes"].to<JsonArray>();
  for (const auto& n : ctx_.ir.names()) codes.add(n);

  doc["schedules"] = (uint32_t)ctx_.scheduler.schedules().size();
  sendJson(200, doc);
}

void ApiServer::handleSendIr() {
  if (!requireAuth()) return;
  JsonDocument body;
  if (!parseBody(body)) return;
  const String code = body["code"] | "";
  if (code.isEmpty()) return sendError(400, "bad_request", "'code' is required");
  if (!ctx_.ir.send(code)) return sendError(404, "unknown_code", "IR code '" + code + "' is not stored on the device");
  ctx_.events.add("api", "sent " + code);
  JsonDocument doc;
  doc["ok"] = true;
  doc["code"] = code;
  sendJson(200, doc);
}

void ApiServer::handleListCodes() {
  if (!requireAuth()) return;
  JsonDocument doc;
  JsonArray arr = doc["codes"].to<JsonArray>();
  for (const auto& n : ctx_.ir.names()) arr.add(n);
  sendJson(200, doc);
}

void ApiServer::handleGetRawCodes() {
  if (!requireAuth()) return;
  addCors();
  server_.send(200, "application/json", ctx_.ir.rawJson());
}

void ApiServer::handlePutCodes() {
  if (!requireAuth()) return;
  if (!server_.hasArg("plain")) return sendError(400, "bad_request", "Request body is required");
  const String err = ctx_.ir.replaceAll(server_.arg("plain"));
  if (err.length()) return sendError(422, "invalid_codes", err);
  ctx_.events.add("api", "IR code set replaced (" + String(ctx_.ir.count()) + " codes)");
  handleListCodes();
}

void ApiServer::handleGetAuto() {
  if (!requireAuth()) return;
  JsonDocument doc;
  writeAuto(doc.to<JsonObject>());
  sendJson(200, doc);
}

void ApiServer::handlePutAuto() {
  if (!requireAuth()) return;
  JsonDocument body;
  if (!parseBody(body)) return;
  smartac::AutoConfig c = ctx_.settings.autoConfig();  // partial update
  if (!body["enabled"].isNull()) c.enabled = body["enabled"].as<bool>();
  if (!body["threshold"].isNull()) c.threshold = body["threshold"].as<float>();
  if (!body["hysteresis"].isNull()) c.hysteresis = body["hysteresis"].as<float>();
  if (!body["target"].isNull()) {
    const int tgt = body["target"].as<int>();
    c.target = (tgt < 0 || tgt > 255) ? 0 : (uint8_t)tgt;
  }
  if (!smartac::validateAutoConfig(c)) {
    return sendError(422, "invalid_config", "threshold 15-45, hysteresis 0-5, target 16-30");
  }
  ctx_.settings.saveAutoConfig(c);
  ctx_.autoCtl.configure(c);
  ctx_.events.add("api", String("auto mode ") + (c.enabled ? "on" : "off") + ", >" + String(c.threshold, 1) +
                             "C -> " + String(c.target) + "C");
  handleGetAuto();
}

void ApiServer::handleGetSchedules() {
  if (!requireAuth()) return;
  JsonDocument doc;
  schedule_store::toJson(ctx_.scheduler.schedules(), doc.to<JsonArray>());
  sendJson(200, doc);
}

void ApiServer::handlePutSchedules() {
  if (!requireAuth()) return;
  JsonDocument body;
  if (!parseBody(body)) return;
  if (!body.is<JsonArray>()) return sendError(400, "bad_request", "Body must be a JSON array");
  std::vector<smartac::Schedule> list;
  const String err = schedule_store::fromJson(body.as<JsonArrayConst>(), list);
  if (err.length()) return sendError(422, "invalid_schedule", err);
  if (!schedule_store::save(list)) return sendError(500, "storage_error", "Could not save schedules");
  ctx_.scheduler.setSchedules(list);
  ctx_.events.add("api", "schedules updated (" + String(list.size()) + ")");
  handleGetSchedules();
}

void ApiServer::handleEvents() {
  if (!requireAuth()) return;
  JsonDocument doc;
  JsonArray arr = doc.to<JsonArray>();
  ctx_.events.forEach([&](const EventLog::Event& e) {
    JsonObject o = arr.add<JsonObject>();
    o["uptimeS"] = e.uptimeS;
    if (e.epoch) o["epoch"] = (uint32_t)e.epoch;
    o["source"] = e.source;
    o["message"] = e.message;
  });
  sendJson(200, doc);
}

void ApiServer::handleReboot() {
  if (!requireAuth()) return;
  ctx_.events.add("api", "reboot requested");
  JsonDocument doc;
  doc["ok"] = true;
  sendJson(202, doc);
  ctx_.rebootRequested = true;
  ctx_.rebootAtMs = millis() + 500;
}

void ApiServer::handleGetSettings() {
  if (!requireAuth()) return;
  JsonDocument doc;
  doc["hostname"] = ctx_.settings.hostname();
  doc["timezone"] = ctx_.settings.timeZone();
  sendJson(200, doc);
}

// Partial update: { "timezone": "IST-5:30", "apiKey": "newKey123" }
void ApiServer::handlePutSettings() {
  if (!requireAuth()) return;
  JsonDocument body;
  if (!parseBody(body)) return;
  if (!body.is<JsonObject>()) return sendError(400, "bad_request", "Body must be a JSON object");

  // Validate everything before changing anything.
  const bool hasTz = !body["timezone"].isNull();
  const bool hasKey = !body["apiKey"].isNull();
  const String tz = body["timezone"] | "";
  const String key = body["apiKey"] | "";
  if (hasTz && !smartac::isValidPosixTz(tz.c_str())) {
    return sendError(422, "invalid_settings", "timezone must be a POSIX TZ string such as IST-5:30");
  }
  if (hasKey && !Settings::isValidApiKey(key)) {
    return sendError(422, "invalid_settings", "apiKey must be 8-32 letters/digits");
  }

  if (hasTz && tz != ctx_.settings.timeZone()) {
    ctx_.settings.setTimeZone(tz);
    ctx_.clock.setTimeZone(tz);
    ctx_.events.add("api", "timezone set to " + tz);
  }
  if (hasKey && key != ctx_.settings.apiKey()) {
    ctx_.settings.setApiKey(key);
    ctx_.network.updateOtaPassword();
    ctx_.events.add("api", "API key changed");
  }
  // Not handleGetSettings(): the request's old key may no longer be valid.
  JsonDocument doc;
  doc["hostname"] = ctx_.settings.hostname();
  doc["timezone"] = ctx_.settings.timeZone();
  sendJson(200, doc);
}

// New random key from the ESP32 hardware RNG. The old key stops working at once.
void ApiServer::handleRotateKey() {
  if (!requireAuth()) return;
  const String key = ctx_.settings.rotateApiKey();
  ctx_.network.updateOtaPassword();
  ctx_.events.add("api", "API key rotated");
  JsonDocument doc;
  doc["apiKey"] = key;
  sendJson(200, doc);
}
