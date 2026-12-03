"""API contract tests against the device simulator  —  run:  python -m unittest discover tools

The simulator mirrors the firmware's REST API v1, so these tests pin down the
contract the mobile app relies on (paths, auth, error format, validation)
and the firmware's decision rules (cooling fallback, schedule plans).
"""
import json
import time
import unittest
import urllib.error
import urllib.request

import device_simulator as sim

KEY = "testkey123"
CODES = {"poweron": [950, 600, 950], "poweroff": [950, 600, 950], "mode_cool": [950, 600, 950]}


class SharedRulesTests(unittest.TestCase):
    def test_posix_tz(self):
        for ok in ("IST-5:30", "UTC0", "CET-1CEST,M3.5.0,M10.5.0/3", "<+0545>-5:45"):
            self.assertTrue(sim.is_valid_posix_tz(ok), ok)
        for bad in ("", "IST", "Asia/Kolkata", "IST-5:30; rm", "A" * 60 + "0", 5):
            self.assertFalse(sim.is_valid_posix_tz(bad), bad)

    def test_posix_offset(self):
        self.assertEqual(sim.posix_utc_offset("IST-5:30").total_seconds(), 5.5 * 3600)
        self.assertEqual(sim.posix_utc_offset("EST5EDT").total_seconds(), -5 * 3600)
        self.assertEqual(sim.posix_utc_offset("UTC0").total_seconds(), 0)

    def test_cooling_fallback(self):
        self.assertEqual(sim.choose_cooling_code(22, {"temp_22", "mode_cool", "poweron"}), "temp_22")
        self.assertEqual(sim.choose_cooling_code(22, {"mode_cool", "poweron"}), "mode_cool")
        self.assertEqual(sim.choose_cooling_code(22, {"poweron"}), "poweron")
        self.assertEqual(sim.choose_cooling_code(22, set()), "")

    def test_schedule_plan_on_with_temperature(self):
        s = {"id": "am", "action": "on", "temperature": 24}
        steps, problem = sim.plan_schedule(s, {"poweron", "temp_24"})
        self.assertEqual(problem, "")
        self.assertEqual([x["code"] for x in steps], ["poweron", "temp_24"])
        self.assertEqual(steps[1]["delay"], sim.POWER_ON_SETTLE_S)
        steps, _ = sim.plan_schedule(s, {"poweron"})
        self.assertEqual([x["code"] for x in steps], ["poweron"])

    def test_schedule_validation(self):
        ok = {"id": "a", "action": "on", "hour": 7, "minute": 0, "days": [1], "temperature": 0}
        self.assertEqual(sim.validate_schedules([ok])[1], "")
        self.assertIn("id is used", sim.validate_schedules([ok, dict(ok)])[1])
        self.assertIn("hour", sim.validate_schedules([dict(ok, hour=24)])[1])
        self.assertIn("days", sim.validate_schedules([dict(ok, days=[7])])[1])
        self.assertIn("at least one day", sim.validate_schedules([dict(ok, days=[])])[1])
        self.assertIn("temperature", sim.validate_schedules([dict(ok, temperature=31)])[1])
        self.assertIn("hour", sim.validate_schedules([dict(ok, hour="7")])[1])


class ApiContractTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.dev = sim.Device(KEY, 29.0, dict(CODES))
        cls.srv = sim.start(cls.dev, "127.0.0.1", 0, quiet=True)
        cls.base = f"http://127.0.0.1:{cls.srv.server_address[1]}/api/v1"

    @classmethod
    def tearDownClass(cls):
        cls.srv.stop_ticker.set()
        cls.srv.shutdown()
        cls.srv.server_close()

    def call(self, method, path, body=None, key=KEY):
        headers = {"Content-Type": "application/json"}
        if key:
            headers["X-API-Key"] = key
        data = None if body is None else json.dumps(body).encode()
        req = urllib.request.Request(self.base + path, data=data, method=method, headers=headers)
        try:
            with urllib.request.urlopen(req, timeout=5) as r:
                return r.status, json.loads(r.read() or b"null")
        except urllib.error.HTTPError as e:
            return e.code, json.loads(e.read() or b"null")

    def assertError(self, result, status, code):
        self.assertEqual(result[0], status, result)
        self.assertEqual(result[1]["error"]["code"], code)

    def test_health_needs_no_key(self):
        status, body = self.call("GET", "/health", key=None)
        self.assertEqual(status, 200)
        self.assertEqual(body["status"], "ok")

    def test_auth_and_unknown_paths(self):
        self.assertError(self.call("GET", "/status", key="wrongkey1"), 401, "unauthorized")
        self.assertError(self.call("GET", "/nope", key=None), 404, "not_found")

    def test_status_shape(self):
        status, s = self.call("GET", "/status")
        self.assertEqual(status, 200)
        for section in ("device", "network", "sensor", "time", "auto", "ir"):
            self.assertIn(section, s)
        self.assertIn("timezone", s["time"])
        self.assertIn("resetReason", s["device"])
        self.assertEqual(s["auto"]["effectiveCode"], "mode_cool")  # no temp_22 -> mode_cool
        self.assertFalse(s["auto"]["targetCodeAvailable"])

    def test_send_ir(self):
        self.assertEqual(self.call("POST", "/ir/send", {"code": "poweron"})[0], 200)
        self.assertError(self.call("POST", "/ir/send", {"code": "temp_99"}), 404, "unknown_code")
        self.assertError(self.call("POST", "/ir/send", {}), 400, "bad_request")

    def test_auto_partial_update_and_validation(self):
        status, a = self.call("PUT", "/auto", {"threshold": 30.5})
        self.assertEqual(status, 200)
        self.assertEqual(a["threshold"], 30.5)
        self.assertError(self.call("PUT", "/auto", {"target": 40}), 422, "invalid_config")
        self.assertError(self.call("PUT", "/auto", {"threshold": "hot"}), 422, "invalid_config")
        self.call("PUT", "/auto", {"threshold": 28})

    def test_schedules_roundtrip(self):
        lst = [{"id": "a1", "action": "off", "hour": 23, "minute": 30, "days": [0, 6], "temperature": 0, "enabled": True}]
        status, body = self.call("PUT", "/schedules", lst)
        self.assertEqual(status, 200)
        self.assertEqual(body[0]["days"], [0, 6])
        self.assertError(self.call("PUT", "/schedules", lst + lst), 422, "invalid_schedule")
        self.assertError(self.call("PUT", "/schedules", {"id": "x"}), 400, "bad_request")
        self.call("PUT", "/schedules", [])

    def test_settings_timezone_and_key_rotation(self):
        self.assertError(self.call("PUT", "/settings", {"timezone": "Asia/Kolkata"}), 422, "invalid_settings")
        status, body = self.call("PUT", "/settings", {"timezone": "UTC0"})
        self.assertEqual((status, body["timezone"]), (200, "UTC0"))
        self.assertEqual(self.call("PUT", "/settings", {"apiKey": "newkey9876"})[0], 200)
        self.assertEqual(self.call("GET", "/status")[0], 401)  # old key is dead
        self.assertEqual(self.call("PUT", "/settings", {"apiKey": KEY, "timezone": "IST-5:30"}, key="newkey9876")[0], 200)

    def test_rotate_key(self):
        status, body = self.call("POST", "/settings/rotate-key")
        self.assertEqual(status, 200)
        new = body["apiKey"]
        self.assertRegex(new, r"^[A-Za-z0-9]{16}$")
        self.assertEqual(self.call("GET", "/status")[0], 401)
        self.assertEqual(self.call("GET", "/status", key=new)[0], 200)
        self.assertEqual(self.call("PUT", "/settings", {"apiKey": KEY}, key=new)[0], 200)

    def test_schedule_fires_through_queue(self):
        dev = self.dev
        with dev.lock:
            # This minute and the next, so a minute rollover during the test can't break it.
            dev.schedules = []
            for i, when in enumerate((dev.local_now(), dev.local_now() + sim.timedelta(minutes=1))):
                dev.schedules.append({"id": f"now{i}", "action": "on", "hour": when.hour, "minute": when.minute,
                                      "days": [(when.weekday() + 1) % 7], "temperature": 0, "enabled": True})
            dev.last_minute = None
            dev.ac_on = False
        deadline = time.time() + 5
        while time.time() < deadline and not dev.ac_on:
            time.sleep(0.1)
        with dev.lock:
            dev.schedules = []
        self.assertTrue(dev.ac_on)
        self.assertTrue(any(e["message"].endswith(": AC on") for e in dev.events))


if __name__ == "__main__":
    unittest.main()
