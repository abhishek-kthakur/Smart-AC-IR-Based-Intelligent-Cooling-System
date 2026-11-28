#!/usr/bin/env python3
"""Smart AC IR code toolkit.

  convert  Turn Uno capture output ("Function: ... RawData[] = {...}") into irCodes.json
  validate Check irCodes.json with the same rules as the firmware
  decode   Show each code as bits / bytes (pulse-distance decoding)
  diff     Show which bits differ between two codes
  header   Generate firmware/SmartAC/default_ir_codes.h (codes built into the firmware)
  upload   Send irCodes.json to a device (PUT /api/v1/ir/codes)

Only the Python standard library is used.
"""
from __future__ import annotations

import argparse
import json
import re
import sys
import urllib.error
import urllib.request
from pathlib import Path

NAME_RE = re.compile(r"^[a-z0-9_]{1,32}$")
MAX_TIMINGS = 1024
MIN_US, MAX_US = 50, 60000
MAX_CODES = 64

# Capture labels used so far -> firmware code names
DEFAULT_NAME_MAP = {
    "AC ON": "poweron",
    "AC OFF": "poweroff",
    "AC SWING ON": "swing_on",
    "AC SWING OFF": "swing_off",
    "AC AUTO MODE": "mode_auto",
    "AC COOL MODE": "mode_cool",
    "AC DRY MODE(FAN SPEED I(DEFAULT))": "mode_dry",
    "AC FAN MODE(FAN SPEED I)": "fan_low",
    "AC FAN MODE(FAN SPEED II)": "fan_mid",
    "AC FAN MODE(FAN SPEED III)": "fan_high",
}

_TEMP_RE = re.compile(r"(?:TEMP|TEMPERATURE)\D*(\d{2})", re.I)


def slugify(label: str) -> str:
    """'AC TEMP 24' -> 'temp_24', 'Turbo On' -> 'turbo_on'."""
    if label in DEFAULT_NAME_MAP:
        return DEFAULT_NAME_MAP[label]
    m = _TEMP_RE.search(label)
    if m:
        return f"temp_{m.group(1)}"
    s = re.sub(r"^AC\s+", "", label.strip(), flags=re.I).lower()
    s = re.sub(r"[^a-z0-9]+", "_", s).strip("_")
    return s[:32] or "code"


def parse_capture(text: str) -> dict[str, list[int]]:
    """Parse capture text. Each block: 'Function: <label>' ... 'RawData[] = { n, n, ... };'"""
    codes: dict[str, list[int]] = {}
    pattern = re.compile(r"Function:\s*(?P<label>.+?)\s*\n.*?RawData\[\]\s*=\s*\{(?P<body>.*?)\}", re.S)
    for m in pattern.finditer(text):
        name = slugify(m.group("label"))
        values = [int(x) for x in re.findall(r"\d+", m.group("body"))]
        if name in codes:
            raise ValueError(f"duplicate code name '{name}' (from label '{m.group('label')}')")
        codes[name] = values
    return codes


def validate(codes: dict[str, list[int]]) -> list[str]:
    errors: list[str] = []
    if len(codes) > MAX_CODES:
        errors.append(f"too many codes ({len(codes)} > {MAX_CODES})")
    for name, t in codes.items():
        if not NAME_RE.match(name):
            errors.append(f"{name}: bad name (use a-z, 0-9, _; max 32)")
        if not t:
            errors.append(f"{name}: empty")
            continue
        if len(t) > MAX_TIMINGS:
            errors.append(f"{name}: too many timings ({len(t)})")
        if len(t) % 2 == 0:
            errors.append(f"{name}: even length {len(t)} - capture must start and end with a mark")
        bad = [x for x in t if not (MIN_US <= x <= MAX_US)]
        if bad:
            errors.append(f"{name}: timing(s) out of range {MIN_US}-{MAX_US} us: {bad[:5]}")
    return errors


def decode_bits(timings: list[int], threshold_us: int = 1500) -> str:
    """Pulse-distance decoding: every space after a mark is one bit (long space = 1)."""
    return "".join("1" if timings[i] > threshold_us else "0" for i in range(1, len(timings), 2))


def bits_to_bytes_lsb(bits: str) -> list[int]:
    out = []
    for i in range(0, len(bits) - len(bits) % 8, 8):
        chunk = bits[i : i + 8]
        out.append(int(chunk[::-1], 2))  # LSB first, as most AC protocols send
    return out


def dump_json(codes: dict[str, list[int]]) -> str:
    """Pretty JSON with 10 timings per line (matches the repo style)."""
    lines = ["{"]
    items = list(codes.items())
    for idx, (name, t) in enumerate(items):
        rows = [", ".join(str(v) for v in t[j : j + 10]) for j in range(0, len(t), 10)]
        body = ",\n    ".join(rows)
        lines.append(f'  "{name}": [\n    {body}\n  ]' + ("," if idx < len(items) - 1 else ""))
    lines.append("}")
    return "\n".join(lines) + "\n"


def load_codes(path: str) -> dict[str, list[int]]:
    data = json.loads(Path(path).read_text())
    if not isinstance(data, dict):
        raise ValueError("irCodes.json must be an object")
    return data


