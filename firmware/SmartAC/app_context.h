// All long-lived services, owned in one place and passed by reference.
#pragma once

#include "ac_plan.h"
#include "auto_controller.h"
#include "event_log.h"
#include "ir_controller.h"
#include "network_manager.h"
#include "schedule.h"
#include "sensor_manager.h"
#include "settings.h"
#include "time_service.h"

struct AppContext {
  Settings settings;
  EventLog events;
  SensorManager sensors;
  TimeService clock;
  IrController ir;
  smartac::CommandQueue irQueue;  // timed IR steps from auto mode and schedules
  smartac::AutoController autoCtl;
  smartac::ScheduleRunner scheduler;
  WifiService network{settings};
  bool rebootRequested = false;
  uint32_t rebootAtMs = 0;
};
