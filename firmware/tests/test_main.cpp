// Host-side unit tests for the platform-independent core logic.
// Run with:  make   (see Makefile)
#include "mini_unity.h"

#include <cmath>
#include <set>

#include "ac_plan.h"
#include "auto_controller.h"
#include "button_gesture.h"
#include "ir_code.h"
#include "schedule.h"
#include "tz.h"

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


static void test_schedule_list_rejects_duplicate_ids() {
  Schedule a; a.id = "x"; a.hour = 7;
  Schedule b; b.id = "y"; b.hour = 8;
  size_t bad = 99;
  TEST_ASSERT_EQUAL(ScheduleError::None, validateScheduleList({a, b}, &bad));
  b.id = "x";
  TEST_ASSERT_EQUAL(ScheduleError::DuplicateId, validateScheduleList({a, b}, &bad));
  TEST_ASSERT_EQUAL((size_t)1, bad);
}

static void test_schedule_list_limits() {
  std::vector<Schedule> many;
  for (size_t i = 0; i <= kMaxSchedules; ++i) {
    Schedule s; s.id = "s" + std::to_string(i); many.push_back(s);
  }
  TEST_ASSERT_EQUAL(ScheduleError::TooMany, validateScheduleList(many));
  many.pop_back();
  TEST_ASSERT_EQUAL(ScheduleError::None, validateScheduleList(many));
  many[3].hour = 30;
  size_t bad = 0;
  TEST_ASSERT_EQUAL(ScheduleError::BadHour, validateScheduleList(many, &bad));
  TEST_ASSERT_EQUAL((size_t)3, bad);
}

