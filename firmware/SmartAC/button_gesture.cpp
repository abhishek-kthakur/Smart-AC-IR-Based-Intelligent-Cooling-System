#include "button_gesture.h"

namespace smartac {

ButtonAction ButtonGesture::update(bool pressed, uint32_t nowMs) {
  if (pressed && !down_) {
    down_ = true;
    fired_ = false;
    since_ = nowMs;
    return ButtonAction::None;
  }
  if (pressed) {
    if (!fired_ && nowMs - since_ >= kResetMs) {
      fired_ = true;
      return ButtonAction::FactoryReset;
    }
    return ButtonAction::None;
  }
  if (down_) {  // released
    down_ = false;
    const uint32_t held = nowMs - since_;
    if (!fired_ && held >= kPortalMinMs && held <= kPortalMaxMs) return ButtonAction::OpenPortal;
  }
  return ButtonAction::None;
}

ButtonFeedback ButtonGesture::feedback(uint32_t nowMs) const {
  if (!down_) return ButtonFeedback::Idle;
  const uint32_t held = nowMs - since_;
  if (held > kPortalMaxMs) return ButtonFeedback::ResetCountdown;  // keep holding -> reset
  if (held >= kPortalMinMs) return ButtonFeedback::PortalArmed;    // release now -> portal
  return ButtonFeedback::Holding;
}

}  // namespace smartac
