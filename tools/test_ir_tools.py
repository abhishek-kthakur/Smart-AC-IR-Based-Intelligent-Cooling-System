"""Tests for ir_tools.py  —  run:  python -m unittest discover tools"""
import json
import unittest
from pathlib import Path

import ir_tools as t

HERE = Path(__file__).parent
CAPTURE = HERE / "captures" / "bluestar_2025-07-13.txt"
SKETCH = HERE.parent / "firmware" / "SmartAC"
FIRMWARE_CODES = SKETCH / "data" / "irCodes.json"
HEADER = SKETCH / "default_ir_codes.h"


class SlugifyTests(unittest.TestCase):
    def test_known_labels(self):
        self.assertEqual(t.slugify("AC ON"), "poweron")
        self.assertEqual(t.slugify("AC FAN MODE(FAN SPEED III)"), "fan_high")

    def test_temperature_labels(self):
        self.assertEqual(t.slugify("AC TEMP 24"), "temp_24")
        self.assertEqual(t.slugify("Cool temperature 18C"), "temp_18")

    def test_generic_label(self):
        self.assertEqual(t.slugify("AC Turbo On"), "turbo_on")


class ValidateTests(unittest.TestCase):
    def test_good(self):
        self.assertEqual(t.validate({"poweron": [950, 600, 950]}), [])

    def test_bad(self):
        errs = t.validate({"Bad Name": [950, 600], "x": [10, 600, 950]})
        self.assertTrue(any("bad name" in e for e in errs))
        self.assertTrue(any("even length" in e for e in errs))
        self.assertTrue(any("out of range" in e for e in errs))


class DecodeTests(unittest.TestCase):
    def test_bits_and_bytes(self):
        timings = [950, 600, 950, 2600, 950, 600, 950, 600, 950, 600, 950, 600, 950, 600, 950, 600, 950]
        bits = t.decode_bits(timings)
        self.assertEqual(bits, "01000000")
        self.assertEqual(t.bits_to_bytes_lsb(bits), [0x02])


class CaptureFileTests(unittest.TestCase):
    """The committed irCodes.json must match the committed capture file."""

    def test_capture_matches_firmware_codes(self):
        codes = t.parse_capture(CAPTURE.read_text())
        codes["mode_fan"] = codes["fan_low"]
        self.assertEqual(codes, json.loads(FIRMWARE_CODES.read_text()))

    def test_header_in_sync_with_json(self):
        """default_ir_codes.h must be regenerated whenever irCodes.json changes."""
        codes = json.loads(FIRMWARE_CODES.read_text())
        self.assertEqual(HEADER.read_text(), t.make_header(codes),
                         "run: python tools/ir_tools.py header firmware/SmartAC/data/irCodes.json")

    def test_all_frames_are_80_bits_with_header(self):
        for name, timings in json.loads(FIRMWARE_CODES.read_text()).items():
            frame = t.bits_to_bytes_lsb(t.decode_bits(timings))
            self.assertEqual(len(frame), 10, name)
            self.assertEqual(frame[0], 0xCC, name)


if __name__ == "__main__":
    unittest.main()
