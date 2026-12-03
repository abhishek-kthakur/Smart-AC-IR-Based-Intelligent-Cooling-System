// Pure scheduling logic – no Arduino dependencies, unit-tested on the host.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace smartac {

enum class ScheduleAction : uint8_t { PowerOn, PowerOff };

// Calendar time in the device's local timezone.
struct LocalTime {
  int year;       // e.g. 2026
  uint8_t month;  // 1..12
  uint8_t day;    // 1..31
  uint8_t hour;   // 0..23
  uint8_t minute; // 0..59
  uint8_t weekday;// 0 = Sunday .. 6 = Saturday
};

constexpr uint8_t kEveryDay = 0x7F;
constexpr size_t kMaxSchedules = 16;

struct Schedule {
  std::string id;
  ScheduleAction action = ScheduleAction::PowerOn;
  uint8_t hour = 0;
  uint8_t minute = 0;
  uint8_t daysMask = kEveryDay;   // bit0 = Sunday .. bit6 = Saturday
  uint8_t temperature = 0;        // 0 = leave unchanged (PowerOn only)
  bool enabled = true;
};

enum class ScheduleError : uint8_t { None, EmptyId, BadHour, BadMinute, BadTemperature, NoDays, DuplicateId, TooMany };

ScheduleError validateSchedule(const Schedule& s);

// Validates every schedule plus list-wide rules (unique ids, at most
// kMaxSchedules). On error, *badIndex (if given) is the offending entry.
ScheduleError validateScheduleList(const std::vector<Schedule>& list, size_t* badIndex = nullptr);
const char* scheduleErrorString(ScheduleError e);

bool isDue(const Schedule& s, const LocalTime& t);

// Fires each schedule at most once per matching minute, even if update()
// is called many times during that minute (or the clock is re-synced).
class ScheduleRunner {
 public:
  void setSchedules(std::vector<Schedule> schedules);
  const std::vector<Schedule>& schedules() const { return schedules_; }

  // Returns the schedules that should fire now. Empty if this minute was already handled.
  std::vector<Schedule> due(const LocalTime& t);

  // The last minute that was handled. The firmware keeps it in RTC memory, so
  // a reboot (watchdog, OTA, API) inside a schedule's minute does not fire it twice.
  int64_t lastMinuteKey() const { return lastMinuteKey_; }
  void restoreLastMinuteKey(int64_t key) { lastMinuteKey_ = key; }
  static int64_t minuteKey(const LocalTime& t);

 private:
  std::vector<Schedule> schedules_;
  int64_t lastMinuteKey_ = -1;
};

}  // namespace smartac
