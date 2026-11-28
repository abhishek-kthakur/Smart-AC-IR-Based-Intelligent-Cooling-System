// REST API v1 – see docs/API.md and docs/openapi.yaml
#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>
#include <WebServer.h>

struct AppContext;

class ApiServer {
 public:
  explicit ApiServer(AppContext& ctx);
  void begin();
  void loop() { server_.handleClient(); }

 private:
  // helpers
  bool authorized();
  bool requireAuth();
  bool parseBody(JsonDocument& doc);
  void sendJson(int status, const JsonDocument& doc);
  void sendError(int status, const char* code, const String& message);
  void addCors();

  // handlers
  void handleHealth();
  void handleStatus();
  void handleSendIr();
  void handleListCodes();
  void handleGetRawCodes();
  void handlePutCodes();
  void handleGetAuto();
  void handlePutAuto();
  void handleGetSchedules();
  void handlePutSchedules();
  void handleEvents();
  void handleReboot();

  void writeAuto(JsonObject o);

  AppContext& ctx_;
  WebServer server_;
};
