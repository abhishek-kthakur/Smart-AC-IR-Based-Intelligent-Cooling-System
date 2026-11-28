#include "schedule_store.h"

#include <LittleFS.h>

#include "config.h"

using smartac::Schedule;
using smartac::ScheduleAction;

namespace schedule_store {

String fromJson(JsonArrayConst arr, std::vector<Schedule>& out) {
  out.clear();
  if (arr.size() > smartac::kMaxSchedules) return "too many schedules (max 16)";
  for (JsonObjectConst o : arr) {
    Schedule s;
    s.id = o["id"].is<const char*>() ? o["id"].as<const char*>() : "";
    const String action = o["action"] | "on";
    if (action == "on") s.action = ScheduleAction::PowerOn;
    else if (action == "off") s.action = ScheduleAction::PowerOff;
    else return "action must be \"on\" or \"off\"";
    // Out-of-range ints become 255 so validateSchedule() rejects them.
    auto u8 = [](int v) -> uint8_t { return (v < 0 || v > 254) ? 255 : (uint8_t)v; };
    s.hour = u8(o["hour"] | -1);
    s.minute = u8(o["minute"] | -1);
    s.temperature = u8(o["temperature"] | 0);
    s.enabled = o["enabled"] | true;
    s.daysMask = 0;
    for (JsonVariantConst d : o["days"].as<JsonArrayConst>()) {
      const int day = d.as<int>();
      if (day < 0 || day > 6) return "days must contain values 0 (Sun) to 6 (Sat)";
      s.daysMask |= (uint8_t)(1u << day);
    }
    const smartac::ScheduleError e = smartac::validateSchedule(s);
    if (e != smartac::ScheduleError::None) {
      return String("schedule '") + s.id.c_str() + "': " + smartac::scheduleErrorString(e);
    }
    out.push_back(s);
  }
  return String();
}

void toJson(const std::vector<Schedule>& in, JsonArray arr) {
  for (const auto& s : in) {
    JsonObject o = arr.add<JsonObject>();
    o["id"] = s.id.c_str();
    o["action"] = s.action == ScheduleAction::PowerOn ? "on" : "off";
    o["hour"] = s.hour;
    o["minute"] = s.minute;
    o["temperature"] = s.temperature;
    o["enabled"] = s.enabled;
    JsonArray days = o["days"].to<JsonArray>();
    for (int i = 0; i < 7; ++i)
      if (s.daysMask & (1u << i)) days.add(i);
  }
}

bool load(std::vector<Schedule>& out) {
  File f = LittleFS.open(SCHEDULES_PATH, "r");
  if (!f) return false;
  JsonDocument doc;
  const DeserializationError err = deserializeJson(doc, f);
  f.close();
  if (err || !doc.is<JsonArray>()) {
    log_e("schedules.json is corrupt - ignoring");
    return false;
  }
  const String e = fromJson(doc.as<JsonArrayConst>(), out);
  if (e.length()) {
    log_e("schedules.json rejected: %s", e.c_str());
    out.clear();
    return false;
  }
  return true;
}

bool save(const std::vector<Schedule>& in) {
  JsonDocument doc;
  toJson(in, doc.to<JsonArray>());
  const char* tmp = SCHEDULES_PATH ".tmp";
  File f = LittleFS.open(tmp, "w");
  if (!f) return false;
  const size_t n = serializeJson(doc, f);
  f.close();
  if (n == 0) return false;
  LittleFS.remove(SCHEDULES_PATH);
  return LittleFS.rename(tmp, SCHEDULES_PATH);
}

}  // namespace schedule_store
