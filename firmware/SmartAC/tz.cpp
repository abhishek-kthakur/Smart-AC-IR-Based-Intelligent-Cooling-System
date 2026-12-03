#include "tz.h"

namespace smartac {

bool isValidPosixTz(const std::string& tz) {
  if (tz.size() < 4 || tz.size() > kMaxTzLength) return false;

  // Zone name: 3+ letters, or a quoted form like <+0545>
  size_t i = 0;
  if (tz[0] == '<') {
    const size_t close = tz.find('>');
    if (close == std::string::npos || close < 2) return false;
    i = close + 1;
  } else {
    while (i < tz.size() && ((tz[i] >= 'A' && tz[i] <= 'Z') || (tz[i] >= 'a' && tz[i] <= 'z'))) ++i;
    if (i < 3) return false;
  }

  // Offset must follow the name: [+-]h[h][:mm[:ss]]
  if (i < tz.size() && (tz[i] == '+' || tz[i] == '-')) ++i;
  if (i >= tz.size() || tz[i] < '0' || tz[i] > '9') return false;

  for (char c : tz) {
    const bool ok = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '+' ||
                    c == '-' || c == ':' || c == ',' || c == '.' || c == '/' || c == '<' || c == '>';
    if (!ok) return false;
  }
  return true;
}

}  // namespace smartac
