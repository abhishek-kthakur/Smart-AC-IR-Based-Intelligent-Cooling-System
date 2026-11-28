# REST API v1

Base URL: `http://<device-ip-or-hostname>/api/v1`. All bodies are JSON. The machine-readable spec is in [openapi.yaml](openapi.yaml).

**Authentication:** every endpoint except `GET /health` needs the header `X-API-Key: <key>`. The key is printed on the serial monitor at boot and can be changed in the Wi-Fi setup portal.

**Errors** always look like this:
```json
{ "error": { "code": "unknown_code", "message": "IR code 'temp_24' is not stored on the device" } }
```

| Status | `code` | When |
|---|---|---|
| 400 | `bad_request`, `bad_json` | missing body or invalid JSON |
| 401 | `unauthorized` | missing or wrong API key |
| 404 | `not_found`, `unknown_code` | no such endpoint or IR code |
| 422 | `invalid_codes`, `invalid_config`, `invalid_schedule` | validation failed (nothing was changed) |
| 500 | `storage_error` | flash write failed |

## Endpoints

### `GET /health` (no auth)
```json
{ "status": "ok", "version": "2.0.0", "uptimeS": 1234 }
```

### `GET /status`
```json
{
  "device":  { "hostname": "smartac-a1b2c3", "version": "2.0.0", "ip": "192.168.1.50", "rssi": -58, "uptimeS": 1234, "freeHeap": 180000 },
  "sensor":  { "temperatureC": 29.0, "humidityPct": 61.0, "healthy": true },
  "time":    { "valid": true, "local": "2026-11-28T23:30:00+05:30", "rtc": true, "ntpSynced": true },
  "auto":    { "enabled": true, "threshold": 28, "hysteresis": 1, "target": 22, "state": "cooling", "targetCodeAvailable": false },
  "ir":      { "lastCommand": "poweron", "codes": ["fan_high", "poweroff", "poweron", "..."] },
  "schedules": 2
}
```
`temperatureC` and `humidityPct` are `null` when there has been no good reading for 30 s.

### `POST /ir/send`
Request `{ "code": "poweron" }` → `200 { "ok": true, "code": "poweron" }`, or `404 unknown_code`.

### `GET /ir/codes` · `GET /ir/codes/raw` · `PUT /ir/codes`
- `GET /ir/codes` → `{ "codes": ["poweron", ...] }`
- `GET /ir/codes/raw` → the full `irCodes.json` (for backup)
- `PUT /ir/codes` with a full `irCodes.json` object **replaces all codes**. It is validated first (names `[a-z0-9_]{1,32}`, odd number of timings, 50–60000 µs, at most 64 codes) and written atomically.

```bash
python tools/ir_tools.py upload firmware/SmartAC/data/irCodes.json --host 192.168.1.50 --key YOURKEY
```

### `GET /auto` · `PUT /auto`
`PUT` is a partial update. Any of these fields can be sent:
```json
{ "enabled": true, "threshold": 28, "hysteresis": 1, "target": 22 }
```
Limits: threshold 15–45 °C, hysteresis 0–5 °C, target 16–30 °C. The response is the full auto object, as in `/status`.

### `GET /schedules` · `PUT /schedules`
`PUT` replaces the whole list (at most 16):
```json
[
  { "id": "morning", "action": "on",  "hour": 7,  "minute": 0,  "days": [1,2,3,4,5], "temperature": 24, "enabled": true },
  { "id": "night",   "action": "off", "hour": 23, "minute": 30, "days": [0,1,2,3,4,5,6], "temperature": 0, "enabled": true }
]
```
`days`: 0 = Sunday … 6 = Saturday. `temperature`: 0 = don't change, otherwise 16–30, and only for `on`. Each timer fires at most once in its minute, using the device's local time (IST by default).

### `GET /events`
The last 32 events, oldest first:
```json
[ { "uptimeS": 12, "epoch": 1795000000, "source": "schedule", "message": "morning: AC on" } ]
```
`source` is one of `system`, `api`, `auto`, `schedule`.

### `POST /system/reboot`
→ `202 { "ok": true }`. The device restarts about 0.5 s later.

## curl cheat sheet
```bash
H="X-API-Key: YOURKEY"; D=http://192.168.1.50/api/v1
curl $D/health
curl -H "$H" $D/status
curl -H "$H" -X POST -d '{"code":"poweron"}' $D/ir/send
curl -H "$H" -X PUT  -d '{"enabled":true,"threshold":28,"target":22}' $D/auto
curl -H "$H" $D/events
```
