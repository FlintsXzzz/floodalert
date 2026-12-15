# ESP32 API contract (proposed)

> **Status: partially implemented.** The firmware serves `GET /api/status` and `GET /api/history`; the `sensors` block in the status document below requires a `FLOODALERT_MODE_4LEVEL` build, and the dashboard rejects status payloads without it (`ContractError`). Against the default single-threshold build, Live mode shows a readable contract error instead of guessing. `GET /api/levels` is not implemented.

The dashboard calls the device over plain HTTP on the local network. The polling interval is 2 s, each request has a 3 s timeout, and failures back off up to 15 s. Polling pauses while the tab is hidden.

## `GET /api/status`

```json
{
  "device_id": "FLOODALERT-01",
  "online": true,
  "water_level": 2,
  "status": "SIAGA",
  "sensors": { "level_1": true, "level_2": true, "level_3": false, "level_4": false },
  "timestamp": "2026-12-04T08:40:19Z",
  "wifi": { "mode": "sta", "ssid": "LAB-FISIKA", "rssi": -63 },
  "uptime_s": 273600,
  "firmware": "0.3.0",
  "ip": "192.168.1.42"
}
```

| Field | Type | Required | Rule |
| --- | --- | --- | --- |
| `sensors.level_1..4` | boolean | **yes** | `true` = electrode wet. Electrode 1 = GPIO32 (longest trace) … 4 = GPIO35. |
| `water_level` | integer 0–4 | **yes** | Highest wet electrode. 0 = NORMAL … 4 = BAHAYA. |
| `status` | string | no | Display label; the dashboard uses its own labels for the level. |
| `device_id` | string ≤ 64 | no | Defaults to `FLOODALERT`. |
| `online` | boolean | no | Informational; reachability is judged by the dashboard. |
| `timestamp` | ISO 8601 UTC | no | Used only if within 10 min of receipt time (devices without NTP send bad times). Firmware 4-level saat ini mengirim detik uptime sebagai string; parser mengabaikannya karena di luar jendela 10 menit. |
| `sensor_raw`, `sensor_v`, `sensor_on`, `sensor_off` | number | no | Kunci kontrak dasar; pada build 4-level bukan pengukuran aktif (ADC tidak dipakai) dan nilainya 0/contoh. |
| `wifi.mode` | `"sta"` \| `"ap"` | no | |
| `wifi.ssid` | string | no | |
| `wifi.rssi` | number (dBm) | no | |
| `uptime_s` | number | no | |
| `firmware` | string | no | |
| `ip` | string | no | |

**Validation in the dashboard** (`src/data/http/parseStatus.ts`):

- If `sensors` is missing, the dashboard shows the error *"missing sensors; this firmware may still use the single-sensor API"*.
- The dashboard shows `max(water_level, level derived from sensors)`. If the two disagree, it flags the reading and shows a warning on the Device page.
- A dry electrode under a wet one is flagged as a suspected fault and raises one alert.
- `water_level` is hysteretic in the firmware: while water recedes, the reported level can stay 1–2 samples above the electrode-derived level. The "Device reported level X, electrodes indicate Y" warning for that case is intentional and conservative; the dashboard still shows the highest level.

## `GET /api/levels?since=<unix seconds>` (optional)

This endpoint returns level changes since the given time, oldest first. If it is missing or fails, the dashboard records history only while the page is open.

```json
[ { "t": 1764830400, "level": 0 }, { "t": 1764832260, "level": 1 } ]
```

Implementation hint: keep a ring buffer of about 200 `{t, level}` entries in RAM and add one only when the level changes.

## Firmware work needed

1. Read L1–L4 as digital inputs from the configured profile (`firmware/FLOODALERT/pin_profile.h`): default GPIO32/33/34/35, MiniKit GPIO25/18/27/32. Pins without internal pulls need external pull resistors. Debounce each input (for example, 3 equal reads 50 ms apart).
2. Compute `water_level` as the highest wet electrode. The current `logic4.h` implements the 5-state model: electrode 1 alone maps to WASPADA (water level 1).
3. Serve `/api/status` with `Content-Type: application/json` and `Cache-Control: no-store`.
4. Add `Access-Control-Allow-Origin` for the dashboard's origin if the dashboard is not served from the ESP32 itself. Serving the built `dist/` from the device's flash (LittleFS) avoids CORS entirely.
5. Optionally, sync time with NTP so `timestamp` is meaningful.

## Security notes

- The device API is read-only. Do not add write endpoints without authentication.
- Keep the device on a trusted network. The API exposes the SSID and IP.
- A page served over HTTPS cannot poll a plain-HTTP device (mixed content). Serve the dashboard over HTTP on the same LAN, or from the device.
