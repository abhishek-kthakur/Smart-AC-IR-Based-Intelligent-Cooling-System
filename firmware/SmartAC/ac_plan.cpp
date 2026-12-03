#include "ac_plan.h"

#include "ir_code.h"

namespace smartac {

namespace {
// true if a is at or after b, with millis() wrap-around
bool notBefore(uint32_t a, uint32_t b) { return (int32_t)(a - b) >= 0; }
}  // namespace

std::string chooseCoolingCode(int celsius, const HasCode& has) {
  const std::string exact = temperatureCodeName(celsius);
  if (has(exact)) return exact;
  if (has("mode_cool")) return "mode_cool";
  if (has("poweron")) return "poweron";
  return std::string();
}

std::vector<IrStep> planCooling(int celsius, const std::string& source, const HasCode& has) {
  const std::string code = chooseCoolingCode(celsius, has);
  if (code.empty()) return {};
  const std::string c = std::to_string(celsius);
  IrStep step;
  step.code = code;
  step.source = source;
  if (code == temperatureCodeName(celsius)) {
    step.note = "set AC to " + c + "C";
  } else if (code == "mode_cool") {
    step.note = "temp_" + c + " not captured - sent mode_cool (Cool at the AC's last set-point)";
  } else {
    step.note = "temp_" + c + " and mode_cool not captured - sent poweron";
  }
  return {step};
}

std::vector<IrStep> planSchedule(const Schedule& s, const HasCode& has, std::string* problem) {
  std::vector<IrStep> out;
  const std::string tag = s.id + ": ";

  if (s.action == ScheduleAction::PowerOff) {
    if (!has("poweroff")) {
      if (problem) *problem = tag + "poweroff code missing";
      return out;
    }
    IrStep off;
    off.code = "poweroff";
    off.source = "schedule";
    off.note = tag + "AC off";
    out.push_back(off);
    return out;
  }

  // Power on without a set-point: exactly what the remote's ON button does.
  if (s.temperature == 0) {
    if (!has("poweron")) {
      if (problem) *problem = tag + "poweron code missing";
      return out;
    }
    IrStep on;
    on.code = "poweron";
    on.source = "schedule";
    on.note = tag + "AC on";
    out.push_back(on);
    return out;
  }

  // Power on at a set-point. AC frames carry the whole state, so the
  // temperature frame alone also switches the AC on; poweron first is kept
  // because some units ignore set-point frames while they are off.
  std::vector<IrStep> cool = planCooling(s.temperature, "schedule", has);
  if (cool.empty()) {
    if (problem) *problem = tag + "no usable IR code (need temp_" + std::to_string(s.temperature) + ", mode_cool or poweron)";
    return out;
  }
  cool[0].note = tag + cool[0].note;
  if (has("poweron") && cool[0].code != "poweron") {
    IrStep on;
    on.code = "poweron";
    on.source = "schedule";
    on.note = tag + "AC on";
    out.push_back(on);
    cool[0].delayMs = kPowerOnSettleMs;
  }
  out.push_back(cool[0]);
  return out;
}

bool CommandQueue::push(const std::vector<IrStep>& steps, uint32_t nowMs) {
  if (steps.empty()) return true;
  if (items_.size() + steps.size() > kCapacity) return false;
  uint32_t due = nowMs;
  if (!items_.empty() && notBefore(items_.back().dueMs, nowMs)) due = items_.back().dueMs;
  for (const IrStep& s : steps) {
    due += s.delayMs;
    items_.push_back(Item{s, due});
  }
  return true;
}

bool CommandQueue::pop(uint32_t nowMs, IrStep& out) {
  if (items_.empty() || !notBefore(nowMs, items_.front().dueMs)) return false;
  out = items_.front().step;
  items_.erase(items_.begin());
  return true;
}

}  // namespace smartac
