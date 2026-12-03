#!/usr/bin/env python3
"""Smart AC device simulator: the firmware's REST API v1 without hardware.

Lets you run and develop the mobile app (or try the API with curl) when no
ESP32 is at hand. It follows docs/API.md: same endpoints, same JSON, same
API-key check, same validation limits and error format, and the same
decision rules as the firmware (auto mode, schedule plans, cooling-code
fallback). Nothing is transmitted: "sending" an IR code records it in the
event log and changes the simulated AC.

    python tools/device_simulator.py                 # http://0.0.0.0:8080, key "simulator1"
    python tools/device_simulator.py --port 9000 --key mykey1234 --temp 29.5
    python tools/device_simulator.py --fast          # room reacts 10x faster (demos)

In the app: Add Device -> address <your PC's IP>:8080, API key simulator1.

The room temperature drifts slowly around --temp and reacts to the
simulated AC (cooling while it is on), so the auto mode can be watched
changing state. Only the Python standard library is used.
"""
from __future__ import annotations

import argparse
import json
import math
import re
import secrets
import threading
import time
from datetime import datetime, timedelta, timezone
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

VERSION = "2.1.0-sim"
CODES_FILE = Path(__file__).resolve().parent.parent / "firmware" / "SmartAC" / "data" / "irCodes.json"
NAME_RE = re.compile(r"^[a-z0-9_]{1,32}$")
API_KEY_RE = re.compile(r"^[A-Za-z0-9]{8,32}$")
MAX_CODES, MAX_SCHEDULES, MAX_EVENTS, QUEUE_CAPACITY = 64, 16, 32, 24
POWER_ON_SETTLE_S = 1.5  # firmware: kPowerOnSettleMs
AUTO_COOLDOWN_S = 600    # firmware: AutoConfig::cooldownMs
DEFAULT_TZ = "IST-5:30"


# ----------------------------------------------------------- shared rules
def is_valid_posix_tz(tz: object) -> bool:
    """Same rules as firmware/SmartAC/tz.cpp."""
    if not isinstance(tz, str) or not 4 <= len(tz) <= 48:
        return False
    if tz.startswith("<"):
        close = tz.find(">")
        if close < 2:
            return False
        i = close + 1
    else:
        i = 0
        while i < len(tz) and tz[i].isascii() and tz[i].isalpha():
            i += 1
        if i < 3:
            return False
    if i < len(tz) and tz[i] in "+-":
        i += 1
    if i >= len(tz) or not tz[i].isdigit():
        return False
    return re.fullmatch(r"[A-Za-z0-9+\-:,./<>]+", tz) is not None


def posix_utc_offset(tz: str) -> timedelta:
    """UTC offset of the standard time in a POSIX TZ string ("IST-5:30" -> +5:30). DST is ignored."""
    m = re.match(r"^(?:<[^>]+>|[A-Za-z]{3,})([+-]?)(\d{1,2})(?::(\d{2}))?", tz)
    if not m:
        return timedelta(0)
    sign = -1 if m.group(1) != "-" else 1  # POSIX offsets are west-positive
    return sign * timedelta(hours=int(m.group(2)), minutes=int(m.group(3) or 0))


def choose_cooling_code(celsius: int, codes) -> str:
    """firmware: chooseCoolingCode() in ac_plan.cpp."""
    for name in (f"temp_{celsius}", "mode_cool", "poweron"):
        if name in codes:
            return name
    return ""


def plan_cooling(celsius: int, source: str, codes) -> list[dict]:
    code = choose_cooling_code(celsius, codes)
    if not code:
        return []
    if code == f"temp_{celsius}":
        note = f"set AC to {celsius}C"
    elif code == "mode_cool":
        note = f"temp_{celsius} not captured - sent mode_cool (Cool at the AC's last set-point)"
    else:
        note = f"temp_{celsius} and mode_cool not captured - sent poweron"
    return [{"code": code, "delay": 0.0, "source": source, "note": note}]


def plan_schedule(s: dict, codes) -> tuple[list[dict], str]:
    """firmware: planSchedule() in ac_plan.cpp. Returns (steps, problem)."""
    tag = f"{s['id']}: "
    if s["action"] == "off":
        if "poweroff" not in codes:
            return [], tag + "poweroff code missing"
        return [{"code": "poweroff", "delay": 0.0, "source": "schedule", "note": tag + "AC off"}], ""
    if not s["temperature"]:
        if "poweron" not in codes:
            return [], tag + "poweron code missing"
        return [{"code": "poweron", "delay": 0.0, "source": "schedule", "note": tag + "AC on"}], ""
    cool = plan_cooling(s["temperature"], "schedule", codes)
    if not cool:
        return [], tag + f"no usable IR code (need temp_{s['temperature']}, mode_cool or poweron)"
    cool[0]["note"] = tag + cool[0]["note"]
    steps = []
    if "poweron" in codes and cool[0]["code"] != "poweron":
        steps.append({"code": "poweron", "delay": 0.0, "source": "schedule", "note": tag + "AC on"})
        cool[0]["delay"] = POWER_ON_SETTLE_S
    return steps + cool, ""


