// Host-side unit tests for the platform-independent core logic.
// Run with:  make   (see Makefile)
#include "mini_unity.h"

#include <cmath>

#include "auto_controller.h"
#include "ir_code.h"
#include "schedule.h"

using namespace smartac;

void setUp() {}
void tearDown() {}

static LocalTime at(uint8_t weekday, uint8_t hour, uint8_t minute, uint8_t day = 1) {
  return LocalTime{2026, 11, day, hour, minute, weekday};
}

// ------------------------------------------------------------------ schedules
static void test_schedule_fires_on_matching_day_and_time() {
  Schedule s; s.id = "a"; s.hour = 7; s.minute = 30; s.daysMask = 1 << 1;  // Monday
  TEST_ASSERT_TRUE(isDue(s, at(1, 7, 30)));
  TEST_ASSERT_FALSE(isDue(s, at(2, 7, 30)));   // Tuesday
  TEST_ASSERT_FALSE(isDue(s, at(1, 7, 31)));
}

static void test_disabled_schedule_never_fires() {
  Schedule s; s.id = "a"; s.hour = 7; s.minute = 0; s.enabled = false;
  TEST_ASSERT_FALSE(isDue(s, at(3, 7, 0)));
}

static void test_runner_fires_once_per_minute() {
  ScheduleRunner r;
  Schedule s; s.id = "a"; s.hour = 22; s.minute = 0;
  r.setSchedules({s});
  TEST_ASSERT_EQUAL(1, (int)r.due(at(0, 22, 0)).size());
  TEST_ASSERT_EQUAL(0, (int)r.due(at(0, 22, 0)).size());  // same minute again
  TEST_ASSERT_EQUAL(0, (int)r.due(at(0, 22, 1)).size());
  TEST_ASSERT_EQUAL(1, (int)r.due(at(1, 22, 0, 2)).size());  // next day
}

static void test_runner_does_not_refire_after_schedule_edit_in_same_minute() {
  ScheduleRunner r;
  Schedule s; s.id = "a"; s.hour = 6; s.minute = 0;
  r.setSchedules({s});
  TEST_ASSERT_EQUAL(1, (int)r.due(at(2, 6, 0)).size());
  r.setSchedules({s});
  TEST_ASSERT_EQUAL(0, (int)r.due(at(2, 6, 0)).size());
}

static void test_schedule_validation() {
  Schedule s; s.id = "x"; s.hour = 10; s.minute = 0;
  TEST_ASSERT_EQUAL(ScheduleError::None, validateSchedule(s));
  s.hour = 24; TEST_ASSERT_EQUAL(ScheduleError::BadHour, validateSchedule(s)); s.hour = 10;
  s.minute = 60; TEST_ASSERT_EQUAL(ScheduleError::BadMinute, validateSchedule(s)); s.minute = 0;
  s.temperature = 31; TEST_ASSERT_EQUAL(ScheduleError::BadTemperature, validateSchedule(s)); s.temperature = 24;
  TEST_ASSERT_EQUAL(ScheduleError::None, validateSchedule(s));
  s.daysMask = 0; TEST_ASSERT_EQUAL(ScheduleError::NoDays, validateSchedule(s)); s.daysMask = kEveryDay;
  s.id = ""; TEST_ASSERT_EQUAL(ScheduleError::EmptyId, validateSchedule(s));
}

// ------------------------------------------------------------ auto controller
static AutoController makeAuto() {
  AutoController a;
  AutoConfig c; c.enabled = true; c.threshold = 28; c.hysteresis = 1; c.target = 22; c.cooldownMs = 1000;
  a.configure(c);
  return a;
}

static void test_auto_disabled_does_nothing() {
  AutoController a;  // default: disabled
  auto d = a.update(40.0f, 0);
  TEST_ASSERT_FALSE(d.sendCommand);
  TEST_ASSERT_EQUAL(AutoState::Disabled, d.state);
}

static void test_auto_no_data() {
  auto a = makeAuto();
  auto d = a.update(NAN, 0);
  TEST_ASSERT_FALSE(d.sendCommand);
  TEST_ASSERT_EQUAL(AutoState::NoData, d.state);
}

