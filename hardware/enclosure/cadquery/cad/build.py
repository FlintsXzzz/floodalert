"""
Build every FLOODALERT deliverable from the parametric model.

    python3 build.py            # STEP, STL, GLB scenes into ../exports
Outputs
    exports/step/   floodalert_assembly.step (named, coloured) + one STEP per part
    exports/stl/    printable parts, in print orientation notes (see docs)
    exports/glb/    scenes for the renderer and the web viewer
"""
import json
import os
import sys
import time

import cadquery as cq

sys.path.insert(0, os.path.dirname(__file__))
import parts as P  # noqa: E402
from geom import box, cylY, tube  # noqa: E402
from params import *  # noqa: E402,F403

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
OUT = os.path.join(ROOT, "exports")

PALETTE = {
    "cover_black": (0.105, 0.11, 0.12, 1),
    "body_charcoal": (0.19, 0.20, 0.22, 1),
    "body_gray": (0.33, 0.35, 0.38, 1),
    "accent_cyan": (0.10, 0.80, 0.92, 1),
    "label_white": (0.93, 0.94, 0.95, 1),
    "lens_clear": (0.75, 0.85, 0.95, 0.22),
    "ghost": (0.55, 0.62, 0.70, 0.16),
    "lcd_green": (0.08, 0.42, 0.20, 1),
    "lcd_glow": (0.72, 0.90, 0.18, 1),
    "metal_dark": (0.13, 0.13, 0.14, 1),
    "metal_light": (0.74, 0.75, 0.77, 1),
    "metal_gold": (0.83, 0.68, 0.30, 1),
    "metal_steel": (0.58, 0.60, 0.63, 1),
    "brass": (0.78, 0.62, 0.28, 1),
    "plastic_black": (0.06, 0.06, 0.07, 1),
    "pcb_black": (0.05, 0.05, 0.06, 1),
    "pcb_tan": (0.78, 0.56, 0.28, 1),
    "pot_blue": (0.15, 0.35, 0.85, 1),
    "res_blue": (0.35, 0.60, 0.75, 1),
    "copper": (0.82, 0.48, 0.28, 1),
    "led_white": (0.93, 0.95, 0.98, 1),
    "led_yellow": (1.0, 0.82, 0.08, 1),
    "led_green": (0.12, 0.85, 0.28, 1),
    "led_red": (0.92, 0.10, 0.10, 1),
    "wire_green": (0.10, 0.60, 0.40, 1),
    "wire_yellow": (0.95, 0.80, 0.10, 1),
    "wire_orange": (0.95, 0.50, 0.10, 1),
    "wire_red": (0.85, 0.12, 0.12, 1),
    "wire_brown": (0.40, 0.25, 0.15, 1),
    "wire_purple": (0.45, 0.30, 0.75, 1),
    "cable_black": (0.07, 0.07, 0.08, 1),
    "cable_white": (0.90, 0.90, 0.90, 1),
    "concrete": (0.64, 0.63, 0.60, 1),
    "concrete_dark": (0.47, 0.46, 0.44, 1),
    "water": (0.22, 0.45, 0.58, 0.62),
    "socket_white": (0.92, 0.91, 0.88, 1),
    "lcd_ink": (0.10, 0.17, 0.04, 1),
}


def C(name):
    return cq.Color(*PALETTE[name])


def add(assy, name, wp, color, loc=None):
    assy.add(wp, name=name, color=C(color), loc=loc or cq.Location())


# ------------------------------------------------------------------ groups (name → (geometry, colour))
def enclosure_group(ghost=False):
    g = {
        "cover": (P.cover(), "ghost" if ghost else "cover_black"),
        "cover_labels": (P.front_labels(0.6).translate((0, 0.001, 0)), "label_white"),
        "cover_accent": (P.lcd_window_frame(0.6), "accent_cyan"),
        "lens": (P.lens(), "lens_clear"),
        "screws_M3x35": (P.screws(), "metal_steel"),
    }
    if ghost:
        g.pop("cover_labels")
        g.pop("screws_M3x35")
    return g


def base_group(ghost=False):
    return {
        "base": (P.base(), "ghost" if ghost else "body_charcoal"),
        "base_labels": (P.bottom_labels(0.5), "label_white"),
        "inserts_M3": (P.inserts(), "brass"),
        "cable_gland_PG7": (P.cable_gland(), "body_gray"),
    }


def ib_group():
    g = dict(P.indicator_parts())
    g["ib_clamp_top"] = (P.ib_clamp(True), "body_gray")
    g["ib_clamp_bottom"] = (P.ib_clamp(False), "body_gray")
    return g


