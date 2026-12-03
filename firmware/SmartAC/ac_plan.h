// Turns "what should the AC do" into a timed list of IR codes, and a small
// queue that releases them without blocking loop().
// Pure logic – no Arduino dependencies, unit-tested on the host.
#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "schedule.h"

namespace smartac {

// Returns true if the device has an IR code with this name.
using HasCode = std::function<bool(const std::string&)>;

// One IR transmission. delayMs is measured from the previous step
// (or from the moment the plan is queued, for the first step).
struct IrStep {
  std::string code;
  uint32_t delayMs = 0;
  std::string source;  // "auto", "schedule", ... (for the event log)
  std::string note;    // human-readable reason, logged when the step is sent
};

// Wait after power-on before sending the set-point, so the AC is awake.
constexpr uint32_t kPowerOnSettleMs = 1500;

// Best code to make the AC cool at `celsius`:
//   temp_<celsius>  full state: power on, Cool, that set-point
//   mode_cool       power on, Cool, the set-point stored in that frame
//   poweron         power on, in whatever mode that frame was captured
// Returns "" if none of them is stored.
std::string chooseCoolingCode(int celsius, const HasCode& has);

// Plan for "set the AC to cool at celsius". Empty if no usable code.
std::vector<IrStep> planCooling(int celsius, const std::string& source, const HasCode& has);

// Plan for a schedule that is due now. Empty if no usable code
// (then *problem, if given, says why).
std::vector<IrStep> planSchedule(const Schedule& s, const HasCode& has, std::string* problem = nullptr);

// FIFO of planned IR steps. Each step becomes due delayMs after the step
// before it was released. Bounded so a burst of schedules can't exhaust RAM.
class CommandQueue {
 public:
  static constexpr size_t kCapacity = 24;

  // Queues all steps or none. Returns false if they don't fit.
  bool push(const std::vector<IrStep>& steps, uint32_t nowMs);

  // If the front step is due, moves it to `out` and returns true.
  bool pop(uint32_t nowMs, IrStep& out);

  size_t size() const { return items_.size(); }
  bool empty() const { return items_.empty(); }
  void clear() { items_.clear(); }

 private:
  struct Item {
    IrStep step;
    uint32_t dueMs;
  };
  std::vector<Item> items_;
};

}  // namespace smartac
