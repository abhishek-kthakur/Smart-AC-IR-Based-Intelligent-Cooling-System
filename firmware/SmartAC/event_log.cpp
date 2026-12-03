#include "event_log.h"

#include <time.h>

#include "time_service.h"

void EventLog::add(const String& source, const String& message) {
  time_t now = time(nullptr);
  Event& e = events_[head_];
  e.uptimeS = millis() / 1000;
  e.epoch = now > kMinValidEpoch ? now : 0;
  e.source = source;
  e.message = message;
  head_ = (head_ + 1) % kCapacity;
  if (count_ < kCapacity) ++count_;
  log_i("[%s] %s", source.c_str(), message.c_str());
}
