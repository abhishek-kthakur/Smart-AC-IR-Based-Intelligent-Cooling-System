#include "ir_transmitter.h"

#include <esp_arduino_version.h>

namespace {
constexpr uint8_t kResolutionBits = 8;
constexpr uint32_t kDutyOn = 85;  // ~33 % of 256: standard IR carrier duty
#if ESP_ARDUINO_VERSION_MAJOR < 3
constexpr uint8_t kLedcChannel = 0;
#endif
}  // namespace

bool IrTransmitter::begin() {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  // Core 3.x / 4.x: channels are picked automatically, functions take the pin.
  const bool ok = ledcAttach(pin_, hz_, kResolutionBits);
#else
  // Core 2.x: explicit channel setup.
  const bool ok = ledcSetup(kLedcChannel, hz_, kResolutionBits) > 0;
  ledcAttachPin(pin_, kLedcChannel);
#endif
  carrier(false);
  if (!ok) log_e("IR carrier setup failed on GPIO %u", (unsigned)pin_);
  return ok;
}

void IrTransmitter::carrier(bool on) {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcWrite(pin_, on ? kDutyOn : 0);
#else
  ledcWrite(kLedcChannel, on ? kDutyOn : 0);
#endif
}

void IrTransmitter::sendRaw(const uint16_t* timings, size_t count) {
  // Even index = mark (carrier on), odd index = space (carrier off).
  // delayMicroseconds() busy-waits, so timing stays within a few µs,
  // far inside the ±20 % tolerance of AC receivers.
  for (size_t i = 0; i < count; ++i) {
    carrier((i & 1) == 0);
    delayMicroseconds(timings[i]);
  }
  carrier(false);
}