ESP_PIN_Z = [P.ESP_CZ + (k - 7) * 2.54 for k in range(15)]
DUP_Y = P.ESP_Y_FRONT - ESP_HEADER_H - DUPONT_L  # housing front face (towards the cover); housings seat on the header plastic
LEFT_PIN_X = P.ESP_X0 + 1.6
RIGHT_PIN_X = P.ESP_X1 - 1.6


def wiring_group():
    """Indicative routing of the existing Dupont jumpers + sensor cable. Lengths need a 60–80 mm service loop."""
    g = {}
    # Dupont housings on the ESP32 (left header: sensor inputs D32..D35 region; right header: D21/D22 + power)
    dup = []
    left_idx = [5, 6, 7, 8, 13, 14]   # indicative: GPIO35/34/33/32 + GND/VIN
    right_idx = [3, 4, 13, 14]        # indicative: GPIO21/22 + 3V3/GND
    for k in left_idx:
        dup.append(P.dupont(LEFT_PIN_X, ESP_PIN_Z[k], DUP_Y))
    for k in right_idx:
        dup.append(P.dupont(RIGHT_PIN_X, ESP_PIN_Z[k], DUP_Y))
    out = dup[0]
    for d in dup[1:]:
        out = out.union(d)
    g["dupont_housings"] = (out, "plastic_black")

    y_end = DUP_Y
    # I2C/LCD: right header → backpack connector (exits right side of backpack)
    bp_x_end = LCD_CENTER_X + P.BP_OFFSET_X + BP_PCB[0] / 2 + BP_CONN_LEN
    bp_y = P.LCD_PCB_Y1 + BP_STANDOFF + BP_PCB[2] + 1.3
    hz = LCD_CENTER_Z + LCD_PCB[1] / 2 - 4.0 - 7.5
    lcd_cols = ["wire_yellow", "wire_orange", "wire_red", "wire_brown"]
    for i, k in enumerate(right_idx):
        z0 = ESP_PIN_Z[k]
        pts = [(RIGHT_PIN_X, y_end, z0), (RIGHT_PIN_X + 2, y_end - 6, z0 + 8), (bp_x_end + 18 + i, 30, hz - 6), (bp_x_end + 6, bp_y + 2, hz - 2 + i * 0.6), (bp_x_end, bp_y, hz - 3.75 + i * 2.54)]
        g[f"wire_lcd_{i}"] = (tube(pts, 1.4), lcd_cols[i])
    # indicator/interface board → ESP32 inputs (top edge of the board)
    ib_cols = ["wire_orange", "wire_red", "wire_brown", "wire_purple", "wire_red", "wire_brown"]
    for i, k in enumerate(left_idx):
        z0 = ESP_PIN_Z[k]
        x_ib, z_ib = P.ib_xz(-8 + i * 3.0, P.IB_V1 - 6.0)   # solder side of the board, clear of the clamp bar
        pts = [(LEFT_PIN_X, y_end, z0), (LEFT_PIN_X + 2, y_end - 6, z0 - 2), (x_ib - 6 + i * 0.6, 28, (z0 + z_ib) / 2), (x_ib, P.IB_Y1 + 7, z_ib), (x_ib, P.IB_Y1 + 0.3, z_ib)]
        g[f"wire_ib_{i}"] = (tube(pts, 1.4), ib_cols[i])
    # 5-core sensor cable: gland → lower-right of the indicator board (service loop along the floor)
    ex, ez = P.IB_WIRE_END[2]
    pts = [(GLAND_X, P.GLAND_Y, T_WALL + 5), (GLAND_X, P.GLAND_Y - 2, 12), (GLAND_X + 12, 36, 10.5), (10, 30, 10.5), (ex - 4, 27, 12), (ex, P.IB_Y1 + 9, 40),
           (ex, P.IB_Y1 + 6, ez - 8), (ex, P.IB_Y1 + 2.0, ez)]
    g["sensor_cable_inside"] = (tube(pts, CABLE_D), "cable_black")
    return g


def esp_group():
    g = dict(P.esp32_parts())
    plug_bottom = P.ESP_Z0 - 1.0 - USB_PLUG[2]
    g["usb_c_plug"] = (P.usb_plug().union(tube(densify([(P.ESP_X, P.USB_Y, plug_bottom + 1), (P.ESP_X, P.USB_Y, -18), (P.ESP_X + 4, P.USB_Y + 2, -34)], 6), 3.6)), "cable_white")
    return g


