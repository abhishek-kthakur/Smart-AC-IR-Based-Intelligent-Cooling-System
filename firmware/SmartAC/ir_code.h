// Validation helpers for raw IR codes. Pure logic, unit-tested on the host.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace smartac {

constexpr size_t kMaxIrTimings = 1024;   // generous upper bound for AC frames
constexpr uint16_t kMinTimingUs = 50;
constexpr uint16_t kMaxTimingUs = 60000;
constexpr size_t kMaxIrCodes = 64;

enum class IrCodeError : uint8_t { None, BadName, Empty, EvenLength, TooLong, TimingOutOfRange };

// Names: 1-32 chars of [a-z0-9_]
bool isValidCodeName(const std::string& name);

// A raw IR capture must start and end with a mark, so it has an odd length.
IrCodeError validateTimings(const std::vector<uint16_t>& timings);

const char* irCodeErrorString(IrCodeError e);

// "temp_24" for 24
std::string temperatureCodeName(int celsius);

}  // namespace smartac