def validate_schedules(body) -> tuple[list[dict] | None, str]:
    """firmware: schedule_store::fromJson() + validateScheduleList()."""
    if not isinstance(body, list):
        return None, "Body must be a JSON array"
    if len(body) > MAX_SCHEDULES:
        return None, f"too many schedules (max {MAX_SCHEDULES})"
    out, seen = [], set()

    def as_int(v, default):
        return v if isinstance(v, int) and not isinstance(v, bool) else default

    for s in body:
        if not isinstance(s, dict):
            return None, "schedule '': must be an object"
        sid = s.get("id") if isinstance(s.get("id"), str) else ""
        action = s.get("action", "on")
        if action not in ("on", "off"):
            return None, 'action must be "on" or "off"'
        hour, minute = as_int(s.get("hour"), -1), as_int(s.get("minute"), -1)
        temp = as_int(s.get("temperature", 0) or 0, -1)
        days = s.get("days", [])
        if not isinstance(days, list) or any(as_int(d, -1) not in range(7) for d in days):
            return None, "days must contain values 0 (Sun) to 6 (Sat)"
        err = ""
        if not 1 <= len(sid) <= 32:
            err = "id must be 1-32 characters"
        elif not 0 <= hour <= 23:
            err = "hour must be 0-23"
        elif not 0 <= minute <= 59:
            err = "minute must be 0-59"
        elif temp != 0 and not 16 <= temp <= 30:
            err = "temperature must be 0 (unchanged) or 16-30"
        elif not days:
            err = "at least one day must be selected"
        elif sid in seen:
            err = "id is used by another schedule"
        if err:
            return None, f"schedule '{sid}': {err}"
        seen.add(sid)
        out.append({"id": sid, "action": action, "hour": hour, "minute": minute,
                    "temperature": temp, "enabled": bool(s.get("enabled", True)), "days": sorted(set(days))})
    return out, ""


def validate_codes(body) -> str:
    if not isinstance(body, dict):
        return "expected an object of name -> [timings]"
    if len(body) > MAX_CODES:
        return "too many codes"
    for name, t in body.items():
        if not NAME_RE.match(name):
            return f"bad code name '{name}'"
        if not isinstance(t, list) or len(t) % 2 == 0 or not all(
                isinstance(x, int) and not isinstance(x, bool) and 50 <= x <= 60000 for x in t):
            return f"'{name}': timings must be an odd-length list of 50-60000 us"
    return ""


