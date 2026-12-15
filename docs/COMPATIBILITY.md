# Firmware ↔ dashboard compatibility

What the React dashboard (`dashboard/`) actually gets from the ESP32 firmware
(`firmware/FLOODALERT/`), per build flag. The firmware is the deployed contract;
the dashboard adapts to it, not the other way round.

## Deploy rule

**Live level monitoring requires a `FLOODALERT_MODE_4LEVEL` build.** Without
that flag `/api/status` has no `sensors` block, and `parseStatus` rejects the
payload with a `ContractError` instead of guessing a level. The default
single-threshold build is still useful for its own web UI (`/`), CSV export and
history, but the dashboard shows a contract error in live mode.

## Build flag × dashboard behavior

| Firmware build | `/api/status` shape | Dashboard live view | Dashboard history |
| --- | --- | --- | --- |
| default (no `FLOODALERT_MODE_4LEVEL`) | base keys only: `sensor_raw`, `sensor_v`, `wet`, `alarm`, `sensor_fault`, `led`, `buzzer`, `sensor_on/off`, `lcd`, `lcd_addr`, `uptime_s`, `mode`, `delay_s`, `boot_phase`, `i2c_devices`, `wifi_state`, `ota_enabled`, `mqtt_enabled`, `hist_len` | `ContractError` → error state ("missing sensors") | `[{t: uptime s, raw, v, wet, level}]` → `level` used (single-threshold build: `wet ? 1 : 0`) |
| `-DFLOODALERT_MODE_4LEVEL` | adds `device_id`, `online`, `water_level`, `sensors.level_1..4`, `status`, `timestamp`, `wifi{mode,ssid,rssi}`, `firmware`, `ip` | accepted; level = max(`water_level`, electrodes) | same history rows; `level` = electrode scale 0..4 at sample time (same `water_level` derivation) |

Notes:

- `timestamp` from the firmware is the uptime in seconds as a string (no NTP).
  `parseStatus` ignores it when it is more than 10 minutes from receipt time and
  uses the local receipt time instead.
- `led_red`/`led_green` aliases appear only in the MQTT payload (`mqttExtras`);
  the HTTP status document always uses `led`.
- `/api/status` is always HTTP 200 in both builds; a different shape is still a
  contract error in the dashboard.

## Endpoint map

| Dashboard request | Firmware route | Response |
| --- | --- | --- |
| `GET {base}/api/status` | `/api/status` | JSON status document, always 200 |
| `GET {base}/api/history` | `/api/history` | JSON array `[{"t":<uptime s>,"raw":<adc>,"v":<volt>,"wet":<bool>,"level":<0..4>}]`, always 200, streamed |
| — (not called by the dashboard) | `/api/export` | CSV `t,raw,v,wet` |
| — | `/chart` | firmware's own chart page |
| — | `/` | firmware's own dashboard / token enrolment |

There is **no `/api/levels` route**. The dashboard used to request
`/api/levels?since=…`; it now requests `/api/history`. The firmware ignores a
`since` query, so the dashboard filters the returned rows client-side.

## History limitations

`/api/history` is a raw-sample ring (60 samples, 1 s apart), not a level log:

- `t` is `millis()/1000` (uptime), not epoch seconds. The dashboard anchors the
  newest row to the fetch time and keeps the 1 s spacing.
- Rows carry `level` (0..4 at sample time, the same electrode scale as the live
  `water_level`) alongside `raw`, `v` and `wet`. The dashboard uses `level` and
  only falls back to `wet` (a L1 lower bound) when the field is absent, so
  history no longer under-reports L2–L4 on level-aware firmware. **Requires a
  level-aware firmware build**; older firmware keeps serving rows without
  `level` and remains fully compatible.
- The default single-threshold build has no electrode scale, so its `level` is
  `wet ? 1 : 0` (the same lower bound as before).
- A row with a larger uptime than the newest row (ring spanning a reboot) is
  dropped.

The proposed `{t: epoch seconds, level}` shape from
[`dashboard/docs/API-CONTRACT.md`](../dashboard/docs/API-CONTRACT.md) is still
accepted by the parser if a future firmware serves it.