static void test_runner_restored_minute_does_not_refire_after_reboot() {
  Schedule s; s.id = "a"; s.hour = 22; s.minute = 0;
  ScheduleRunner before;
  before.setSchedules({s});
  TEST_ASSERT_EQUAL(1, (int)before.due(at(0, 22, 0)).size());
  // Reboot: new runner, minute key restored from RTC memory
  ScheduleRunner after;
  after.setSchedules({s});
  after.restoreLastMinuteKey(before.lastMinuteKey());
  TEST_ASSERT_EQUAL(0, (int)after.due(at(0, 22, 0)).size());
  TEST_ASSERT_EQUAL(1, (int)after.due(at(1, 22, 0, 2)).size());  // next day still fires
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


// ----------------------------------------------------------------- IR plans
static HasCode codesOf(std::set<std::string> names) {
  return [names](const std::string& n) { return names.count(n) > 0; };
}

static void test_cooling_code_preference() {
  TEST_ASSERT_EQUAL_STRING("temp_22", chooseCoolingCode(22, codesOf({"temp_22", "mode_cool", "poweron"})).c_str());
  TEST_ASSERT_EQUAL_STRING("mode_cool", chooseCoolingCode(22, codesOf({"mode_cool", "poweron"})).c_str());
  TEST_ASSERT_EQUAL_STRING("poweron", chooseCoolingCode(22, codesOf({"poweron"})).c_str());
  TEST_ASSERT_EQUAL_STRING("", chooseCoolingCode(22, codesOf({"poweroff"})).c_str());
}

static void test_plan_cooling_notes_fallback() {
  auto p = planCooling(24, "auto", codesOf({"mode_cool"}));
  TEST_ASSERT_EQUAL((size_t)1, p.size());
  TEST_ASSERT_EQUAL_STRING("mode_cool", p[0].code.c_str());
  TEST_ASSERT_TRUE(p[0].note.find("temp_24 not captured") != std::string::npos);
  TEST_ASSERT_TRUE(planCooling(24, "auto", codesOf({})).empty());
}

static void test_plan_schedule_off() {
  Schedule s; s.id = "night"; s.action = ScheduleAction::PowerOff;
  auto p = planSchedule(s, codesOf({"poweroff"}));
  TEST_ASSERT_EQUAL((size_t)1, p.size());
  TEST_ASSERT_EQUAL_STRING("poweroff", p[0].code.c_str());
  std::string why;
  TEST_ASSERT_TRUE(planSchedule(s, codesOf({"poweron"}), &why).empty());
  TEST_ASSERT_EQUAL_STRING("night: poweroff code missing", why.c_str());
}

static void test_plan_schedule_on_with_temperature() {
  Schedule s; s.id = "am"; s.temperature = 24;
  auto p = planSchedule(s, codesOf({"poweron", "temp_24"}));
  TEST_ASSERT_EQUAL((size_t)2, p.size());
  TEST_ASSERT_EQUAL_STRING("poweron", p[0].code.c_str());
  TEST_ASSERT_EQUAL_STRING("temp_24", p[1].code.c_str());
  TEST_ASSERT_EQUAL(kPowerOnSettleMs, p[1].delayMs);
  // Only poweron available: one step, no duplicate poweron
  auto q = planSchedule(s, codesOf({"poweron"}));
  TEST_ASSERT_EQUAL((size_t)1, q.size());
  TEST_ASSERT_EQUAL_STRING("poweron", q[0].code.c_str());
  // No poweron but temp code: send the full-state temp frame alone
  auto r = planSchedule(s, codesOf({"temp_24"}));
  TEST_ASSERT_EQUAL((size_t)1, r.size());
  TEST_ASSERT_EQUAL(0u, r[0].delayMs);
}

static void test_queue_releases_steps_on_time() {
  CommandQueue q;
  Schedule s; s.id = "am"; s.temperature = 24;
  TEST_ASSERT_TRUE(q.push(planSchedule(s, codesOf({"poweron", "temp_24"})), 1000));
  IrStep out;
  TEST_ASSERT_TRUE(q.pop(1000, out));
  TEST_ASSERT_EQUAL_STRING("poweron", out.code.c_str());
  TEST_ASSERT_FALSE(q.pop(2000, out));  // 1.5 s settle not over
  TEST_ASSERT_TRUE(q.pop(2500, out));
  TEST_ASSERT_EQUAL_STRING("temp_24", out.code.c_str());
  TEST_ASSERT_TRUE(q.empty());
}

static void test_queue_many_schedules_in_one_minute_never_block() {
  // The v2.0 firmware slept 1.5 s per schedule inside loop(); three of them
  // tripped the 5 s watchdog. Now they queue and nothing waits.
  CommandQueue q;
  for (int i = 0; i < 4; ++i) {
    Schedule s; s.id = "t" + std::to_string(i); s.temperature = 22;
    TEST_ASSERT_TRUE(q.push(planSchedule(s, codesOf({"poweron", "temp_22"})), 0));
  }
  TEST_ASSERT_EQUAL((size_t)8, q.size());
  IrStep out;
  int sent = 0;
  for (uint32_t t = 0; t <= 10000; t += 10) {
    while (q.pop(t, out)) ++sent;
  }
  TEST_ASSERT_EQUAL(8, sent);
}

static void test_queue_capacity_and_wraparound() {
  CommandQueue q;
  std::vector<IrStep> big(CommandQueue::kCapacity + 1);
  TEST_ASSERT_FALSE(q.push(big, 0));
  TEST_ASSERT_TRUE(q.empty());
  IrStep a; a.code = "a"; a.delayMs = 100;
  TEST_ASSERT_TRUE(q.push({a}, 0xFFFFFFC0u));  // due after millis() wraps
  IrStep out;
  TEST_ASSERT_FALSE(q.pop(0xFFFFFFF0u, out));
  TEST_ASSERT_TRUE(q.pop(0x00000030u, out));
}

// ------------------------------------------------------------ BOOT button
static void test_button_short_press_ignored() {
  ButtonGesture b;
  b.update(true, 0);
  TEST_ASSERT_EQUAL(ButtonAction::None, b.update(false, 500));
}

static void test_button_portal_window() {
  ButtonGesture b;
  b.update(true, 1000);
  TEST_ASSERT_EQUAL(ButtonFeedback::PortalArmed, b.feedback(4000));
  TEST_ASSERT_EQUAL(ButtonAction::OpenPortal, b.update(false, 4000));
  b.update(true, 10000);
  TEST_ASSERT_EQUAL(ButtonFeedback::ResetCountdown, b.feedback(16000));
  TEST_ASSERT_EQUAL(ButtonAction::None, b.update(false, 16000));  // 6 s: nothing
}

static void test_button_factory_reset_fires_once() {
  ButtonGesture b;
  b.update(true, 0);
  TEST_ASSERT_EQUAL(ButtonAction::None, b.update(true, 9999));
  TEST_ASSERT_EQUAL(ButtonAction::FactoryReset, b.update(true, 10000));
  TEST_ASSERT_EQUAL(ButtonAction::None, b.update(true, 12000));
  TEST_ASSERT_EQUAL(ButtonAction::None, b.update(false, 13000));
}

// ---------------------------------------------------------------- timezone
static void test_posix_tz_validation() {
  TEST_ASSERT_TRUE(isValidPosixTz("IST-5:30"));
  TEST_ASSERT_TRUE(isValidPosixTz("UTC0"));
  TEST_ASSERT_TRUE(isValidPosixTz("CET-1CEST,M3.5.0,M10.5.0/3"));
  TEST_ASSERT_TRUE(isValidPosixTz("<+0545>-5:45"));
  TEST_ASSERT_FALSE(isValidPosixTz(""));
  TEST_ASSERT_FALSE(isValidPosixTz("IST"));             // no offset
  TEST_ASSERT_FALSE(isValidPosixTz("Asia/Kolkata"));    // IANA name, not POSIX
  TEST_ASSERT_FALSE(isValidPosixTz("IST-5:30; rm"));    // bad characters
  TEST_ASSERT_FALSE(isValidPosixTz(std::string(60, 'A') + "0"));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_schedule_fires_on_matching_day_and_time);
  RUN_TEST(test_disabled_schedule_never_fires);
  RUN_TEST(test_runner_fires_once_per_minute);
  RUN_TEST(test_runner_does_not_refire_after_schedule_edit_in_same_minute);
  RUN_TEST(test_schedule_validation);
  RUN_TEST(test_schedule_list_rejects_duplicate_ids);
  RUN_TEST(test_schedule_list_limits);
  RUN_TEST(test_runner_restored_minute_does_not_refire_after_reboot);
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
  RUN_TEST(test_cooling_code_preference);
  RUN_TEST(test_plan_cooling_notes_fallback);
  RUN_TEST(test_plan_schedule_off);
  RUN_TEST(test_plan_schedule_on_with_temperature);
  RUN_TEST(test_queue_releases_steps_on_time);
  RUN_TEST(test_queue_many_schedules_in_one_minute_never_block);
  RUN_TEST(test_queue_capacity_and_wraparound);
  RUN_TEST(test_button_short_press_ignored);
  RUN_TEST(test_button_portal_window);
  RUN_TEST(test_button_factory_reset_fires_once);
  RUN_TEST(test_posix_tz_validation);
  return UNITY_END();
}