# ------------------------------------------------------------------ device
class Device:
    """State of one simulated controller (thread-safe)."""

    def __init__(self, api_key: str, room_temp: float, codes: dict[str, list[int]], speed: float = 1.0):
        self.lock = threading.Lock()
        self.api_key = api_key
        self.speed = speed
        self.started = time.monotonic()
        self.base_temp = room_temp
        self.room_temp = room_temp
        self.humidity = 58.0
        self.codes = codes
        self.timezone = DEFAULT_TZ
        self.last_command = ""
        self.ac_on = False
        self.ac_setpoint = 24
        self.auto = {"enabled": False, "threshold": 28.0, "hysteresis": 1.0, "target": 22}
        self.auto_state = "disabled"
        self.auto_last_fire: float | None = None
        self.schedules: list[dict] = []
        self.events: list[dict] = []
        self.queue: list[dict] = []  # {"step":..., "due": monotonic}
        self.last_minute = None
        self.log("system", f"boot, firmware {VERSION}, {len(codes)} IR codes, 0 schedules")

    # ---------------------------------------------------------------- helpers
    def uptime(self) -> int:
        return int(time.monotonic() - self.started)

    def local_now(self) -> datetime:
        return datetime.now(timezone.utc).astimezone(timezone(posix_utc_offset(self.timezone)))

    def log(self, source: str, message: str) -> None:
        self.events.append({"uptimeS": self.uptime(), "epoch": int(time.time()), "source": source, "message": message})
        del self.events[:-MAX_EVENTS]

    def send(self, code: str) -> bool:
        if code not in self.codes:
            return False
        self.last_command = code
        if code == "poweroff":
            self.ac_on = False
        elif code == "poweron" or code.startswith(("temp_", "mode_", "fan_", "swing_")):
            self.ac_on = True
            if code.startswith("temp_"):
                self.ac_setpoint = int(code[5:])
        return True

    def queue_plan(self, steps: list[dict], source: str) -> None:
        if not steps:
            return
        if len(self.queue) + len(steps) > QUEUE_CAPACITY:
            self.log(source, "IR queue full - command dropped")
            return
        due = max(time.monotonic(), self.queue[-1]["due"] if self.queue else 0.0)
        for st in steps:
            due += st["delay"]
            self.queue.append({"step": st, "due": due})

    def auto_json(self) -> dict:
        target = self.auto["target"]
        return {**self.auto, "state": self.auto_state,
                "targetCodeAvailable": f"temp_{target}" in self.codes,
                "effectiveCode": choose_cooling_code(target, self.codes) or None}

    # ------------------------------------------------------- control tick
    def tick(self) -> None:
        with self.lock:
            # Room model: drift around the base temperature, pulled towards the
            # set-point while the AC runs.
            t = time.monotonic()
            goal = float(self.ac_setpoint) if self.ac_on else self.base_temp + 0.4 * math.sin(t / 90)
            self.room_temp += (goal - self.room_temp) * min(1.0, 0.01 * self.speed)
            self.humidity = 58 + 4 * math.sin(t / 120) - (6 if self.ac_on else 0)

            self._auto(t)
            self._schedules()
            while self.queue and self.queue[0]["due"] <= t:
                st = self.queue.pop(0)["step"]
                ok = self.send(st["code"])
                self.log(st["source"], st["note"] if ok else f"IR code '{st['code']}' missing")

    def _auto(self, t: float) -> None:
        # Same rules as firmware/SmartAC/auto_controller.cpp
        a = self.auto
        cooled_down = self.auto_last_fire is None or t - self.auto_last_fire >= AUTO_COOLDOWN_S
        fire = False
        if not a["enabled"]:
            self.auto_state = "disabled"
        elif self.auto_state == "cooling":
            if self.room_temp < a["threshold"] - a["hysteresis"]:
                self.auto_state = "idle"
            elif self.room_temp > a["threshold"] and cooled_down:
                fire = True
        elif self.room_temp > a["threshold"]:
            self.auto_state = "cooling"
            fire = cooled_down
        else:
            self.auto_state = "idle"
        if fire:
            self.auto_last_fire = t
            self.log("auto", f"room {self.room_temp:.1f}C above threshold")
            steps = plan_cooling(a["target"], "auto", self.codes)
            if not steps:
                self.log("auto", f"no usable IR code (need temp_{a['target']}, mode_cool or poweron)")
            self.queue_plan(steps, "auto")

    def _schedules(self) -> None:
        # Each schedule fires at most once in its minute (firmware/SmartAC/schedule.cpp)
        now = self.local_now()
        minute = now.strftime("%Y%m%d%H%M")
        if minute == self.last_minute:
            return
        self.last_minute = minute
        weekday = (now.weekday() + 1) % 7  # Python Monday=0 -> API Sunday=0
        for s in self.schedules:
            if s["enabled"] and weekday in s["days"] and (s["hour"], s["minute"]) == (now.hour, now.minute):
                steps, problem = plan_schedule(s, self.codes)
                if problem:
                    self.log("schedule", problem)
                self.queue_plan(steps, "schedule")

    def status_json(self, host: str) -> dict:
        local = self.local_now().isoformat(timespec="seconds")
        return {
            "device": {"hostname": "smartac-sim001", "version": VERSION, "ip": host, "rssi": -55,
                       "uptimeS": self.uptime(), "freeHeap": 182000, "resetReason": "power_on"},
            "network": {"ssid": "SimulatorNet", "connected": True},
            "sensor": {"temperatureC": round(self.room_temp, 1), "humidityPct": round(self.humidity), "healthy": True},
            "time": {"valid": True, "local": local, "rtc": True, "ntpSynced": True, "timezone": self.timezone},
            "auto": self.auto_json(),
            "ir": {"lastCommand": self.last_command, "codes": sorted(self.codes), "pending": len(self.queue)},
            "schedules": len(self.schedules),
        }


# --------------------------------------------------------------------- HTTP
GET_PATHS = {"/api/v1/health", "/api/v1/status", "/api/v1/ir/codes", "/api/v1/ir/codes/raw", "/api/v1/auto",
             "/api/v1/schedules", "/api/v1/events", "/api/v1/settings"}