static void test_auto_fires_once_when_hot() {
  auto a = makeAuto();
  TEST_ASSERT_TRUE(a.update(29.0f, 0).sendCommand);
  TEST_ASSERT_FALSE(a.update(29.0f, 100).sendCommand);   // within cooldown
  TEST_ASSERT_EQUAL(AutoState::Cooling, a.state());
}

static void test_auto_resends_after_cooldown_if_still_hot() {
  auto a = makeAuto();
  TEST_ASSERT_TRUE(a.update(29.0f, 0).sendCommand);
  TEST_ASSERT_TRUE(a.update(29.0f, 1000).sendCommand);
}

static void test_auto_hysteresis() {
  auto a = makeAuto();
  a.update(29.0f, 0);
  // Between threshold-hysteresis and threshold: stays cooling, no command
  auto d = a.update(27.5f, 5000);
  TEST_ASSERT_FALSE(d.sendCommand);
  TEST_ASSERT_EQUAL(AutoState::Cooling, d.state);
  // Clearly below: back to idle
  TEST_ASSERT_EQUAL(AutoState::Idle, a.update(26.9f, 6000).state);
  // Gets hot again after cooldown: fires
  TEST_ASSERT_TRUE(a.update(28.5f, 7000).sendCommand);
}

static void test_auto_millis_rollover() {
  auto a = makeAuto();
  TEST_ASSERT_TRUE(a.update(30.0f, 0xFFFFFF00u).sendCommand);
  TEST_ASSERT_FALSE(a.update(30.0f, 0xFFFFFFF0u).sendCommand);
  TEST_ASSERT_TRUE(a.update(30.0f, 0x00000400u).sendCommand);  // wrapped, >1000 ms later
}

static void test_auto_config_validation() {
  AutoConfig c;
  TEST_ASSERT_TRUE(validateAutoConfig(c));
  c.target = 15; TEST_ASSERT_FALSE(validateAutoConfig(c)); c.target = 22;
  c.threshold = NAN; TEST_ASSERT_FALSE(validateAutoConfig(c));
}

// --------------------------------------------------------------- IR codes
static void test_code_names() {
  TEST_ASSERT_TRUE(isValidCodeName("poweron"));
  TEST_ASSERT_TRUE(isValidCodeName("temp_24"));
  TEST_ASSERT_FALSE(isValidCodeName(""));
  TEST_ASSERT_FALSE(isValidCodeName("Power On"));
  TEST_ASSERT_FALSE(isValidCodeName("a/../b"));
}

static void test_timings_validation() {
  TEST_ASSERT_EQUAL(IrCodeError::None, validateTimings({950, 600, 950}));
  TEST_ASSERT_EQUAL(IrCodeError::Empty, validateTimings({}));
  TEST_ASSERT_EQUAL(IrCodeError::EvenLength, validateTimings({950, 600}));
  TEST_ASSERT_EQUAL(IrCodeError::TimingOutOfRange, validateTimings({950, 10, 950}));
  std::vector<uint16_t> big(kMaxIrTimings + 1, 500);
  TEST_ASSERT_EQUAL(IrCodeError::TooLong, validateTimings(big));
}

static void test_temperature_code_name() {
  TEST_ASSERT_EQUAL_STRING("temp_24", temperatureCodeName(24).c_str());
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_schedule_fires_on_matching_day_and_time);
  RUN_TEST(test_disabled_schedule_never_fires);
  RUN_TEST(test_runner_fires_once_per_minute);
  RUN_TEST(test_runner_does_not_refire_after_schedule_edit_in_same_minute);
  RUN_TEST(test_schedule_validation);
  RUN_TEST(test_auto_disabled_does_nothing);
  RUN_TEST(test_auto_no_data);
  RUN_TEST(test_auto_fires_once_when_hot);
  RUN_TEST(test_auto_resends_after_cooldown_if_still_hot);
  RUN_TEST(test_auto_hysteresis);
  RUN_TEST(test_auto_millis_rollover);
  RUN_TEST(test_auto_config_validation);
  RUN_TEST(test_code_names);
  RUN_TEST(test_timings_validation);
  RUN_TEST(test_temperature_code_name);
  return UNITY_END();
}
