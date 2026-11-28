// JSON (de)serialisation of schedules + persistence in LittleFS.
#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>

#include <vector>

#include "schedule.h"

namespace schedule_store {

// Parses and validates a JSON array. Returns "" on success, else an error message.
String fromJson(JsonArrayConst arr, std::vector<smartac::Schedule>& out);
void toJson(const std::vector<smartac::Schedule>& in, JsonArray arr);

bool load(std::vector<smartac::Schedule>& out);
bool save(const std::vector<smartac::Schedule>& in);

}  // namespace schedule_store
