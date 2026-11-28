#include "ir_controller.h"

#include <ArduinoJson.h>
#include <LittleFS.h>

#include "config.h"
#include "default_ir_codes.h"
#include "ir_code.h"

using smartac::IrCodeError;

IrController::IrController() : tx_(PIN_IR_LED) {}

void IrController::begin() {
  tx_.begin();
  loadFromFs();  // codes saved earlier (may be none on first boot)

  // Merge in the codes compiled into the firmware (default_ir_codes.h).
  // Existing codes are never overwritten, so codes uploaded through the API
  // survive, and new codes added to the sketch appear after re-flashing.
  std::map<std::string, std::vector<uint16_t>> builtIn;
  const String err = parse(kDefaultIrCodesJson, builtIn);
  if (err.length()) {
    log_e("Built-in IR codes rejected: %s", err.c_str());
    return;
  }
  unsigned added = 0;
  for (auto& kv : builtIn) {
    if (codes_.count(kv.first) == 0 && codes_.size() < smartac::kMaxIrCodes) {
      codes_[kv.first] = std::move(kv.second);
      ++added;
    }
  }
  if (added) {
    const String saveErr = writeFile(toJson(codes_));
    if (saveErr.length()) log_e("Could not save IR codes: %s", saveErr.c_str());
    else log_i("Installed %u built-in IR codes (%u total)", added, (unsigned)codes_.size());
  }
}

String IrController::toJson(const std::map<std::string, std::vector<uint16_t>>& codes) {
  JsonDocument doc;
  for (const auto& kv : codes) {
    JsonArray arr = doc[kv.first.c_str()].to<JsonArray>();
    for (uint16_t t : kv.second) arr.add(t);
  }
  String out;
  serializeJson(doc, out);
  return out;
}

String IrController::writeFile(const String& json) {
  // Write to a temp file first so a power cut never leaves a half-written file.
  const char* tmp = IR_CODES_PATH ".tmp";
  File f = LittleFS.open(tmp, "w");
  if (!f) return "could not open file for writing";
  const size_t written = f.print(json);
  f.close();
  if (written != json.length()) {
    LittleFS.remove(tmp);
    return "filesystem full";
  }
  LittleFS.remove(IR_CODES_PATH);
  if (!LittleFS.rename(tmp, IR_CODES_PATH)) return "could not replace file";
  return String();
}

String IrController::parse(const String& json, std::map<std::string, std::vector<uint16_t>>& out) {
  JsonDocument doc;
  const DeserializationError err = deserializeJson(doc, json);
  if (err) return String("invalid JSON: ") + err.c_str();
  if (!doc.is<JsonObject>()) return "expected an object of name -> [timings]";
  JsonObject root = doc.as<JsonObject>();
  if (root.size() > smartac::kMaxIrCodes) return "too many codes";

  out.clear();
  for (JsonPair p : root) {
    const std::string name = p.key().c_str();
    if (!smartac::isValidCodeName(name)) {
      return String("bad code name '") + name.c_str() + "': " + smartac::irCodeErrorString(IrCodeError::BadName);
    }
    if (!p.value().is<JsonArray>()) return String("'") + name.c_str() + "' must be an array";
    std::vector<uint16_t> timings;
    for (JsonVariant v : p.value().as<JsonArray>()) {
      const long x = v.as<long>();
      timings.push_back((x < 0 || x > 65535) ? 0 : (uint16_t)x);
    }
    const IrCodeError e = smartac::validateTimings(timings);
    if (e != IrCodeError::None) return String("'") + name.c_str() + "': " + smartac::irCodeErrorString(e);
    out[name] = std::move(timings);
  }
  return String();
}

bool IrController::loadFromFs() {
  File f = LittleFS.open(IR_CODES_PATH, "r");
  if (!f) return false;
  const String json = f.readString();
  f.close();
  std::map<std::string, std::vector<uint16_t>> parsed;
  const String err = parse(json, parsed);
  if (err.length()) {
    log_e("irCodes.json rejected: %s", err.c_str());
    return false;
  }
  codes_ = std::move(parsed);
  log_i("Loaded %u IR codes", (unsigned)codes_.size());
  return true;
}

String IrController::replaceAll(const String& json) {
  std::map<std::string, std::vector<uint16_t>> parsed;
  const String err = parse(json, parsed);
  if (err.length()) return err;
  const String writeErr = writeFile(json);
  if (writeErr.length()) return writeErr;
  codes_ = std::move(parsed);
  return String();
}

String IrController::rawJson() const {
  File f = LittleFS.open(IR_CODES_PATH, "r");
  if (!f) return "{}";
  String s = f.readString();
  f.close();
  return s;
}

bool IrController::has(const String& name) const { return codes_.count(name.c_str()) > 0; }

std::vector<String> IrController::names() const {
  std::vector<String> out;
  for (const auto& kv : codes_) out.emplace_back(kv.first.c_str());
  return out;
}

bool IrController::send(const String& name) {
  auto it = codes_.find(name.c_str());
  if (it == codes_.end()) return false;

  // AC receivers drop frames that arrive back-to-back.
  const uint32_t since = millis() - lastSendMs_;
  if (everSent_ && since < IR_MIN_GAP_MS) delay(IR_MIN_GAP_MS - since);

  tx_.sendRaw(it->second.data(), it->second.size());
  lastSendMs_ = millis();
  everSent_ = true;
  lastCommand_ = name;
  return true;
}

bool IrController::setTemperature(int celsius) {
  return send(smartac::temperatureCodeName(celsius).c_str());
}