POST_PATHS = {"/api/v1/ir/send", "/api/v1/system/reboot", "/api/v1/settings/rotate-key"}
PUT_PATHS = {"/api/v1/auto", "/api/v1/schedules", "/api/v1/ir/codes", "/api/v1/settings"}


def make_handler(dev: Device):
    class Handler(BaseHTTPRequestHandler):
        server_version = "SmartAC-Sim"

        def log_message(self, fmt, *args):  # quieter console
            if not getattr(self.server, "quiet", False):
                print(f"{self.command} {self.path} -> {args[1] if len(args) > 1 else ''}")

        # -------------------------------------------------------- plumbing
        def cors(self):
            self.send_header("Access-Control-Allow-Origin", "*")
            self.send_header("Access-Control-Allow-Methods", "GET, POST, PUT, OPTIONS")
            self.send_header("Access-Control-Allow-Headers", "Content-Type, X-API-Key")

        def reply(self, status: int, payload) -> None:
            data = json.dumps(payload).encode()
            self.send_response(status)
            self.cors()
            self.send_header("Content-Type", "application/json")
            self.send_header("Content-Length", str(len(data)))
            self.end_headers()
            self.wfile.write(data)

        def error(self, status: int, code: str, message: str) -> None:
            self.reply(status, {"error": {"code": code, "message": message}})

        def body(self):
            n = int(self.headers.get("Content-Length") or 0)
            if n == 0:
                self.error(400, "bad_request", "Request body is required")
                return None
            try:
                return json.loads(self.rfile.read(n))
            except (json.JSONDecodeError, UnicodeDecodeError) as e:
                self.error(400, "bad_json", f"Invalid JSON: {getattr(e, 'msg', e)}")
                return None

        def route(self, allowed: set[str]) -> str | None:
            """Like the firmware: unknown endpoints are 404 before the key is checked."""
            path = self.path.split("?")[0]
            if path not in allowed:
                self.error(404, "not_found", f"No such endpoint: {path}")
                return None
            if path != "/api/v1/health" and self.headers.get("X-API-Key") != dev.api_key:
                self.error(401, "unauthorized", "Missing or wrong X-API-Key header")
                return None
            return path

        # ---------------------------------------------------------- routes
        def do_OPTIONS(self):
            self.send_response(204)
            self.cors()
            self.end_headers()

        def do_GET(self):
            path = self.route(GET_PATHS)
            if path is None:
                return
            with dev.lock:
                if path == "/api/v1/health":
                    return self.reply(200, {"status": "ok", "version": VERSION, "uptimeS": dev.uptime()})
                if path == "/api/v1/status":
                    return self.reply(200, dev.status_json(self.server.server_address[0]))
                if path == "/api/v1/ir/codes":
                    return self.reply(200, {"codes": sorted(dev.codes)})
                if path == "/api/v1/ir/codes/raw":
                    return self.reply(200, dev.codes)
                if path == "/api/v1/auto":
                    return self.reply(200, dev.auto_json())
                if path == "/api/v1/schedules":
                    return self.reply(200, dev.schedules)
                if path == "/api/v1/events":
                    return self.reply(200, dev.events)
                return self.reply(200, {"hostname": "smartac-sim001", "timezone": dev.timezone})

        def do_POST(self):
            path = self.route(POST_PATHS)
            if path is None:
                return
            if path == "/api/v1/system/reboot":
                with dev.lock:
                    dev.log("api", "reboot requested")
                return self.reply(202, {"ok": True})
            if path == "/api/v1/settings/rotate-key":
                alphabet = "abcdefghijkmnpqrstuvwxyzABCDEFGHJKLMNPQRSTUVWXYZ23456789"  # firmware's
                with dev.lock:
                    dev.api_key = "".join(secrets.choice(alphabet) for _ in range(16))
                    dev.log("api", "API key rotated")
                    return self.reply(200, {"apiKey": dev.api_key})
            b = self.body()
            if b is None:
                return
            code = b.get("code", "") if isinstance(b, dict) else ""
            if not isinstance(code, str) or not code:
                return self.error(400, "bad_request", "'code' is required")
            with dev.lock:
                if not dev.send(code):
                    return self.error(404, "unknown_code", f"IR code '{code}' is not stored on the device")
                dev.log("api", f"sent {code}")
            self.reply(200, {"ok": True, "code": code})

        def do_PUT(self):
            path = self.route(PUT_PATHS)
            if path is None:
                return
            b = self.body()
            if b is None:
                return
            with dev.lock:
                if path == "/api/v1/auto":
                    return self.put_auto(b)
                if path == "/api/v1/settings":
                    return self.put_settings(b)
                if path == "/api/v1/schedules":
                    lst, err = validate_schedules(b)
                    if err:
                        return self.error(400 if err.startswith("Body") else 422,
                                          "bad_request" if err.startswith("Body") else "invalid_schedule", err)
                    dev.schedules = lst
                    dev.log("api", f"schedules updated ({len(lst)})")
                    return self.reply(200, dev.schedules)
                err = validate_codes(b)
                if err:
                    return self.error(422, "invalid_codes", err)
                dev.codes = b
                dev.log("api", f"IR code set replaced ({len(b)} codes)")
                return self.reply(200, {"codes": sorted(dev.codes)})

        def put_auto(self, b) -> None:
            if not isinstance(b, dict):
                return self.error(400, "bad_request", "Body must be a JSON object")
            c = dict(dev.auto)
            try:
                if b.get("enabled") is not None:
                    c["enabled"] = bool(b["enabled"])
                for k in ("threshold", "hysteresis"):
                    if b.get(k) is not None:
                        c[k] = float(b[k])
                if b.get("target") is not None:
                    c["target"] = int(b["target"])
            except (TypeError, ValueError):
                c["threshold"] = -1.0  # like the firmware: unparseable -> fails validation
            if not (15 <= c["threshold"] <= 45 and 0 <= c["hysteresis"] <= 5 and 16 <= c["target"] <= 30):
                return self.error(422, "invalid_config", "threshold 15-45, hysteresis 0-5, target 16-30")
            dev.auto = c
            dev.auto_state = "no_data" if c["enabled"] else "disabled"
            dev.auto_last_fire = None  # firmware: configure() resets the cooldown
            dev.log("api", f"auto mode {'on' if c['enabled'] else 'off'}, >{c['threshold']:.1f}C -> {c['target']}C")
            return self.reply(200, dev.auto_json())

        def put_settings(self, b) -> None:
            if not isinstance(b, dict):
                return self.error(400, "bad_request", "Body must be a JSON object")
            tz, key = b.get("timezone"), b.get("apiKey")
            if tz is not None and not is_valid_posix_tz(tz):
                return self.error(422, "invalid_settings", "timezone must be a POSIX TZ string such as IST-5:30")
            if key is not None and not (isinstance(key, str) and API_KEY_RE.match(key)):
                return self.error(422, "invalid_settings", "apiKey must be 8-32 letters/digits")
            if tz is not None and tz != dev.timezone:
                dev.timezone = tz
                dev.log("api", f"timezone set to {tz}")
            if key is not None and key != dev.api_key:
                dev.api_key = key
                dev.log("api", "API key changed")
            return self.reply(200, {"hostname": "smartac-sim001", "timezone": dev.timezone})

    return Handler


