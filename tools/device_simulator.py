#!/usr/bin/env python3
"""Smart AC device simulator: the firmware's REST API v1 without hardware.

Lets you run and develop the mobile app (or try the API with curl) when no
ESP32 is at hand. It follows docs/API.md: same endpoints, same JSON, same
API-key check, same validation limits and error format. Nothing is
transmitted: "sending" an IR code just records it in the event log.

    python tools/device_simulator.py                 # http://0.0.0.0:8080, key "simulator1"
    python tools/device_simulator.py --port 9000 --key mykey1234 --temp 29.5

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
import threading
import time
from datetime import datetime, timezone
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

VERSION = "2.0.0-sim"
CODES_FILE = Path(__file__).resolve().parent.parent / "firmware" / "SmartAC" / "data" / "irCodes.json"
NAME_RE = re.compile(r"^[a-z0-9_]{1,32}$")
MAX_CODES, MAX_SCHEDULES = 64, 16


class Device:
    """State of one simulated controller (thread-safe)."""

    def __init__(self, api_key: str, room_temp: float, codes: dict[str, list[int]]):
        self.lock = threading.Lock()
        self.api_key = api_key
        self.started = time.monotonic()
        self.base_temp = room_temp
        self.room_temp = room_temp
        self.humidity = 58.0
        self.codes = codes
        self.last_command = ""
        self.ac_on = False
        self.auto = {"enabled": False, "threshold": 28.0, "hysteresis": 1.0, "target": 22}
        self.auto_state = "disabled"
        self.auto_last_fire = -1e9
        self.schedules: list[dict] = []
        self.events: list[dict] = []
        self.last_minute = None
        self.log("system", f"boot, firmware {VERSION}, {len(codes)} IR codes, 0 schedules")

    # ---------------------------------------------------------------- helpers
    def uptime(self) -> int:
        return int(time.monotonic() - self.started)

    def log(self, source: str, message: str) -> None:
        self.events.append({"uptimeS": self.uptime(), "epoch": int(time.time()), "source": source, "message": message})
        del self.events[:-32]  # ring buffer of 32, like the firmware

    def send(self, code: str) -> bool:
        if code not in self.codes:
            return False
        self.last_command = code
        if code == "poweroff":
            self.ac_on = False
        elif code == "poweron" or code.startswith(("temp_", "mode_", "fan_")):
            self.ac_on = True
        return True

    def apply_temperature(self, celsius: int, source: str) -> None:
        name = f"temp_{celsius}"
        if self.send(name):
            self.log(source, f"set AC to {celsius}C")
        elif self.send("poweron"):
            self.log(source, f"{name} not captured - sent poweron instead")
        else:
            self.log(source, f"no usable IR code (need {name} or poweron)")

    # ------------------------------------------------------- 1 s control tick
    def tick(self) -> None:
        with self.lock:
            # Room model: drift around the base temperature, pulled down while the AC runs.
            t = time.monotonic()
            goal = 24.0 if self.ac_on else self.base_temp + 0.4 * math.sin(t / 90)
            self.room_temp += (goal - self.room_temp) * 0.01
            self.humidity = 58 + 4 * math.sin(t / 120) - (6 if self.ac_on else 0)

            # Same rules as firmware/SmartAC/auto_controller.cpp
            a = self.auto
            if not a["enabled"]:
                self.auto_state = "disabled"
            elif self.auto_state == "cooling":
                if self.room_temp < a["threshold"] - a["hysteresis"]:
                    self.auto_state = "idle"
                elif self.room_temp > a["threshold"] and t - self.auto_last_fire >= 600:
                    self.auto_last_fire = t
                    self.log("auto", f"room {self.room_temp:.1f}C above threshold")
                    self.apply_temperature(a["target"], "auto")
            elif self.room_temp > a["threshold"]:
                self.auto_state = "cooling"
                if t - self.auto_last_fire >= 600:
                    self.auto_last_fire = t
                    self.log("auto", f"room {self.room_temp:.1f}C above threshold")
                    self.apply_temperature(a["target"], "auto")
            else:
                self.auto_state = "idle"

            # Timers: each fires at most once in its minute (firmware/SmartAC/schedule.cpp)
            now = datetime.now()
            minute = now.strftime("%Y%m%d%H%M")
            if minute != self.last_minute:
                self.last_minute = minute
                weekday = (now.weekday() + 1) % 7  # Python Monday=0 -> API Sunday=0
                for s in self.schedules:
                    if s["enabled"] and weekday in s["days"] and (s["hour"], s["minute"]) == (now.hour, now.minute):
                        if s["action"] == "off":
                            ok = self.send("poweroff")
                            self.log("schedule", f"{s['id']}: " + ("AC off" if ok else "poweroff code missing"))
                        else:
                            ok = self.send("poweron")
                            self.log("schedule", f"{s['id']}: " + ("AC on" if ok else "poweron code missing"))
                            if ok and s["temperature"]:
                                self.apply_temperature(s["temperature"], "schedule")

    # ------------------------------------------------------------ JSON views
    def auto_json(self) -> dict:
        return {**self.auto, "state": self.auto_state, "targetCodeAvailable": f"temp_{self.auto['target']}" in self.codes}

    def status_json(self, host: str) -> dict:
        local = datetime.now(timezone.utc).astimezone().isoformat(timespec="seconds")
        return {
            "device": {"hostname": "smartac-sim001", "version": VERSION, "ip": host, "rssi": -55,
                       "uptimeS": self.uptime(), "freeHeap": 182000},
            "sensor": {"temperatureC": round(self.room_temp, 1), "humidityPct": round(self.humidity), "healthy": True},
            "time": {"valid": True, "local": local, "rtc": True, "ntpSynced": True},
            "auto": self.auto_json(),
            "ir": {"lastCommand": self.last_command, "codes": sorted(self.codes)},
            "schedules": len(self.schedules),
        }


def validate_schedules(body) -> tuple[list[dict] | None, str]:
    if not isinstance(body, list):
        return None, "Body must be a JSON array"
    if len(body) > MAX_SCHEDULES:
        return None, f"at most {MAX_SCHEDULES} schedules"
    out = []
    for i, s in enumerate(body):
        if not isinstance(s, dict):
            return None, f"schedule {i}: must be an object"
        sid = str(s.get("id", ""))
        days = s.get("days", [])
        temp = int(s.get("temperature", 0) or 0)
        hour, minute = int(s.get("hour", -1)), int(s.get("minute", -1))
        if not 1 <= len(sid) <= 32:
            return None, f"schedule {i}: id must be 1-32 characters"
        if s.get("action") not in ("on", "off"):
            return None, f"schedule {i}: action must be on or off"
        if not 0 <= hour <= 23:
            return None, f"schedule {i}: hour must be 0-23"
        if not 0 <= minute <= 59:
            return None, f"schedule {i}: minute must be 0-59"
        if temp != 0 and not 16 <= temp <= 30:
            return None, f"schedule {i}: temperature must be 0 (unchanged) or 16-30"
        if not isinstance(days, list) or not days or any(not isinstance(d, int) or not 0 <= d <= 6 for d in days):
            return None, f"schedule {i}: at least one day must be selected"
        out.append({"id": sid, "action": s["action"], "hour": hour, "minute": minute,
                    "days": sorted(set(days)), "temperature": temp, "enabled": bool(s.get("enabled", True))})
    return out, ""


def validate_codes(body) -> str:
    if not isinstance(body, dict):
        return "expected an object of name -> [timings]"
    if len(body) > MAX_CODES:
        return "too many codes"
    for name, t in body.items():
        if not NAME_RE.match(name):
            return f"bad code name '{name}'"
        if not isinstance(t, list) or len(t) % 2 == 0 or not all(isinstance(x, int) and 50 <= x <= 60000 for x in t):
            return f"'{name}': timings must be an odd-length list of 50-60000 us"
    return ""


def make_handler(dev: Device):
    class Handler(BaseHTTPRequestHandler):
        server_version = "SmartAC-Sim"

        def log_message(self, fmt, *args):  # quieter console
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
            except json.JSONDecodeError as e:
                self.error(400, "bad_json", f"Invalid JSON: {e.msg}")
                return None

        def authorized(self) -> bool:
            if self.headers.get("X-API-Key") == dev.api_key:
                return True
            self.error(401, "unauthorized", "Missing or wrong X-API-Key header")
            return False

        # ---------------------------------------------------------- routes
        def do_OPTIONS(self):
            self.send_response(204)
            self.cors()
            self.end_headers()

        def do_GET(self):
            path = self.path.split("?")[0]
            if path == "/api/v1/health":
                return self.reply(200, {"status": "ok", "version": VERSION, "uptimeS": dev.uptime()})
            if not path.startswith("/api/v1/"):
                return self.error(404, "not_found", f"No such endpoint: {path}")
            if not self.authorized():
                return
            with dev.lock:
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
            self.error(404, "not_found", f"No such endpoint: {path}")

        def do_POST(self):
            path = self.path.split("?")[0]
            if path not in ("/api/v1/ir/send", "/api/v1/system/reboot"):
                return self.error(404, "not_found", f"No such endpoint: {path}")
            if not self.authorized():
                return
            if path == "/api/v1/system/reboot":
                with dev.lock:
                    dev.log("api", "reboot requested")
                return self.reply(202, {"ok": True})
            b = self.body()
            if b is None:
                return
            code = b.get("code", "") if isinstance(b, dict) else ""
            if not code:
                return self.error(400, "bad_request", "'code' is required")
            with dev.lock:
                if not dev.send(code):
                    return self.error(404, "unknown_code", f"IR code '{code}' is not stored on the device")
                dev.log("api", f"sent {code}")
            self.reply(200, {"ok": True, "code": code})

        def do_PUT(self):
            path = self.path.split("?")[0]
            if path not in ("/api/v1/auto", "/api/v1/schedules", "/api/v1/ir/codes"):
                return self.error(404, "not_found", f"No such endpoint: {path}")
            if not self.authorized():
                return
            b = self.body()
            if b is None:
                return
            with dev.lock:
                if path == "/api/v1/auto":
                    if not isinstance(b, dict):
                        return self.error(400, "bad_request", "Body must be a JSON object")
                    c = dict(dev.auto)
                    for k in ("enabled", "threshold", "hysteresis", "target"):
                        if b.get(k) is not None:
                            c[k] = b[k]
                    c["enabled"] = bool(c["enabled"])
                    if not (15 <= float(c["threshold"]) <= 45 and 0 <= float(c["hysteresis"]) <= 5
                            and 16 <= int(c["target"]) <= 30):
                        return self.error(422, "invalid_config", "threshold 15-45, hysteresis 0-5, target 16-30")
                    c["threshold"], c["hysteresis"], c["target"] = float(c["threshold"]), float(c["hysteresis"]), int(c["target"])
                    dev.auto = c
                    dev.auto_state = "no_data" if c["enabled"] else "disabled"
                    dev.auto_last_fire = -1e9
                    dev.log("api", f"auto mode {'on' if c['enabled'] else 'off'}, >{c['threshold']:.1f}C -> {c['target']}C")
                    return self.reply(200, dev.auto_json())
                if path == "/api/v1/schedules":
                    lst, err = validate_schedules(b)
                    if err:
                        return self.error(400 if err.startswith("Body") else 422, "invalid_schedule", err)
                    dev.schedules = lst
                    dev.log("api", f"schedules updated ({len(lst)})")
                    return self.reply(200, dev.schedules)
                err = validate_codes(b)
                if err:
                    return self.error(422, "invalid_codes", err)
                dev.codes = b
                dev.log("api", f"IR code set replaced ({len(b)} codes)")
                return self.reply(200, {"codes": sorted(dev.codes)})

    return Handler


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--host", default="0.0.0.0")
    ap.add_argument("--port", type=int, default=8080)
    ap.add_argument("--key", default="simulator1", help="API key (default: simulator1)")
    ap.add_argument("--temp", type=float, default=29.0, help="starting room temperature in C (default 29)")
    ap.add_argument("--codes", type=Path, default=CODES_FILE, help="irCodes.json to load")
    args = ap.parse_args()

    dev = Device(args.key, args.temp, json.loads(args.codes.read_text()))

    def ticker():
        while True:
            time.sleep(1)
            dev.tick()

    threading.Thread(target=ticker, daemon=True).start()
    srv = ThreadingHTTPServer((args.host, args.port), make_handler(dev))
    print(f"Smart AC simulator on http://{args.host}:{args.port}/api/v1  (API key: {args.key}, {len(dev.codes)} IR codes)")
    try:
        srv.serve_forever()
    except KeyboardInterrupt:
        pass


if __name__ == "__main__":
    main()
