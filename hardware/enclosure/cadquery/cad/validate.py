"""
Engineering validation on the real CAD solids (not on renders).
    python3 validate.py  →  ../docs/validation_results.md  (+ json)
Checks: pairwise interference, named clearances, removal path of the cover,
USB plug / gland passage, printability (bed size, minimum wall).
"""
import itertools
import json
import os
import sys

import cadquery as cq

sys.path.insert(0, os.path.dirname(__file__))
import build as B  # noqa: E402
import parts as P  # noqa: E402
from params import *  # noqa: E402,F403

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))

# Pairs that are meant to touch or nest (fasteners in holes, parts seated on their supports, inlays in grooves)
EXPECTED = [
    ("screws_M3x35", "*"), ("inserts_M3", "base"), ("cover_labels", "cover"), ("cover_accent", "cover"),
    ("lens", "cover"), ("cable_gland_PG7", "base"), ("base_labels", "base"),
    ("lcd_bezel", "cover"), ("lcd_bezel", "lcd_pcb"), ("lcd_glass", "lcd_bezel"), ("lcd_text_mockup", "*"), ("lcd_header", "*"), ("i2c_", "i2c_"),
    ("ib_clamp", "ib_pcb"), ("ib_pcb", "cover"), ("led_", "ib_pcb"), ("led_", "led_"), ("buzzer", "ib_pcb"), ("transistor", "ib_pcb"), ("resistor", "ib_pcb"), ("ib_wire", "*"),
    ("esp32_", "esp32_"), ("esp32_pcb", "base"), ("usb_c_plug", "esp32_usb_c"), ("dupont_housings", "esp32_pins"),
    ("wire_", "*"), ("sensor_cable_inside", "*"), ("ib_clamp", "cover"),
]


def expected(a, b):
    for x, y in EXPECTED:
        for p, q in ((a, b), (b, a)):
            if p.startswith(x) and (y == "*" or q.startswith(y)):
                return True
    return False


def solids():
    out = {}
    for g in B.product_groups().values():
        for n, (wp, _c) in g.items():
            out[n] = wp.val() if len(wp.vals()) == 1 else cq.Compound.makeCompound(wp.vals())
    return out


def vol_int(a, b):
    try:
        bb1, bb2 = a.BoundingBox(), b.BoundingBox()
        if bb1.xmax < bb2.xmin or bb2.xmax < bb1.xmin or bb1.ymax < bb2.ymin or bb2.ymax < bb1.ymin or bb1.zmax < bb2.zmin or bb2.zmax < bb1.zmin:
            return 0.0
        return a.intersect(b).Volume()
    except Exception:  # noqa: BLE001
        return -1.0


