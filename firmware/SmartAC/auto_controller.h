// Thermostat-style automatic control with hysteresis and cooldown.
// Pure logic – no Arduino dependencies, unit-tested on the host.
#pragma once

#include <cmath>
#include <cstdint>

namespace smartac {

struct AutoConfig {
  bool enabled = false;
  float threshold = 28.0f;   // room temperature (°C) that triggers cooling
  float hysteresis = 1.0f;   // re-arm once room drops below threshold - hysteresis
  uint8_t target = 22;       // AC set-point to send (°C)
  uint32_t cooldownMs = 10UL * 60UL * 1000UL;  // min time between repeated commands
};

enum class AutoState : uint8_t { Disabled, NoData, Idle, Cooling };

struct AutoDecision {
  bool sendCommand = false;  // true -> set the AC to config.target
  AutoState state = AutoState::Disabled;
};

bool validateAutoConfig(const AutoConfig& c);
const char* autoStateString(AutoState s);

class AutoController {
 public:
  void configure(const AutoConfig& c);
  const AutoConfig& config() const { return config_; }

  // Call periodically with the latest room temperature (NAN if unavailable).
  AutoDecision update(float roomTempC, uint32_t nowMs);

  AutoState state() const { return state_; }

 private:
  AutoConfig config_;
  AutoState state_ = AutoState::Disabled;
  bool hasFired_ = false;
  uint32_t lastFireMs_ = 0;
};

}  // namespace smartac
