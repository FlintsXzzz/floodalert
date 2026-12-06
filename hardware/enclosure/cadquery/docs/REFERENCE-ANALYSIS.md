# Reference analysis: confirmed vs assumed

This file separates what the reference photos and the hardware list confirm from what the model had to assume. Each assumption appears in `cad/params.py` with a tag:

- **[DS]** typical module datasheet or de-facto standard. Usually right, but clones vary.
- **[PH]** estimated from the photos. The photos have no ruler, so scale comes from parts of known size (5 mm LEDs, the LCD module).
- **[DES]** a design decision made for this enclosure.

## Confirmed (from the photos and the brief)

| Item | Evidence |
|---|---|
| ESP32 DevKit V1, 30-pin, **USB-C**, EN + BOOT buttons | Photo of the board |
| 20×4 character LCD with a PCF8574T I²C backpack (marked MH), A0–A2 open (address 0x27 likely) | Photo of the backpack |
| Hand-etched indicator / interface board ("BNB"): 4 × 5 mm LEDs, 1 × ~12 mm buzzer, 4 × TO-92 transistors, 4 resistors | Photos of the board |
| LEDs as fitted, left → right: **white, yellow, green, red** | Photos |
| 5-wire link to the sensor | Photos |
| Sensor: copper-clad strip, 4 level traces of different lengths + 1 common trace running full length | Photo of the sensor PCB |
| Wire colours: green = L1 (longest), yellow = L2, orange = L3, red = L4 (shortest), brown = COM | Photo of the sensor PCB |
| GPIO32 / 33 / 34 / 35 for L1–L4; I²C on SDA 21 / SCL 22 | Brief |
| Power from USB 5 V. **No 9 V battery, no INA219** | Brief |
| LCD showed "SENSOR FAULT / ADC: INVALID" in one photo | Photo (firmware state, not a hardware fact) |
| **Front panel layout of the team's DIY model:** LCD left; LEDs in a vertical column to its right, red at the top, white at the bottom; buzzer below the LEDs; indicator board mounted on the back of the panel turned 90°; USB cable enters from the top | DIY model photos (5 Dec). Rev B copies this layout, but brings the USB in from below (drip-safe) |
| Firmware on the DIY model shows `WATER ALERT / STATUS: AIR TINGGI / ADC:2821 V:2.18 / ALARM: ON` | DIY model photo: it still reads one ADC value, not 4 separate level inputs |

## Assumed (provisional values used in the model)

| Item | Value used | Tag | Why it matters |
|---|---|---|---|
| Indicator board outline | 65 × 33 mm | PH | Sets the clamp bars and the cover bosses |
| LED centres on the board | −16 / −4 / 8 / 20 mm along the board, 9 mm off its centre line; board turned 90° (IB_ROT) | PH | **LED windows in the cover must line up** |
| Buzzer position on the board | (−24, −2) mm from board centre | PH | Grille position |
| ESP32 PCB and hole pitch | 51.5 × 28.3 mm, holes 46.5 × 23.3 | DS | Stand-off positions; clones vary ±1 mm |
| USB-C plug overmould | 12.4 × 6.6 mm | DS | Floor slot is 14 × 8.5 mm. A bulkier cable may not fit |
| LCD bezel height above its PCB | 9.5 mm | DS | Least certain LCD value; sets the LCD stand-off length |
| Sensor PCB size | 25 × 105 mm | PH | No scale in the photo |
| Sensor trace tip positions (from the top edge) | L1 88.4, L2 69.2, L3 47.5, L4 31.3 mm | PH | **These set the four alarm heights** |
| Sensor cable OD | 5 mm | DS | PG7 gland clamps 3–6.5 mm |

## Not modelled as a fitted part

- **Rocker switch.** One photo shows a rocker switch, but the brief's hardware list does not include one. Following the "don't invent hardware" rule, the model has no switch cutout. If the switch is part of the build, add a cutout in the side wall of the base, below the ESP32 and away from the gland.

## Measure before printing (priority order)

1. **Sensor trace tips.** Measure each tip's distance from the board's bottom edge. These are the real alarm heights. Update `SENS_TRACE_END` and `SENS_PCB`.
2. **Indicator board.** Outline, LED centres and buzzer centre. Update `IB_PCB`, `LED_X`, `LED_Y` and `BUZ_XY`. The cover's LED windows and grille move with them.
3. **ESP32.** PCB size and hole pitch on your actual clone. Update `ESP_PCB` and `ESP_HOLES`.
4. **LCD.** Bezel height (PCB to glass) and hole pitch. Update `LCD_BEZEL` and `LCD_HOLES`.
5. **USB-C cable.** Plug overmould width and thickness. If it is larger than about 13 × 7.5 mm, enlarge `USB_SLOT`.
6. **Sensor cable.** Outer diameter (must be 3–6.5 mm for PG7).

Then re-run `build.py`, `validate.py` and `drawings.py`. Validation will flag any clash the new numbers cause.
