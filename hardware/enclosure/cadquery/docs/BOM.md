# Bill of materials (Rev B)

Existing electronics are re-used as they are. Only the enclosure, sensor housing and hardware are new.

## Printed parts (PETG or ASA; files in `exports/stl/`)

| Ref | Part | File | Qty | Colour |
|---|---|---|---|---|
| FA-100 | Front cover | `cover.stl` | 1 | Matte charcoal |
| FA-101 | Label inlay | `cover_inlay_labels_white.stl` | 1 | White (or paint-fill the engraving) |
| FA-102 | LCD accent ring inlay | `cover_inlay_accent_cyan.stl` | 1 | Cyan (or paint-fill) |
| FA-110/111 | Indicator-board clamp bars (top / bottom) | `ib_clamp_top.stl`, `ib_clamp_bottom.stl` | 1 + 1 | Charcoal |
| FA-200 | Rear base | `base.stl` | 1 | Matte charcoal |
| FA-310 | Sensor head | `sensor_head.stl` | 1 | Charcoal |
| FA-320 | Sensor guard | `sensor_guard.stl` | 1 | Charcoal |
| FA-331 | Rail spacers | `sensor_rail_spacers.stl` | 2 | Any |

## Bought-in parts

| Item | Spec | Qty | Used for |
|---|---|---|---|
| Socket-head cap screw | M3 × 35, stainless A2 | 4 | Cover → base |
| Heat-set insert | M3, ø4.2 hole, ~5.7 mm long | 4 | Base corner bosses |
| Self-tapping screw (plastic) | M2.5 × 6 pan head | 8 | LCD (4) and ESP32 (4) on stand-offs |
| Self-tapping screw (plastic) | M3 × 8 pan head | 4 | Clamp bars |
| Cable gland | PG7 nylon, clamps ø3–6.5, with lock-nut | 1 | Sensor cable entry |
| Clear lens (optional) | PC or acrylic, 1.5 mm, 86 × 35 mm | 1 | LCD window splash shield |
| Gasket cord (optional) | EPDM/silicone ø1.5 mm, ~0.5 m | 1 | Parting line |
| Sensor cable | 5-core, OD ≈ 5 mm, length to suit | 1 | Sensor → box |
| Potting compound | 2-part epoxy or neutral-cure silicone, ~15 ml | 1 | Sensor head |
| Mounting rail | 60 × 220 × 3 mm aluminium or stainless (laser cut, `sensor_rail.step`) | 1 | Sensor height adjustment |
| M4 thumbscrews + washers + nuts | M4 × 12 | 2 | Sensor head → rail |
| Wall anchors + screws | ø5 plug, ø4 pan-head screw | 4 + 2 | Box keyholes / anti-lift (4); rail (2) |
| USB-C cable + 5 V adapter | Existing | 1 | Power |

## Existing electronics (not purchased)

ESP32 DevKit V1 (30-pin, USB-C) · 20×4 LCD + PCF8574T backpack · hand-etched indicator board (4 LEDs, buzzer, 4 transistors, 4 resistors) · hand-etched 4-level sensor PCB · Dupont jumpers.
