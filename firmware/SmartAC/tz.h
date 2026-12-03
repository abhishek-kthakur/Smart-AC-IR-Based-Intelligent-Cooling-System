// POSIX TZ string checks. Pure logic, unit-tested on the host.
#pragma once

#include <string>

namespace smartac {

constexpr size_t kMaxTzLength = 48;

// Loose check of a POSIX TZ string such as "IST-5:30", "<+0545>-5:45" or
// "CET-1CEST,M3.5.0,M10.5.0/3": allowed characters only, starts with a zone
// name, contains an offset. Rejects anything that could not be a TZ value.
bool isValidPosixTz(const std::string& tz);

}  // namespace smartac
