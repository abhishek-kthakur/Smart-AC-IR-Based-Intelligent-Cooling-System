// BOOT-button gestures. Pure logic – no Arduino dependencies, unit-tested on the host.
//
//   hold 2-5 s, then release  -> open the Wi-Fi setup portal (settings kept)
//   hold 10 s                 -> factory reset (fires while still held)
//   shorter presses           -> ignored (debounce / accidental taps)
#pragma once

#include <cstdint>

namespace smartac {

enum class ButtonAction : uint8_t { None, OpenPortal, FactoryReset };

// What the status LED should show while the button is held.
enum class ButtonFeedback : uint8_t { Idle, Holding, PortalArmed, ResetCountdown };

class ButtonGesture {
 public:
  static constexpr uint32_t kPortalMinMs = 2000;
  static constexpr uint32_t kPortalMaxMs = 5000;
  static constexpr uint32_t kResetMs = 10000;

  // Call often with the raw pressed state. Returns an action at most once per press.
  ButtonAction update(bool pressed, uint32_t nowMs);

  ButtonFeedback feedback(uint32_t nowMs) const;
  bool pressed() const { return down_; }

 private:
  bool down_ = false;
  bool fired_ = false;  // factory reset already returned for this press
  uint32_t since_ = 0;
};

}  // namespace smartac