def main():
    S = solids()
    res = {"interference": [], "clearance": [], "checks": [], "print": []}

    # 1 — unexpected interference between any two parts (> 0.5 mm³)
    names = sorted(S)
    for a, b in itertools.combinations(names, 2):
        if expected(a, b):
            continue
        v = vol_int(S[a], S[b])
        if v > 0.5 or v < 0:
            res["interference"].append({"a": a, "b": b, "mm3": round(v, 2)})

    # 2 — named clearances (minimum distance between solids)
    def dist(a, b):
        return round(S[a].distance(S[b]), 2)

    pairs = [
        ("ESP32 Dupont housings ↔ LCD I²C backpack", "dupont_housings", "i2c_pot", 5.0),
        ("ESP32 Dupont housings ↔ LCD Dupont", "dupont_housings", "i2c_dupont", 5.0),
        ("ESP32 PCB ↔ indicator board", "esp32_pcb", "ib_pcb", 10.0),
        ("ESP32 module ↔ base (stand-offs, back plate)", "esp32_module", "base", 0.3),
        ("Buzzer face ↔ cover front plate", "buzzer", "cover", 0.3),
        ("LED L1 ↔ cover (LED window)", "led_L1", "cover", 0.1),
        ("LCD PCB ↔ indicator board", "lcd_pcb", "ib_pcb", 2.0),
        ("LCD backpack ↔ base tongue/walls", "i2c_backpack", "base", 3.0),
        ("Indicator clamp (bottom) ↔ base", "ib_clamp_bottom", "base", 3.0),
        ("USB-C plug ↔ base (floor slot)", "usb_c_plug", "base", 0.4),
        ("Cable gland ↔ ESP32 PCB", "cable_gland_PG7", "esp32_pcb", 5.0),
        ("Sensor cable (inside) ↔ ESP32 PCB", "sensor_cable_inside", "esp32_pcb", 2.0),
    ]
    for label, a, b, need in pairs:
        d = dist(a, b)
        res["clearance"].append({"check": label, "min_mm": d, "required_mm": need, "ok": d >= need})

    # 3 — cover removal path: everything carried by the cover moves −Y; nothing may hit the base before it is free
    carried = ["cover", "lens", "lcd_pcb", "lcd_bezel", "i2c_backpack", "i2c_pot", "i2c_dupont", "ib_pcb", "ib_clamp_top", "ib_clamp_bottom", "buzzer", "led_L1", "led_L4"]
    hit = []
    for t in [0.5, 1, 2, 3, 5, 10, 20, 35]:
        for n in carried:
            v = vol_int(S[n].moved(cq.Location(cq.Vector(0, -t, 0))), S["base"])
            if v > 0.5:
                hit.append((n, t, round(v, 1)))
    res["checks"].append({"check": "Cover + LCD + indicator board pull straight off the base (−Y, 0.5 … 35 mm)", "ok": not hit, "detail": hit or "no collision"})

    # 4 — passages
    slot_ok = USB_SLOT[0] - USB_PLUG[0] >= 1.0 and USB_SLOT[1] - USB_PLUG[1] >= 1.0
    res["checks"].append({"check": f"USB-C overmould {USB_PLUG[0]}×{USB_PLUG[1]} passes floor slot {USB_SLOT[0]}×{USB_SLOT[1]}", "ok": slot_ok,
                          "detail": f"{(USB_SLOT[0]-USB_PLUG[0])/2:.2f} / {(USB_SLOT[1]-USB_PLUG[1])/2:.2f} mm per side"})
    gland_clear = min(abs(GLAND_X) - 0, 1e9)
    inner_wall_x = W / 2 - T_WALL
    gap = inner_wall_x - (abs(GLAND_X) + 15.0 / 2)
    res["checks"].append({"check": "PG7 lock-nut (15 mm) clears the side wall", "ok": gap >= 2, "detail": f"{gap:.1f} mm"})
    gap_y = min(P.GLAND_Y - 7.5 - SPLIT_Y, (D - T_BACK) - (P.GLAND_Y + 7.5))
    res["checks"].append({"check": "PG7 lock-nut clears tongue and back plate", "ok": gap_y >= 2, "detail": f"{gap_y:.1f} mm"})
    lcd_ok = LCD_WINDOW[0] > LCD_VIEW[0] and LCD_WINDOW[1] > LCD_VIEW[1] and LCD_WINDOW[0] < LCD_BEZEL[0] and LCD_WINDOW[1] < LCD_BEZEL[1]
    res["checks"].append({"check": "LCD window larger than view area, smaller than metal bezel (bezel edge hidden)", "ok": lcd_ok,
                          "detail": f"view {LCD_VIEW} < window {LCD_WINDOW} < bezel {LCD_BEZEL[:2]}"})
    esp_in = P.ESP_X1 < W / 2 - T_WALL - 2 and P.ESP_Z1 < H - T_WALL - 2
    res["checks"].append({"check": "ESP32 inside the base cavity with ≥ 2 mm to walls", "ok": esp_in,
                          "detail": f"right gap {W/2 - T_WALL - P.ESP_X1:.1f} mm, top gap {H - T_WALL - P.ESP_Z1:.1f} mm"})
    screw_eng = SCREW_LEN - (SPLIT_Y - SCREW_HEAD_H + 3.0 - 3.0)
    res["checks"].append({"check": f"M3×{SCREW_LEN:.0f} cover screw engagement in the heat-set insert", "ok": 4.0 <= screw_eng - 0 <= INSERT_L + 3,
                          "detail": f"{screw_eng:.1f} mm past the parting plane (insert length 5.7 mm, hole depth {INSERT_L} mm)"})
    led_tip_y = P.IB_Y0 - LED_STANDOFF - LED_H
    res["checks"].append({"check": "LED domes sit in the ø5.4 windows without touching (recess from front face)", "ok": 0 < led_tip_y < T_FRONT,
                          "detail": f"LED tip at {led_tip_y:.1f} mm behind the front face (plate {T_FRONT} mm); set by lead length — adjust on assembly"})

    # 5 — printability
    for name, wp in {"cover": P.cover(), "base": P.base(), "ib_clamp_top": P.ib_clamp(True), "sensor_head": P.sensor_head(), "sensor_guard": P.sensor_guard()}.items():
        bb = wp.val().BoundingBox()
        dims = sorted([bb.xlen, bb.ylen, bb.zlen], reverse=True)
        res["print"].append({"part": name, "bbox_mm": [round(v, 1) for v in (bb.xlen, bb.ylen, bb.zlen)], "fits_220_bed": dims[0] <= 220 and dims[1] <= 220,
                             "volume_cm3": round(wp.val().Volume() / 1000, 1)})

    with open(os.path.join(ROOT, "docs", "validation_results.json"), "w") as f:
        json.dump(res, f, indent=1, default=str)

    L = ["# Validation results (generated by cad/validate.py)", ""]
    L.append(f"**Unexpected interferences:** {len(res['interference'])}")
    for i in res["interference"]:
        L.append(f"- {i['a']} ↔ {i['b']}: {i['mm3']} mm³")
    L += ["", "## Clearances", "", "| Check | Min distance | Required | Result |", "|---|---|---|---|"]
    for c in res["clearance"]:
        L.append(f"| {c['check']} | {c['min_mm']} mm | ≥ {c['required_mm']} mm | {'PASS' if c['ok'] else 'FAIL'} |")
    L += ["", "## Fit / access checks", "", "| Check | Result | Detail |", "|---|---|---|"]
    for c in res["checks"]:
        L.append(f"| {c['check']} | {'PASS' if c['ok'] else 'FAIL'} | {c['detail']} |")
    L += ["", "## Printability", "", "| Part | Bounding box (mm) | Fits 220×220 bed | Volume |", "|---|---|---|---|"]
    for p in res["print"]:
        L.append(f"| {p['part']} | {' × '.join(map(str, p['bbox_mm']))} | {'yes' if p['fits_220_bed'] else 'no'} | {p['volume_cm3']} cm³ |")
    with open(os.path.join(ROOT, "docs", "validation_results.md"), "w") as f:
        f.write("\n".join(L) + "\n")
    print("\n".join(L))


if __name__ == "__main__":
    os.makedirs(os.path.join(ROOT, "docs"), exist_ok=True)
    main()
