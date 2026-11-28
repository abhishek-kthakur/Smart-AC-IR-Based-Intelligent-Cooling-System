// Types mirroring the firmware REST API v1 (see docs/API.md).

export type AutoState = 'disabled' | 'no_data' | 'idle' | 'cooling';

export interface AutoConfig {
  enabled: boolean;
  threshold: number;
  hysteresis: number;
  target: number;
  state?: AutoState;
  targetCodeAvailable?: boolean;
}

export interface DeviceStatus {
  device: {
    hostname: string;
    version: string;
    ip: string;
    rssi: number;
    uptimeS: number;
    freeHeap: number;
  };
  sensor: {
    temperatureC: number | null;
    humidityPct: number | null;
    healthy: boolean;
  };
  time: { valid: boolean; local: string; rtc: boolean; ntpSynced: boolean };
  auto: AutoConfig;
  ir: { lastCommand: string; codes: string[] };
  schedules: number;
}

export type ScheduleAction = 'on' | 'off';

export interface Schedule {
  id: string;
  action: ScheduleAction;
  hour: number; // 0-23
  minute: number; // 0-59
  days: number[]; // 0 = Sunday .. 6 = Saturday
  temperature: number; // 0 = unchanged, else 16-30 (on only)
  enabled: boolean;
}

export interface DeviceEvent {
  uptimeS: number;
  epoch?: number;
  source: 'api' | 'auto' | 'schedule' | 'system' | string;
  message: string;
}

export interface Health {
  status: 'ok';
  version: string;
  uptimeS: number;
}

/** Well-known IR code names used by the app. */
export const IrCodes = {
  powerOn: 'poweron',
  powerOff: 'poweroff',
  swingOn: 'swing_on',
  swingOff: 'swing_off',
  mode: (m: 'cool' | 'fan' | 'dry' | 'auto') => `mode_${m}`,
  fan: (f: 'low' | 'mid' | 'high') => `fan_${f}`,
  temperature: (c: number) => `temp_${c}`,
} as const;