def start(dev: Device, host: str = "0.0.0.0", port: int = 8080, quiet: bool = False) -> ThreadingHTTPServer:
    """Starts the control loop and the HTTP server in background threads."""
    stop = threading.Event()

    def ticker():
        while not stop.wait(1.0):  # 1 s control tick, like CONTROL_INTERVAL_MS
            dev.tick()

    threading.Thread(target=ticker, daemon=True).start()
    srv = ThreadingHTTPServer((host, port), make_handler(dev))
    srv.quiet = quiet  # type: ignore[attr-defined]
    srv.stop_ticker = stop  # type: ignore[attr-defined]
    threading.Thread(target=srv.serve_forever, daemon=True).start()
    return srv


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--host", default="0.0.0.0")
    ap.add_argument("--port", type=int, default=8080)
    ap.add_argument("--key", default="simulator1", help="API key (default: simulator1)")
    ap.add_argument("--temp", type=float, default=29.0, help="starting room temperature in C (default 29)")
    ap.add_argument("--codes", type=Path, default=CODES_FILE, help="irCodes.json to load")
    ap.add_argument("--fast", action="store_true", help="room temperature reacts 10x faster")
    args = ap.parse_args()

    dev = Device(args.key, args.temp, json.loads(args.codes.read_text()), speed=10.0 if args.fast else 1.0)
    srv = start(dev, args.host, args.port)
    print(f"Smart AC simulator on http://{args.host}:{args.port}/api/v1  (API key: {args.key}, {len(dev.codes)} IR codes)")
    try:
        threading.Event().wait()
    except KeyboardInterrupt:
        srv.shutdown()


if __name__ == "__main__":
    main()
