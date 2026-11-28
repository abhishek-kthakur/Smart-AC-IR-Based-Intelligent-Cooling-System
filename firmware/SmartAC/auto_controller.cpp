#include "auto_controller.h"

namespace smartac {

bool validateAutoConfig(const AutoConfig& c) {
  if (!(c.threshold >= 15.0f && c.threshold <= 45.0f)) return false;
  if (!(c.hysteresis >= 0.0f && c.hysteresis <= 5.0f)) return false;
  if (c.target < 16 || c.target > 30) return false;
  return true;
}

const char* autoStateString(AutoState s) {
  switch (s) {
    case AutoState::Disabled: return "disabled";
    case AutoState::NoData: return "no_data";
    case AutoState::Idle: return "idle";
    case AutoState::Cooling: return "cooling";
  }
  return "unknown";
}

void AutoController::configure(const AutoConfig& c) {
  config_ = c;
  hasFired_ = false;  // new settings take effect immediately
  state_ = c.enabled ? AutoState::NoData : AutoState::Disabled;
}

AutoDecision AutoController::update(float roomTempC, uint32_t nowMs) {
  AutoDecision d;
  if (!config_.enabled) {
    state_ = AutoState::Disabled;
    d.state = state_;
    return d;
  }
  if (std::isnan(roomTempC)) {
    state_ = AutoState::NoData;
    d.state = state_;
    return d;
  }

  if (state_ == AutoState::Cooling) {
    // Stay in cooling until the room is clearly below the threshold.
    if (roomTempC < config_.threshold - config_.hysteresis) {
      state_ = AutoState::Idle;
    } else if (roomTempC > config_.threshold &&
               (uint32_t)(nowMs - lastFireMs_) >= config_.cooldownMs) {
      // Still hot after the cooldown (e.g. someone switched the AC off) -> resend.
      d.sendCommand = true;
      lastFireMs_ = nowMs;
    }
  } else {
    if (roomTempC > config_.threshold) {
      const bool cooledDown = !hasFired_ || (uint32_t)(nowMs - lastFireMs_) >= config_.cooldownMs;
      state_ = AutoState::Cooling;
      if (cooledDown) {
        d.sendCommand = true;
        hasFired_ = true;
        lastFireMs_ = nowMs;
      }
    } else {
      state_ = AutoState::Idle;
    }
  }
  d.state = state_;
  return d;
}

}  // namespace smartac
