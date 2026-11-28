/*
 * Smart AC – Step 1: IR code capture (Arduino Uno + TSOP1838)
 * ------------------------------------------------------------
 * Same sketch as in the project report (page 17–18), cleaned up.
 *
 * Wiring (TSOP1838, looking at the dome, legs down: OUT – GND – VCC):
 *   TSOP OUT -> D3
 *   TSOP VCC -> 5V
 *   TSOP GND -> GND
 *
 * Library: "IRremote" by shirriff/z3t0/ArminJo (v4.x) – Library Manager.
 *
 * Usage: open Serial Monitor at 9600 baud, point the Blue Star remote at the
 * receiver from ~10 cm and press ONE button. Paste the output into a capture
 * file under a "Function: <label>" line (format: docs/IR_CODES.md), then run
 *   python tools/ir_tools.py convert <capture.txt> -o firmware/SmartAC/data/irCodes.json --merge
 * Capture each state 2-3 times and keep the version that repeats.
 */
#include <IRremote.hpp>

#define IR_RECEIVE_PIN 3

void setup() {
  Serial.begin(9600);
  delay(2000);
  IrReceiver.begin(IR_RECEIVE_PIN, ENABLE_LED_FEEDBACK);
  Serial.println(F("IR Receiver Ready. Point your Bluestar remote..."));
}

void loop() {
  if (IrReceiver.decode()) {
    uint16_t len = IrReceiver.decodedIRData.rawDataPtr->rawlen;
    Serial.println(F("=== IR SIGNAL RECEIVED ==="));
    if (IrReceiver.decodedIRData.flags & IRDATA_FLAGS_WAS_OVERFLOW) {
      Serial.println(F("!! Buffer overflow - signal too long. Increase RAW_BUFFER_LENGTH (see README)."));
    }
    Serial.print(F("RawData[] = {\n"));
    // index 0 is the gap before the signal, so start at 1
    for (uint16_t i = 1; i < len; i++) {
      Serial.print((uint32_t)IrReceiver.decodedIRData.rawDataPtr->rawbuf[i] * MICROS_PER_TICK);
      if (i < len - 1) Serial.print(F(", "));
      if (i % 10 == 0) Serial.println();
    }
    Serial.println(F("};"));
    Serial.print(F("Raw Length: "));
    Serial.println(len);
    Serial.print(F("Values to paste: "));
    Serial.println(len - 1);
    Serial.println(F("=== END ===\n"));
    IrReceiver.resume();
  }
}
