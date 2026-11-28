// Minimal raw IR transmitter: 38 kHz carrier from the LEDC PWM peripheral,
// switched on for marks and off for spaces.
//
// Replaces IRremoteESP8266, which does not compile on ESP32 Arduino core 3.x.
// Works on cores 2.x, 3.x and 4.x.
#pragma once

#include <Arduino.h>

class IrTransmitter {
 public:
  explicit IrTransmitter(uint8_t pin, uint32_t carrierHz = 38000) : pin_(pin), hz_(carrierHz) {}

  bool begin();

  // timings: mark, space, mark, ... in microseconds (odd length = ends on a mark)
  void sendRaw(const uint16_t* timings, size_t count);

 private:
  void carrier(bool on);
  uint8_t pin_;
  uint32_t hz_;
};
