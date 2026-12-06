# Reference image analysis

The seven reference images are photos of the physical build, not UI references. I used them to set product constraints (what the device can and cannot report), not to set visual style.

## What the photos show

| Component | Observation | Design consequence |
| --- | --- | --- |
| Level probe | A strip with 5 traces. A brown common trace runs the full length. Four sense traces of decreasing length are wired green (longest), yellow, orange and red (shortest). | Green = electrode 1 = Level 1; red = electrode 4 = Level 4. The Sensors page shows each wire colour so it can be checked against the board. |
| Sensing | Bare conductive traces. Each is wet or dry. | Levels are **discrete** (0–4). No centimetre heights anywhere. The gauge fills in quarter steps and says so. |
| Controller | ESP32 dev board, USB-powered. | Wi-Fi is on-chip; there is no battery, so a power loss looks the same as a network loss from the dashboard. |
| Display | 20×4 character LCD with a PCF8574T I²C backpack. A0–A2 are not bridged, so the default address is most likely 0x27. | The overview has a 20×4 preview panel. It is labelled as drawn by the dashboard, not read from the device. |
| LCD content | One photo shows `SENSOR FAULT` on the display. | The UI gives sensor faults their own state and alert. This photo may simply mean no probe was wired to GPIO34 when it was taken. It does not prove a firmware bug. |
| Indicators | Four LEDs in **white, yellow, green, red**, plus a buzzer. | **Conflict:** green sits at level 3 on the board, but green means "safe" in the dashboard. Recommendation: reorder the LEDs as green, yellow, orange or amber, red, or use the white LED for "power / normal". The dashboard keeps the green = safe convention. |

## Constraints adopted

1. Five states: NORMAL (0), WASPADA (1), SIAGA (2), SIAGA TINGGI (3) and BAHAYA (4). These follow the brief.
2. The level is the **highest wet electrode** (safety-first). A dry electrode below a wet one is shown as a suspected fault and does not lower the level.
3. Nothing in the UI claims the sensors are electrically validated. GPIO34 and GPIO35 are input-only with no internal pull-ups, so their resistor values still need confirming on the board.
4. All device fields in demo mode carry a **DEMO DATA** badge. These are SSID, RSSI, IP, uptime and firmware.

## Repository mismatch to resolve

The upstream branch adds `firmware/FLOODALERT/logic4.h` with **four** states (`FA_NORMAL=0 … FA_BAHAYA=3`). In that file, `faHighestActiveLevel` treats "only electrode 1 wet" the same as "all dry". The brief and this dashboard use **five** states, with electrode 1 wet meaning WASPADA. Pick one model before you implement the firmware API. The dashboard parser cross-checks `water_level` against the electrode booleans and shows the higher of the two, so a 4-state firmware would show up as a reading disagreement instead of silently under-reporting.