# ---------------------------------------------------------------- commands
def cmd_convert(a: argparse.Namespace) -> int:
    codes = parse_capture(Path(a.capture).read_text())
    if a.merge and Path(a.output).exists():
        merged = load_codes(a.output)
        merged.update(codes)
        codes = merged
    if a.alias_fan_mode and "fan_low" in codes and "mode_fan" not in codes:
        codes["mode_fan"] = codes["fan_low"]
    errs = validate(codes)
    for e in errs:
        print("ERROR:", e, file=sys.stderr)
    if errs:
        return 1
    Path(a.output).write_text(dump_json(codes))
    print(f"Wrote {len(codes)} codes to {a.output}: {', '.join(codes)}")
    return 0


def cmd_validate(a: argparse.Namespace) -> int:
    codes = load_codes(a.file)
    errs = validate(codes)
    for e in errs:
        print("ERROR:", e)
    if not errs:
        print(f"OK - {len(codes)} codes")
    return 1 if errs else 0


def cmd_decode(a: argparse.Namespace) -> int:
    codes = load_codes(a.file)
    width = max(len(n) for n in codes)
    for name, t in codes.items():
        bits = decode_bits(t)
        hexs = " ".join(f"{b:02X}" for b in bits_to_bytes_lsb(bits))
        print(f"{name:<{width}}  {len(bits)} bits  {hexs}")
    return 0


def cmd_diff(a: argparse.Namespace) -> int:
    codes = load_codes(a.file)
    b1, b2 = decode_bits(codes[a.a]), decode_bits(codes[a.b])
    marker = "".join("^" if x != y else " " for x, y in zip(b1, b2))
    print(f"{a.a:>12}: {b1}\n{a.b:>12}: {b2}\n{'':>12}  {marker}")
    print("differing bit positions:", [i for i, c in enumerate(marker) if c == "^"])
    return 0


def make_header(codes: dict[str, list[int]]) -> str:
    """C++ header embedding the codes as compact JSON in flash."""
    compact = json.dumps(codes, separators=(",", ":"))
    if ")json\"" in compact:  # cannot happen with valid codes, but be safe
        raise ValueError("unexpected delimiter in JSON")
    return (
        "// GENERATED by tools/ir_tools.py header - do not edit by hand.\n"
        "// Source: firmware/SmartAC/data/irCodes.json\n"
        "// Regenerate: python tools/ir_tools.py header firmware/SmartAC/data/irCodes.json\n"
        "#pragma once\n\n"
        f"// {len(codes)} codes: {', '.join(codes)}\n"
        f'static const char kDefaultIrCodesJson[] = R"json({compact})json";\n'
    )


def cmd_header(a: argparse.Namespace) -> int:
    codes = load_codes(a.file)
    errs = validate(codes)
    for e in errs:
        print("ERROR:", e, file=sys.stderr)
    if errs:
        return 1
    Path(a.output).write_text(make_header(codes))
    print(f"Wrote {a.output} ({len(codes)} codes)")
    return 0


def cmd_upload(a: argparse.Namespace) -> int:
    body = Path(a.file).read_bytes()
    errs = validate(json.loads(body))
    if errs:
        for e in errs:
            print("ERROR:", e, file=sys.stderr)
        return 1
    host = a.host if a.host.startswith("http") else f"http://{a.host}"
    req = urllib.request.Request(
        f"{host.rstrip('/')}/api/v1/ir/codes",
        data=body,
        method="PUT",
        headers={"Content-Type": "application/json", "X-API-Key": a.key},
    )
    try:
        with urllib.request.urlopen(req, timeout=10) as r:
            print(r.status, r.read().decode())
            return 0
    except urllib.error.HTTPError as e:
        print(e.code, e.read().decode(), file=sys.stderr)
    except urllib.error.URLError as e:
        print("Could not reach device:", e.reason, file=sys.stderr)
    return 1


def main(argv: list[str] | None = None) -> int:
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = p.add_subparsers(dest="cmd", required=True)

    c = sub.add_parser("convert", help="capture text -> irCodes.json")
    c.add_argument("capture")
    c.add_argument("-o", "--output", default="irCodes.json")
    c.add_argument("--merge", action="store_true", help="add to an existing output file")
    c.add_argument("--no-fan-alias", dest="alias_fan_mode", action="store_false",
                   help="don't create mode_fan as a copy of fan_low")
    c.set_defaults(func=cmd_convert)

    v = sub.add_parser("validate")
    v.add_argument("file")
    v.set_defaults(func=cmd_validate)

    d = sub.add_parser("decode")
    d.add_argument("file")
    d.set_defaults(func=cmd_decode)

    df = sub.add_parser("diff")
    df.add_argument("file")
    df.add_argument("a")
    df.add_argument("b")
    df.set_defaults(func=cmd_diff)

    h = sub.add_parser("header", help="irCodes.json -> default_ir_codes.h")
    h.add_argument("file")
    h.add_argument("-o", "--output", default=str(Path(__file__).resolve().parent.parent / "firmware" / "SmartAC" / "default_ir_codes.h"))
    h.set_defaults(func=cmd_header)

    u = sub.add_parser("upload")
    u.add_argument("file")
    u.add_argument("--host", required=True, help="device IP or hostname")
    u.add_argument("--key", required=True, help="device API key")
    u.set_defaults(func=cmd_upload)

    a = p.parse_args(argv)
    return a.func(a)


if __name__ == "__main__":
    sys.exit(main())
