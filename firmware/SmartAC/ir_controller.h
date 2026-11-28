// Raw IR code storage (LittleFS) and transmission.
#pragma once

#include <Arduino.h>

#include "ir_transmitter.h"

#include <map>
#include <string>
#include <vector>

class IrController {
 public:
  IrController();
  // LittleFS must already be mounted. Loads /irCodes.json, then adds any
  // code from default_ir_codes.h that is missing (existing ones are kept).
  void begin();

  bool has(const String& name) const;
  bool send(const String& name);             // false if the code is unknown
  // Sends temp_<celsius>. Returns false (and sends nothing) if not captured.
  bool setTemperature(int celsius);

  std::vector<String> names() const;
  size_t count() const { return codes_.size(); }
  const String& lastCommand() const { return lastCommand_; }
  uint32_t lastCommandMs() const { return lastSendMs_; }

  // Validates and atomically replaces the whole code set.
  // Returns an empty string on success, otherwise a human-readable error.
  String replaceAll(const String& json);

  // Raw file contents for backup / download
  String rawJson() const;

 private:
  bool loadFromFs();
  // Parses + validates json into out. Returns error or "".
  static String parse(const String& json, std::map<std::string, std::vector<uint16_t>>& out);
  static String toJson(const std::map<std::string, std::vector<uint16_t>>& codes);
  static String writeFile(const String& json);  // atomic; returns error or ""

  IrTransmitter tx_;
  std::map<std::string, std::vector<uint16_t>> codes_;
  String lastCommand_;
  uint32_t lastSendMs_ = 0;
  bool everSent_ = false;
};