def densify(pts, step=40.0):
    """Insert points along straight runs so the spline hugs the intended route."""
    out = [pts[0]]
    for a, b in zip(pts, pts[1:]):
        d = sum((b[i] - a[i]) ** 2 for i in range(3)) ** 0.5
        n = max(1, int(d // step))
        for k in range(1, n + 1):
            t = k / n
            out.append(tuple(a[i] + (b[i] - a[i]) * t for i in range(3)))
    return out


def product_groups(ghost=False):
    groups = {
        "enclosure_front": enclosure_group(ghost),
        "enclosure_base": base_group(ghost),
        "lcd_2004_i2c": P.lcd_parts(),
        "indicator_board": ib_group(),
        "esp32_devkit": esp_group(),
        "wiring": wiring_group(),
    }
    return groups


def to_assembly(name, groups, offsets=None):
    a = cq.Assembly(name=name)
    for gname, items in groups.items():
        sub = cq.Assembly(name=gname, loc=cq.Location(cq.Vector(*(offsets or {}).get(gname, (0, 0, 0)))))
        for n, (wp, col) in items.items():
            off = (offsets or {}).get(n)
            sub.add(wp, name=n, color=C(col), loc=cq.Location(cq.Vector(*off)) if off else cq.Location())
        a.add(sub)
    return a


# ------------------------------------------------------------------ sensor + installation
def sensor_group():
    return dict(P.sensor_assembly_parts())


SENSOR_X = GLAND_X
L1_ABOVE_FLOOR = 60.0
FLOOR_Z = -1050.0
GROUND_Z = -650.0
SENSOR_TOP_Z = FLOOR_Z + L1_ABOVE_FLOOR + SENS_TRACE_END[0]
WALL_Y = D + REAR_RIB
SENSOR_DY = WALL_Y - P.SENSOR_WALL_Y
CUT_X = -150.0
WATER_Z = SENSOR_TOP_Z - (SENS_TRACE_END[1] + SENS_TRACE_END[2]) / 2  # between L2 and L3 tips → SIAGA


def install_groups():
    env = {}
    env["wall"] = (box(-480, 480, WALL_Y, WALL_Y + 120, FLOOR_Z - 60, 420), "concrete")
    env["channel_floor"] = (box(-480, 480, -400, WALL_Y, FLOOR_Z - 60, FLOOR_Z), "concrete_dark")
    # channel front wall + ground only on the left: the rest is cut away to show the sensor (section view)
    env["channel_front_wall"] = (box(-480, CUT_X, -400, -310, FLOOR_Z, GROUND_Z), "concrete_dark")
    env["ground_slab"] = (box(-480, CUT_X, -900, -400, GROUND_Z - 60, GROUND_Z), "concrete")
    env["section_hatch"] = (box(CUT_X - 0.5, CUT_X + 0.5, -900, -310, FLOOR_Z - 60, GROUND_Z), "concrete_dark")
    env["ground_strip_right"] = (box(CUT_X, 480, -400, -310, FLOOR_Z - 60, FLOOR_Z), "concrete_dark")
    env["water"] = (box(-479, 479, -309.5, WALL_Y - 0.5, FLOOR_Z, WATER_Z), "water")
    # sensor cable along the wall with saddle clips; enters the gland from below
    head_top = (SENSOR_X, (P.HEAD_Y0 + P.HEAD_Y1) / 2 + SENSOR_DY, SENSOR_TOP_Z + P.HEAD_Z1 + 10)
    yw = WALL_Y - CABLE_D / 2 - 0.5
    pts = [head_top, (SENSOR_X, head_top[1], head_top[2] + 25), (SENSOR_X, (head_top[1] + yw) / 2, head_top[2] + 55),
           (SENSOR_X, yw, head_top[2] + 95), (SENSOR_X, yw, -260), (SENSOR_X, yw, -120), (SENSOR_X, (yw + P.GLAND_Y) / 2, -50),
           (SENSOR_X, P.GLAND_Y, -24), (SENSOR_X, P.GLAND_Y, -GLAND_FLANGE[1] - 9)]
    env["sensor_cable"] = (tube(densify(pts, 60), CABLE_D), "cable_black")
    clips = None
    for z in range(int(head_top[2] + 140), -150, 150):
        c = box(SENSOR_X - 6, SENSOR_X + 6, yw - CABLE_D / 2 - 1.2, WALL_Y, z - 4, z + 4)
        clips = c if clips is None else clips.union(c)
    env["cable_clips"] = (clips, "plastic_black")
    # USB 5 V supply: cable from the floor slot down to a wall socket (existing USB power supply)
    sx, sz = 230.0, -330.0
    usb_pts = [(P.ESP_X, P.USB_Y, P.ESP_Z0 - 1 - USB_PLUG[2]), (P.ESP_X, P.USB_Y, -30), (P.ESP_X + 20, WALL_Y - 3, -90),
               (sx - 40, WALL_Y - 3, sz + 120), (sx, WALL_Y - 3, sz + 60), (sx, WALL_Y - 3, sz + 34)]
    env["usb_cable"] = (tube(densify(usb_pts[1:], 60), 3.6), "cable_white")
    env["wall_socket"] = (box(sx - 40, sx + 40, WALL_Y - 10, WALL_Y, sz - 40, sz + 40).edges("|Y").fillet(6), "socket_white")
    env["usb_adapter"] = (box(sx - 20, sx + 20, WALL_Y - 38, WALL_Y - 10, sz - 22, sz + 34).edges("|Y").fillet(4), "socket_white")
    sensor = {n: (wp.translate((SENSOR_X, SENSOR_DY, SENSOR_TOP_Z)), c) for n, (wp, c) in sensor_group().items()}
    g = product_groups()
    g["sensor"] = sensor
    g["environment"] = env
    return g


EXPLODE = {
    "screws_M3x35": (0, -300, 0),
    "cover": (0, -235, 0), "cover_labels": (0, -235, 0), "cover_accent": (0, -235, 0),
    "lens": (0, -190, 78),
    "lcd_2004_i2c": (0, -140, 0),
    "indicator_board": (0, -95, 0),
    "ib_clamp_top": (0, 30, 0), "ib_clamp_bottom": (0, 30, 0),
    "esp32_devkit": (0, -40, 0),
    "usb_c_plug": (0, 0, -40),
    "cable_gland_PG7": (0, 0, -32),
    "inserts_M3": (0, -14, 0),
}


def exploded_groups():
    g = product_groups()
    g.pop("wiring")  # wires are not shown exploded
    return g


# ------------------------------------------------------------------ exports
def ensure(*d):
    p = os.path.join(OUT, *d)
    os.makedirs(p, exist_ok=True)
    return p


def export_glb(assy, path):
    assy.export(path, tolerance=0.05, angularTolerance=0.15)


def main(only=None):
    t0 = time.time()
    step_dir, stl_dir, glb_dir = ensure("step"), ensure("stl"), ensure("glb")
    meta = {}

    product = to_assembly("FLOODALERT", product_groups())
    if not only or "step" in only:
        product.export(os.path.join(step_dir, "floodalert_assembly.step"))
        sensor_assy = to_assembly("FLOODALERT_sensor", {"sensor": sensor_group()})
        sensor_assy.export(os.path.join(step_dir, "floodalert_sensor_assembly.step"))
        for name, wp in {
            "cover": P.cover(), "base": P.base(), "ib_clamp_top": P.ib_clamp(True), "ib_clamp_bottom": P.ib_clamp(False),
            "lens_1.5mm": P.lens(), "sensor_head": P.sensor_head(), "sensor_guard": P.sensor_guard(), "sensor_rail": P.sensor_rail()[0],
        }.items():
            cq.exporters.export(wp, os.path.join(step_dir, f"{name}.step"))
        print("step done", round(time.time() - t0, 1))

    if not only or "stl" in only:
        printable = {
            "cover": P.cover(), "base": P.base(), "ib_clamp_top": P.ib_clamp(True), "ib_clamp_bottom": P.ib_clamp(False),
            "cover_inlay_labels_white": P.front_labels(0.6), "cover_inlay_accent_cyan": P.lcd_window_frame(0.6),
            "sensor_head": P.sensor_head(), "sensor_guard": P.sensor_guard(), "sensor_rail_spacers": P.sensor_rail()[1],
        }
        for name, wp in printable.items():
            cq.exporters.export(wp, os.path.join(stl_dir, f"{name}.stl"), tolerance=0.02, angularTolerance=0.1)
            bb = wp.val().BoundingBox()
            meta[name] = {"bbox_mm": [round(bb.xlen, 1), round(bb.ylen, 1), round(bb.zlen, 1)], "volume_cm3": round(wp.val().Volume() / 1000, 2)}
        with open(os.path.join(stl_dir, "parts.json"), "w") as f:
            json.dump(meta, f, indent=1)
        print("stl done", round(time.time() - t0, 1))

    if not only or "glb" in only:
        export_glb(product, os.path.join(glb_dir, "product.glb"))
        export_glb(to_assembly("FLOODALERT_internal", product_groups(ghost=True)), os.path.join(glb_dir, "internal.glb"))
        export_glb(to_assembly("FLOODALERT_exploded", exploded_groups(), EXPLODE), os.path.join(glb_dir, "exploded.glb"))
        export_glb(to_assembly("FLOODALERT_sensor", {"sensor": sensor_group()}, {"sensor_guard": (70, 0, 0)}), os.path.join(glb_dir, "sensor.glb"))
        export_glb(to_assembly("FLOODALERT_install", install_groups()), os.path.join(glb_dir, "install.glb"))
        print("glb done", round(time.time() - t0, 1))


if __name__ == "__main__":
    main(sys.argv[1:] or None)
