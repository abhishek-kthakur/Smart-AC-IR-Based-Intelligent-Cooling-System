#include "schedule.h"

#include <utility>

namespace smartac {

ScheduleError validateSchedule(const Schedule& s) {
  if (s.id.empty() || s.id.size() > 32) return ScheduleError::EmptyId;
  if (s.hour > 23) return ScheduleError::BadHour;
  if (s.minute > 59) return ScheduleError::BadMinute;
  if (s.temperature != 0 && (s.temperature < 16 || s.temperature > 30)) return ScheduleError::BadTemperature;
  if ((s.daysMask & kEveryDay) == 0) return ScheduleError::NoDays;
  return ScheduleError::None;
}

ScheduleError validateScheduleList(const std::vector<Schedule>& list, size_t* badIndex) {
  if (list.size() > kMaxSchedules) {
    if (badIndex) *badIndex = kMaxSchedules;
    return ScheduleError::TooMany;
  }
  for (size_t i = 0; i < list.size(); ++i) {
    ScheduleError e = validateSchedule(list[i]);
    if (e == ScheduleError::None) {
      for (size_t j = 0; j < i; ++j) {
        if (list[j].id == list[i].id) {
          e = ScheduleError::DuplicateId;
          break;
        }
      }
    }
    if (e != ScheduleError::None) {
      if (badIndex) *badIndex = i;
      return e;
    }
  }
  return ScheduleError::None;
}

const char* scheduleErrorString(ScheduleError e) {
  switch (e) {
    case ScheduleError::None: return "ok";
    case ScheduleError::EmptyId: return "id must be 1-32 characters";
    case ScheduleError::BadHour: return "hour must be 0-23";
    case ScheduleError::BadMinute: return "minute must be 0-59";
    case ScheduleError::BadTemperature: return "temperature must be 0 (unchanged) or 16-30";
    case ScheduleError::NoDays: return "at least one day must be selected";
    case ScheduleError::DuplicateId: return "id is used by another schedule";
    case ScheduleError::TooMany: return "too many schedules (max 16)";
  }
  return "unknown";
}

bool isDue(const Schedule& s, const LocalTime& t) {
  if (!s.enabled) return false;
  if (t.weekday > 6) return false;
  if ((s.daysMask & (1u << t.weekday)) == 0) return false;
  return s.hour == t.hour && s.minute == t.minute;
}

void ScheduleRunner::setSchedules(std::vector<Schedule> schedules) {
  schedules_ = std::move(schedules);
  // Note: lastMinuteKey_ is kept, so editing schedules during a minute
  // does not re-fire schedules that already ran in that minute.
}

int64_t ScheduleRunner::minuteKey(const LocalTime& t) {
  return ((((int64_t)t.year * 13 + t.month) * 32 + t.day) * 24 + t.hour) * 60 + t.minute;
}

std::vector<Schedule> ScheduleRunner::due(const LocalTime& t) {
  std::vector<Schedule> out;
  const int64_t key = minuteKey(t);
  if (key == lastMinuteKey_) return out;
  lastMinuteKey_ = key;
  for (const auto& s : schedules_) {
    if (isDue(s, t)) out.push_back(s);
  }
  return out;
}

}  // namespace smartac
