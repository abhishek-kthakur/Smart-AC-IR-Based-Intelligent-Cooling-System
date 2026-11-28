#include "ir_code.h"

namespace smartac {

bool isValidCodeName(const std::string& name) {
  if (name.empty() || name.size() > 32) return false;
  for (char c : name) {
    const bool ok = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_';
    if (!ok) return false;
  }
  return true;
}

IrCodeError validateTimings(const std::vector<uint16_t>& timings) {
  if (timings.empty()) return IrCodeError::Empty;
  if (timings.size() > kMaxIrTimings) return IrCodeError::TooLong;
  if (timings.size() % 2 == 0) return IrCodeError::EvenLength;
  for (uint16_t t : timings) {
    if (t < kMinTimingUs || t > kMaxTimingUs) return IrCodeError::TimingOutOfRange;
  }
  return IrCodeError::None;
}

const char* irCodeErrorString(IrCodeError e) {
  switch (e) {
    case IrCodeError::None: return "ok";
    case IrCodeError::BadName: return "name must be 1-32 chars of a-z, 0-9, _";
    case IrCodeError::Empty: return "timings array is empty";
    case IrCodeError::EvenLength: return "timings must have an odd length (start and end with a mark)";
    case IrCodeError::TooLong: return "too many timings";
    case IrCodeError::TimingOutOfRange: return "timing value out of range (50-60000 us)";
  }
  return "unknown";
}

std::string temperatureCodeName(int celsius) {
  return "temp_" + std::to_string(celsius);
}

}  // namespace smartac
