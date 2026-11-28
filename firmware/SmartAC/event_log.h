// Small in-RAM ring buffer of recent events, exposed at GET /api/v1/events.
#pragma once

#include <Arduino.h>

class EventLog {
 public:
  static constexpr size_t kCapacity = 32;

  struct Event {
    uint32_t uptimeS;
    time_t epoch;      // 0 if clock was not set
    String source;     // "api", "auto", "schedule", "system"
    String message;
  };

  void add(const String& source, const String& message);

  // Calls fn for each event, oldest first.
  template <typename Fn>
  void forEach(Fn fn) const {
    const size_t n = count_;
    const size_t start = (head_ + kCapacity - n) % kCapacity;
    for (size_t i = 0; i < n; ++i) fn(events_[(start + i) % kCapacity]);
  }

 private:
  Event events_[kCapacity];
  size_t head_ = 0;
  size_t count_ = 0;
};
