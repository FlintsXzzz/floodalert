"""
FLOODALERT parts. Every function returns geometry in GLOBAL assembly coordinates
(enclosure front face Y=0, floor Z=0) unless noted. Printed parts are solids ready
for STL export; purchased / existing parts are labelled placeholders.
"""
import math

import cadquery as cq

from params import *  # noqa: F401,F403
from geom import box, rbox, cylX, cylY, cylZ, sphere, text_front, text_on, union_all, hex_points

LEVEL_LABELS = ("WASPADA", "SIAGA", "S.TINGGI", "BAHAYA")

# ------------------------------------------------------------------ derived positions
LCD_Y_FRONT = T_FRONT                     # bezel front face touches the panel
LCD_PCB_Y0 = T_FRONT + LCD_BEZEL[2]       # PCB front face
LCD_PCB_Y1 = LCD_PCB_Y0 + LCD_PCB[2]
IB_Y0 = IB_TOP_Y                          # component face (towards the panel)
IB_Y1 = IB_TOP_Y + IB_PCB[2]
IB_U0, IB_U1 = -IB_PCB[0] / 2, IB_PCB[0] / 2      # board-local long axis (LED row direction)
IB_V0, IB_V1 = -IB_PCB[1] / 2, IB_PCB[1] / 2      # board-local short axis


def ib_xz(u, v):
    """Board-local (u, v) → global (x, z) on the front panel (board rotated by IB_ROT, CCW seen from the front)."""
    a = math.radians(IB_ROT)
    return (IB_CENTER_X + u * math.cos(a) - v * math.sin(a), IB_CENTER_Z + u * math.sin(a) + v * math.cos(a))


def ib_place(shape):
    """Move a shape built in board-local coordinates (x = u, z = v) to its place on the panel."""
    return shape.rotate((0, 0, 0), (0, 1, 0), -IB_ROT).translate((IB_CENTER_X, 0, IB_CENTER_Z))


ESP_Y_COMP = D - T_BACK - ESP_STANDOFF    # component face (towards the wall)
ESP_Y_FRONT = ESP_Y_COMP - ESP_PCB[2]     # header side (towards the cover)
ESP_Z0, ESP_Z1 = ESP_BOTTOM_Z, ESP_BOTTOM_Z + ESP_PCB[0]
ESP_X0, ESP_X1 = ESP_X - ESP_PCB[1] / 2, ESP_X + ESP_PCB[1] / 2
ESP_CZ = (ESP_Z0 + ESP_Z1) / 2
USB_Y = ESP_Y_COMP + ESP_USB[2] / 2       # receptacle centre line
GLAND_Y = (SPLIT_Y + D - T_BACK) / 2
LED_PTS = [ib_xz(u, LED_Y) for u in LED_X]       # global (x, z) of the 4 LEDs, L1 … L4
BUZ_X, BUZ_Z = ib_xz(*BUZ_XY)

CORNERS = [(sx * (W / 2 - BOSS_INSET), z) for sx in (-1, 1) for z in (BOSS_INSET, H - BOSS_INSET)]
LCD_HOLE_PTS = [(LCD_CENTER_X + sx * LCD_HOLES[0] / 2, LCD_CENTER_Z + sz * LCD_HOLES[1] / 2) for sx in (-1, 1) for sz in (-1, 1)]
IB_CLAMP_BOSS_L = [(su * (IB_PCB[0] / 2 + 5.5), v) for su in (-1, 1) for v in (IB_V0, IB_V1)]   # board-local
IB_CLAMP_BOSS = [ib_xz(u, v) for u, v in IB_CLAMP_BOSS_L]
IB_PILLARS = [ib_xz(su * (IB_PCB[0] / 2 - 2.5), sv * (IB_PCB[1] / 2 - 2.5)) for su in (-1, 1) for sv in (-1, 1)]
ESP_HOLE_PTS = [(ESP_X + sx * ESP_HOLES[1] / 2, ESP_CZ + sz * ESP_HOLES[0] / 2) for sx in (-1, 1) for sz in (-1, 1)]


# ================================================================== ENCLOSURE
def _outer():
    b = rbox(0, 0, 0, W, D, H, R_CORNER)
    return b.faces("<Y").edges().fillet(FRONT_EDGE_R)


def _cavity():
    return rbox(0, T_FRONT, T_WALL, W - 2 * T_WALL, D - T_FRONT - T_BACK, H - 2 * T_WALL, R_CORNER - T_WALL)


def _corner_boss(x, z, y0, y1):
    """Boss + gussets to the two nearest walls (clipped by the outer body later)."""
    sx = 1 if x > 0 else -1
    sz = 1 if z > H / 2 else -1
    g1 = box(min(x, sx * W / 2), max(x, sx * W / 2), y0, y1, z - BOSS_D / 2 + 1, z + BOSS_D / 2 - 1)
    g2 = box(x - BOSS_D / 2 + 1, x + BOSS_D / 2 - 1, y0, y1, min(z, 0 if sz < 0 else H), max(z, 0 if sz < 0 else H))
    return union_all([cylY(x, z, y0, y1, BOSS_D), g1, g2])


def lcd_window_frame(depth):
    """Groove/inlay ring around the LCD window (cyan accent)."""
    w, h = LCD_WINDOW[0] + 7, LCD_WINDOW[1] + 7
    outer = box(-w / 2 - 1, w / 2 + 1, 0, depth, LCD_CENTER_Z - h / 2 - 1, LCD_CENTER_Z + h / 2 + 1)
    inner = box(-w / 2, w / 2, -1, depth + 1, LCD_CENTER_Z - h / 2, LCD_CENTER_Z + h / 2)
    return outer.cut(inner).translate((LCD_CENTER_X, 0, 0))


def front_labels(depth=0.6):
    """White label infill solids (also used to engrave the cover)."""
    items = [
        text_front("FLOODALERT", 7.0, LCD_CENTER_X, TITLE_Z, depth, kind="bold"),
        text_front("FLOOD EARLY-WARNING MONITOR", 2.6, LCD_CENTER_X, TITLE_Z - 8.9, depth),
    ]
    vertical = abs(IB_ROT % 180 - 90) < 1
    for i, (x, z) in enumerate(LED_PTS):
        if vertical:   # level label to the right of each LED
            items.append(text_front(f"L{i + 1}", 2.1, x + 4.6, z, depth, kind="bold", halign="left"))
            items.append(text_front(LEVEL_LABELS[i], 2.1, x + 9.6, z, depth, halign="left"))
        else:
            items.append(text_front(LEVEL_LABELS[i], 2.1, x, z + 6.2, depth))
            items.append(text_front(f"L{i + 1}", 2.1, x, z - 6.0, depth, kind="bold"))
    items.append(text_front("ALARM", 1.9, BUZ_X, BUZ_Z - 9.0, depth))
    return union_all(items)


def bottom_labels(depth=0.5):
    n = (0, 0, -1)
    return union_all([
        text_on("SENSOR", 2.4, (GLAND_X, GLAND_Y - 11, 0), (1, 0, 0), n, depth),
        text_on("USB 5V", 2.4, (ESP_X, USB_Y - 9.5, 0), (1, 0, 0), n, depth),
    ])


def cover():
    """Front cover: front plate + side walls 0..SPLIT_Y, holds LCD and indicator board."""
    shell = _outer().cut(_cavity())
    body = shell.intersect(box(-W, W, 0, SPLIT_Y, -1, H + 1))

    feats = []
    for x, z in CORNERS:
        feats.append(_corner_boss(x, z, 0, SPLIT_Y))
    for x, z in LCD_HOLE_PTS:  # LCD stand-offs, panel → PCB front face
        feats.append(cylY(x, z, T_FRONT - 0.5, LCD_PCB_Y0, 6.0))
    for x, z in IB_PILLARS:    # indicator board front stops
        feats.append(cylY(x, z, T_FRONT - 0.5, IB_Y0, 4.0))
    for x, z in IB_CLAMP_BOSS: # clamp bar bosses
        feats.append(cylY(x, z, T_FRONT - 0.5, IB_Y1 + 2.0, 6.0))
    # gland-side cable guide: small hook on the left wall for the service loop
    feats.append(box(-W / 2 + T_WALL - 0.5, -W / 2 + T_WALL + 6, 18, 30, 60, 62))
    body = body.union(union_all(feats)).intersect(_outer())

    # LCD window with outside chamfer + inside pocket for an optional 1.5 mm acrylic lens
    win = box(LCD_CENTER_X - LCD_WINDOW[0] / 2, LCD_CENTER_X + LCD_WINDOW[0] / 2, -1, T_FRONT + 1, LCD_CENTER_Z - LCD_WINDOW[1] / 2, LCD_CENTER_Z + LCD_WINDOW[1] / 2)
    body = body.cut(win)
    body = body.faces("<Y").edges(cq.selectors.BoxSelector((LCD_CENTER_X - LCD_WINDOW[0], -0.1, LCD_CENTER_Z - LCD_WINDOW[1]), (LCD_CENTER_X + LCD_WINDOW[0], 0.1, LCD_CENTER_Z + LCD_WINDOW[1]))).chamfer(LCD_WINDOW_CHAMFER)
    lens = LENS_SIZE
    body = body.cut(box(LCD_CENTER_X - lens[0] / 2, LCD_CENTER_X + lens[0] / 2, T_FRONT - 1.6, T_FRONT + 0.1, LCD_CENTER_Z - lens[1] / 2, LCD_CENTER_Z + lens[1] / 2))
    # LED windows
    for x, z in LED_PTS:
        body = body.cut(cylY(x, z, -1, T_FRONT + 1, LED_D + 0.4))
    # buzzer grille
    for x, z in hex_points(BUZ_X, BUZ_Z, 5.0, 2.6):
        body = body.cut(cylY(x, z, -1, T_FRONT + 1, 1.5))
    # corner screw holes: through + counterbore from the front
    for x, z in CORNERS:
        body = body.cut(cylY(x, z, -1, SPLIT_Y + 1, SCREW_CLR))
        body = body.cut(cylY(x, z, -1, SCREW_HEAD_H, SCREW_HEAD_D))
    # pilot holes for M2.5 self-tappers (LCD) and M3 self-tappers (clamps)
    for x, z in LCD_HOLE_PTS:
        body = body.cut(cylY(x, z, T_FRONT + 1.0, LCD_PCB_Y0 + 1, 2.2))
    for x, z in IB_CLAMP_BOSS:
        body = body.cut(cylY(x, z, T_FRONT + 1.0, IB_Y1 + 3, 2.6))
    # engraved labels + accent groove
    body = body.cut(front_labels(0.6)).cut(lcd_window_frame(0.6))
    return body


LENS_SIZE = (LCD_WINDOW[0] + 6, LCD_WINDOW[1] + 6)


def lens():
    """Optional 1.5 mm clear acrylic/PC window, glued into the pocket behind the LCD cut-out."""
    return box(LCD_CENTER_X - LENS_SIZE[0] / 2 + 0.2, LCD_CENTER_X + LENS_SIZE[0] / 2 - 0.2, T_FRONT - 1.5, T_FRONT, LCD_CENTER_Z - LENS_SIZE[1] / 2 + 0.2, LCD_CENTER_Z + LENS_SIZE[1] / 2 - 0.2)


def _tongue(clearance):
    """Perimeter tongue on the base that slides inside the cover walls."""
    o = rbox(0, SPLIT_Y - LIP_H, T_WALL + clearance, W - 2 * (T_WALL + clearance), LIP_H, H - 2 * (T_WALL + clearance), R_CORNER - T_WALL - clearance)
    i = rbox(0, SPLIT_Y - LIP_H - 1, T_WALL + clearance + LIP_T, W - 2 * (T_WALL + clearance + LIP_T), LIP_H + 2, H - 2 * (T_WALL + clearance + LIP_T), max(0.5, R_CORNER - T_WALL - clearance - LIP_T))
    t = o.cut(i)
    for x, z in CORNERS:  # clear the cover bosses
        t = t.cut(cylY(x, z, SPLIT_Y - LIP_H - 1, SPLIT_Y + 1, BOSS_D + 1.0))
        t = t.cut(box(x - BOSS_D, x + BOSS_D, SPLIT_Y - LIP_H - 1, SPLIT_Y + 1, z - BOSS_D, z + BOSS_D))
    return t


def base():
    """Rear base: back plate + walls SPLIT_Y..D, wall-mounted, carries the ESP32 and cable entries."""
    shell = _outer().cut(_cavity())
    body = shell.intersect(box(-W, W, SPLIT_Y, D + 1, -1, H + 1))
    feats = [_tongue(LIP_CLR)]
    for x, z in CORNERS:
        feats.append(_corner_boss(x, z, SPLIT_Y, D - T_BACK + 0.5))
    for x, z in ESP_HOLE_PTS:
        feats.append(cylY(x, z, ESP_Y_COMP, D - T_BACK + 0.5, ESP_STANDOFF_D))
    feats.append(cylZ(GLAND_X, GLAND_Y, T_WALL - 0.5, T_WALL + 2.0, 22.0))  # gland reinforcement pad
    # keyhole pockets (screw head travel) behind the back plate
    for sx in (-1, 1):
        feats.append(box(sx * KEYHOLE_X - 7, sx * KEYHOLE_X + 7, D - T_BACK - 4.0, D - T_BACK + 0.5, KEYHOLE_Z - 8, KEYHOLE_Z + 14))
    body = body.union(union_all(feats).intersect(_outer()))

    for x, z in CORNERS:  # heat-set inserts from the parting plane
        body = body.cut(cylY(x, z, SPLIT_Y - LIP_H - 1, SPLIT_Y + INSERT_L, INSERT_D))
    for x, z in ESP_HOLE_PTS:
        body = body.cut(cylY(x, z, ESP_Y_COMP - 1, D - T_BACK - 0.8, 2.2))
    # cable gland, USB slot, vents
    body = body.cut(cylZ(GLAND_X, GLAND_Y, -1, T_WALL + 3, GLAND_HOLE))
    body = body.cut(box(ESP_X - USB_SLOT[0] / 2, ESP_X + USB_SLOT[0] / 2, USB_Y - USB_SLOT[1] / 2, USB_Y + USB_SLOT[1] / 2, -1, T_WALL + 1))
    for i in range(VENT_N):
        y = SPLIT_Y + 8 + i * 6.5
        body = body.cut(box(-VENT_SLOT[0] / 2 - 4, VENT_SLOT[0] / 2 - 4, y, y + VENT_SLOT[1], -1, T_WALL + 1))
    # keyholes (head below, shank slot above: hang, then slide down)
    for sx in (-1, 1):
        x = sx * KEYHOLE_X
        body = body.cut(cylY(x, KEYHOLE_Z, D - T_BACK - 5, D + 1, KEYHOLE_HEAD))
        body = body.cut(box(x - KEYHOLE_SHANK / 2, x + KEYHOLE_SHANK / 2, D - T_BACK - 0.5, D + 1, KEYHOLE_Z, KEYHOLE_Z + 9))
        body = body.cut(cylY(x, KEYHOLE_Z + 9, D - T_BACK - 0.5, D + 1, KEYHOLE_SHANK))
        body = body.cut(box(x - KEYHOLE_HEAD / 2, x + KEYHOLE_HEAD / 2, D - T_BACK - 4.5, D - T_BACK - 0.01, KEYHOLE_Z, KEYHOLE_Z + 9))  # head channel
        body = body.cut(cylY(x, ANCHOR_Z, D - T_BACK - 1, D + 1, 4.5))
    body = body.cut(bottom_labels(0.5))
    return body


def ib_clamp(top: bool):
    """Printed bar that presses the (hole-less) indicator board against its four front stops."""
    z_edge = IB_V1 if top else IB_V0   # built in board-local coordinates, then placed
    sgn = 1 if top else -1
    zb0, zb1 = sorted((z_edge - sgn * 4.0, z_edge + sgn * 4.0))
    bar = box(-IB_PCB[0] / 2 - 9, IB_PCB[0] / 2 + 9, IB_Y1 + 2.0, IB_Y1 + 5.0, zb0, zb1)
    lz0, lz1 = sorted((z_edge, z_edge - sgn * IB_CLAMP_LIP))
    lip = box(-IB_PCB[0] / 2 + 1, IB_PCB[0] / 2 - 1, IB_Y1, IB_Y1 + 2.0, lz0, lz1)
    b = bar.union(lip)
    for x, z in IB_CLAMP_BOSS_L:
        if abs(z - z_edge) < 0.1:
            b = b.cut(cylY(x, z, IB_Y1, IB_Y1 + 6, 3.3))
    return ib_place(b)


# ================================================================== PURCHASED / EXISTING PARTS (placeholders)
def lcd_parts():
    cz = LCD_CENTER_Z
    holes0 = [(x - LCD_CENTER_X, z) for x, z in LCD_HOLE_PTS]   # built centred on x = 0, moved at the end
    pcb = box(-LCD_PCB[0] / 2, LCD_PCB[0] / 2, LCD_PCB_Y0, LCD_PCB_Y1, cz - LCD_PCB[1] / 2, cz + LCD_PCB[1] / 2)
    for x, z in holes0:
        pcb = pcb.cut(cylY(x, z, LCD_PCB_Y0 - 1, LCD_PCB_Y1 + 1, LCD_HOLE_D))
    bezel = box(-LCD_BEZEL[0] / 2, LCD_BEZEL[0] / 2, LCD_Y_FRONT, LCD_PCB_Y0, cz - LCD_BEZEL[1] / 2, cz + LCD_BEZEL[1] / 2)
    glass = box(-LCD_VIEW[0] / 2 - 2, LCD_VIEW[0] / 2 + 2, LCD_Y_FRONT + 0.6, LCD_Y_FRONT + 1.2, cz - LCD_VIEW[1] / 2 - 2, cz + LCD_VIEW[1] / 2 + 2)
    bezel = bezel.cut(box(-LCD_VIEW[0] / 2 - 2, LCD_VIEW[0] / 2 + 2, LCD_Y_FRONT - 1, LCD_Y_FRONT + 0.6, cz - LCD_VIEW[1] / 2 - 2, cz + LCD_VIEW[1] / 2 + 2))
    # backpack: soldered on the 16-pin header along the top edge, on the back side
    hz = cz + LCD_PCB[1] / 2 - 4.0
    bx0, bx1 = BP_OFFSET_X - BP_PCB[0] / 2, BP_OFFSET_X + BP_PCB[0] / 2
    bpy0 = LCD_PCB_Y1 + BP_STANDOFF
    header = box(bx0, bx1, LCD_PCB_Y1, bpy0, hz - 1.25, hz + 1.25)
    bp = box(bx0, bx1, bpy0, bpy0 + BP_PCB[2], hz - 3, hz - 3 + BP_PCB[1] - 0)  # board hangs below the header
    bp = bp.translate((0, 0, -BP_PCB[1] + 6))
    chip = box(BP_OFFSET_X - 8, BP_OFFSET_X + 2, bpy0 + BP_PCB[2], bpy0 + BP_PCB[2] + 1.6, hz - 12, hz - 4)
    pot = box(BP_OFFSET_X + 5, BP_OFFSET_X + 12, bpy0 + BP_PCB[2], bpy0 + BP_PCB[2] + BP_COMP_H, hz - 11, hz - 4)
    conn = box(bx1, bx1 + BP_CONN_LEN, bpy0 + BP_PCB[2], bpy0 + BP_PCB[2] + 2.6, hz - 12.5, hz - 2.5)  # 4-way Dupont, exits sideways
    # Mock-up characters for the renders only (LCD content is set by the firmware)
    lines = ["FLOODALERT   LV 2/4", "STATUS: SIAGA", "E1-4 [##--]  OK", "WiFi OK    14:02:31"]
    txt = None
    for i, l in enumerate(lines):
        t = text_front(l, 4.3, -LCD_VIEW[0] / 2 + 1.2, cz + 9.0 - i * 6.0, 0.05, y=LCD_Y_FRONT + 0.53, halign="left", font="DejaVu Sans Mono")
        txt = t if txt is None else txt.union(t)
    mv = lambda w: w.translate((LCD_CENTER_X, 0, 0))  # noqa: E731
    return {k: (mv(w), c) for k, (w, c) in {
        "lcd_text_mockup": (txt, "lcd_ink"),
        "lcd_pcb": (pcb, "lcd_green"),
        "lcd_bezel": (bezel, "metal_dark"),
        "lcd_glass": (glass, "lcd_glow"),
        "lcd_header": (header, "plastic_black"),
        "i2c_backpack": (bp, "pcb_black"),
        "i2c_chip": (chip, "plastic_black"),
        "i2c_pot": (pot, "pot_blue"),
        "i2c_dupont": (conn, "plastic_black"),
    }.items()}


def indicator_parts():
    """Existing hand-etched board, built in board-local coordinates (u along the LED row, v across) and placed by ib_place()."""
    y_flange = IB_Y0 - LED_STANDOFF
    out = {"ib_pcb": (box(IB_U0, IB_U1, IB_Y0, IB_Y1, IB_V0, IB_V1), "pcb_tan")}
    for i, u in enumerate(LED_X):
        v = LED_Y
        body = cylY(u, v, y_flange - LED_H + LED_D / 2, y_flange, LED_D).union(cylY(u, v, y_flange - 1.0, y_flange, LED_D + 0.8))
        dome = sphere(LED_D, (u, y_flange - LED_H + LED_D / 2, v))
        leads = cylY(u - 1.27, v, y_flange, IB_Y0, 0.5).union(cylY(u + 1.27, v, y_flange, IB_Y0, 0.5))
        out[f"led_L{i + 1}"] = (body.union(dome), f"led_{LED_COLORS_BOARD[i]}")
        out[f"led_L{i + 1}_leads"] = (leads, "metal_light")
    bu, bv = BUZ_XY
    out["buzzer"] = (cylY(bu, bv, IB_Y0 - BUZ_H, IB_Y0, BUZ_D).cut(cylY(bu, bv, IB_Y0 - BUZ_H - 1, IB_Y0 - BUZ_H + 1.5, 2.2)), "plastic_black")
    for i, (u, v) in enumerate(TR_XY):
        t = cylY(u, v, IB_Y0 - TR_H, IB_Y0 - 1.5, 4.8).intersect(box(u - 3, u + 3, IB_Y0 - TR_H - 1, IB_Y0, v - 1.0, v + 3))
        out[f"transistor_{i + 1}"] = (t, "plastic_black")
    for i, (u, v) in enumerate(RES_XY):
        out[f"resistor_{i + 1}"] = (cylZ(u, IB_Y0 - 1.6, v - 3.2, v + 3.2, 2.2), "res_blue")
    # 5-wire sensor lead: soldered on the copper (back) side near the lower end of the board
    for k in range(5):
        u = IB_U0 + 40 + k * 2.4
        out[f"ib_wire_{k}"] = (box(u - 0.6, u + 0.6, IB_Y1, IB_Y1 + 1.6, IB_V0 + 8, IB_V0 + 14), f"wire_{SENS_WIRE_COLORS[::-1][k]}")
    return {k: (ib_place(w), c) for k, (w, c) in out.items()}


IB_WIRE_END = [ib_xz(IB_U0 + 40 + k * 2.4, IB_V0 + 11) for k in range(5)]   # global (x, z) of the sensor-lead solder points


def esp32_parts():
    pcb = box(ESP_X0, ESP_X1, ESP_Y_FRONT, ESP_Y_COMP, ESP_Z0, ESP_Z1)
    for x, z in ESP_HOLE_PTS:
        pcb = pcb.cut(cylY(x, z, ESP_Y_FRONT - 1, ESP_Y_COMP + 1, ESP_HOLE_D))
    mod_z1 = ESP_Z1 - 1.0
    module = box(ESP_X - ESP_MODULE[0] / 2, ESP_X + ESP_MODULE[0] / 2, ESP_Y_COMP, ESP_Y_COMP + ESP_MODULE[2], mod_z1 - ESP_MODULE[1], mod_z1)
    usb = box(ESP_X - ESP_USB[0] / 2, ESP_X + ESP_USB[0] / 2, ESP_Y_COMP, ESP_Y_COMP + ESP_USB[2], ESP_Z0 - 1.0, ESP_Z0 - 1.0 + ESP_USB[1])
    out = {"esp32_pcb": (pcb, "pcb_black"), "esp32_module": (module, "metal_light"), "esp32_usb_c": (usb, "metal_light")}
    for k, x in enumerate((ESP_X0 + 1.6, ESP_X1 - 1.6)):
        hdr = box(x - 1.25, x + 1.25, ESP_Y_FRONT - ESP_HEADER_H, ESP_Y_FRONT, ESP_Z0 + 6, ESP_Z1 - 6)
        pins = box(x - 0.32, x + 0.32, ESP_Y_FRONT - ESP_HEADER_H - ESP_PIN_L, ESP_Y_FRONT - ESP_HEADER_H, ESP_Z0 + 6.5, ESP_Z1 - 6.5)
        out[f"esp32_header_{k}"] = (hdr, "plastic_black")
        out[f"esp32_pins_{k}"] = (pins, "metal_gold")
    for k, sx in enumerate((-1, 1)):  # EN / BOOT either side of the USB-C receptacle (photo 45e3e42d)
        x = ESP_X + sx * 6.6
        out[f"esp32_button_{k}"] = (box(x - 1.7, x + 1.7, ESP_Y_COMP, ESP_Y_COMP + 1.8, ESP_Z0 + 3.0, ESP_Z0 + 6.5), "metal_light")
    return out


def dupont(x, z, y_tip):
    """Female Dupont housing on a header pin, pointing towards −Y (the cover)."""
    return box(x - 1.27, x + 1.27, y_tip, y_tip + DUPONT_L, z - 1.27, z + 1.27)


def usb_plug():
    """Typical USB-C cable plug, inserted from below through the floor slot (placeholder)."""
    z_top = ESP_Z0 - 1.0 + 6.5
    shell = box(ESP_X - 4.2, ESP_X + 4.2, USB_Y - 1.3, USB_Y + 1.3, ESP_Z0 - 1.0, z_top)
    mould = rbox(ESP_X, USB_Y - USB_PLUG[1] / 2, ESP_Z0 - 1.0 - USB_PLUG[2], USB_PLUG[0], USB_PLUG[1], USB_PLUG[2], 2.5, axis="|Z")
    return shell.union(mould)


def cable_gland():
    """PG7 gland placeholder: dome nut outside, lock-nut inside."""
    outside = cylZ(GLAND_X, GLAND_Y, -GLAND_FLANGE[1] - 6, 0, GLAND_FLANGE[0]).union(cylZ(GLAND_X, GLAND_Y, -GLAND_FLANGE[1] - 9, -GLAND_FLANGE[1] - 6, 10.5))
    inside = cylZ(GLAND_X, GLAND_Y, T_WALL + 2.0, T_WALL + 5.0, 15.0)
    body = outside.union(inside).union(cylZ(GLAND_X, GLAND_Y, -0.1, T_WALL + 2.1, GLAND_HOLE - 0.2))
    return body.cut(cylZ(GLAND_X, GLAND_Y, -20, 20, CABLE_D + 0.6))


def screws():
    out = []
    for x, z in CORNERS:
        y_head = SCREW_HEAD_H - 3.0
        out.append(cylY(x, z, y_head, y_head + 3.0, 5.5).union(cylY(x, z, y_head + 3.0, y_head + SCREW_LEN, 3.0)))
    return union_all(out)


def inserts():
    return union_all([cylY(x, z, SPLIT_Y, SPLIT_Y + 5.7, 4.6).cut(cylY(x, z, SPLIT_Y - 1, SPLIT_Y + 7, 3.0)) for x, z in CORNERS])


# ================================================================== WATER-LEVEL SENSOR (local coordinates)
# Local frame: PCB front (copper) face at y=0 facing −Y, PCB top edge at z=0, centred on x.
def sensor_pcb():
    w, L, t = SENS_PCB
    sub = box(-w / 2, w / 2, 0, t, -L, 0)
    out = {"sensor_substrate": (sub, "pcb_tan")}
    for i, (xl, end) in enumerate(zip(SENS_TRACE_X, SENS_TRACE_END)):
        x = -w / 2 + xl
        tr = box(x - SENS_TRACE_W / 2, x + SENS_TRACE_W / 2, -0.07, 0, -end, -SENS_PAD_FROM_TOP)
        ring = cylY(x, -end, -0.07, 0, 2.6).cut(cylY(x, -end, -1, 1, 1.0))
        pad = cylY(x, -SENS_PAD_FROM_TOP, -0.07, 0, 3.0)
        out[f"sensor_trace_{i}"] = (tr.union(ring).union(pad), "copper")
        out[f"sensor_solder_{i}"] = (sphere(2.4, (x, -0.3, -SENS_PAD_FROM_TOP)).intersect(box(x - 2, x + 2, -2, 0, -SENS_PAD_FROM_TOP - 2, -SENS_PAD_FROM_TOP + 2)), "metal_light")
    return out


HEAD_Z0 = -HEAD_GRIP
HEAD_Z1 = HEAD[2] - HEAD_GRIP
HEAD_Y0 = -HEAD[1] / 2 + SENS_PCB[2] / 2
HEAD_Y1 = HEAD_Y0 + HEAD[1]


def sensor_head():
    """Potting cup: captures the top 18 mm of the PCB incl. solder joints; filled with epoxy/silicone on site."""
    w, d, h = HEAD
    body = box(-w / 2, w / 2, HEAD_Y0, HEAD_Y1, HEAD_Z0, HEAD_Z1).edges("|Z").fillet(3.0)
    cav = box(-HEAD_IN[0] / 2, HEAD_IN[0] / 2, -HEAD_IN[1] / 2 + SENS_PCB[2] / 2 - 2.0, HEAD_IN[1] / 2 + SENS_PCB[2] / 2, HEAD_Z0 - 1, HEAD_Z1 - 4.0)
    body = body.cut(cav)
    # cable boss with strain-relief ribs on top
    boss = cylZ(0, (HEAD_Y0 + HEAD_Y1) / 2, HEAD_Z1, HEAD_Z1 + 10, 11.0)
    for k in range(3):
        boss = boss.union(cylZ(0, (HEAD_Y0 + HEAD_Y1) / 2, HEAD_Z1 + 2 + k * 3, HEAD_Z1 + 3.2 + k * 3, 12.0))
    body = body.union(boss).cut(cylZ(0, (HEAD_Y0 + HEAD_Y1) / 2, HEAD_Z1 - 5, HEAD_Z1 + 11, CABLE_D + 0.4))
    # side ears with M4 holes; thumb screws go into the rail slots from the front
    for sx in (-1, 1):
        ear = box(sx * w / 2 - (0 if sx > 0 else 8), sx * w / 2 + (8 if sx > 0 else 0), HEAD_Y1 - 4.0, HEAD_Y1, HEAD_Z0, HEAD_Z0 + 16)
        body = body.union(ear.cut(cylY(sx * EAR_X, HEAD_Z0 + 8, HEAD_Y1 - 5, HEAD_Y1 + 1, 4.4)))
    # datum line: engraved mark at the end of electrode 1 is on the guard; here a "TOP" arrow
    body = body.cut(text_on("FLOODALERT", 3.0, (0, HEAD_Y0, (HEAD_Z0 + HEAD_Z1) / 2 + 3), (1, 0, 0), (0, -1, 0), 0.5, kind="bold"))
    body = body.cut(text_on("SENSOR", 2.4, (0, HEAD_Y0, (HEAD_Z0 + HEAD_Z1) / 2 - 3), (1, 0, 0), (0, -1, 0), 0.5))
    return body


def sensor_guard():
    """Slotted debris guard (clips under the head). Water enters through slots and the open bottom."""
    w = HEAD[0]
    y0, y1 = HEAD_Y0, HEAD_Y1
    z1 = HEAD_Z0
    z0 = HEAD_Z0 - GUARD_LEN
    outer = box(-w / 2, w / 2, y0, y1, z0, z1)
    inner = box(-w / 2 + 2, w / 2 - 2, y0 + 2, y1 + 1, z0 - 1, z1 + 1)
    g = outer.cut(inner)
    # slots on the front face
    z = z1 - 8
    while z > z0 + 6:
        g = g.cut(box(-GUARD_SLOT[1] / 2 - 2, GUARD_SLOT[1] / 2 + 2, y0 - 1, y0 + 3, z - GUARD_SLOT[0] / 2, z + GUARD_SLOT[0] / 2))
        z -= 6.0
    # side slots
    z = z1 - 11
    while z > z0 + 6:
        g = g.cut(box(-w, w, y0 + 4, y1 - 4, z - 1.2, z + 1.2))
        z -= 6.0
    # level ticks + numbers on the right side, at each electrode tip
    for lv, end in zip(SENS_LEVEL_OF_TRACE, SENS_TRACE_END):
        if lv == 0:
            continue
        g = g.cut(box(w / 2 - 0.5, w / 2 + 1, y0 + 1, y0 + 4.0, -end - 0.4, -end + 0.4))
    g = g.cut(text_on("L1", 2.2, (w / 2, y0 + 1.9, -SENS_TRACE_END[0] + 2.4), (0, 1, 0), (1, 0, 0), 0.5, kind="bold"))
    return g


EAR_X = HEAD[0] / 2 + 4.0
RAIL_Y0 = HEAD_Y1
RAIL_STANDOFF = 8.0   # spacer blocks keep the rail off the wall so M4 nuts fit behind the slots


def sensor_rail():
    w, h, t = RAIL
    y0 = RAIL_Y0
    z1 = HEAD_Z1 + 40
    r = box(-w / 2, w / 2, y0, y0 + t, z1 - h, z1)
    for sx in (-1, 1):
        r = r.cut(box(sx * EAR_X - RAIL_SLOT_W / 2, sx * EAR_X + RAIL_SLOT_W / 2, y0 - 1, y0 + t + 1, z1 - h + 30, z1 - 15))
    spacers = []
    for z in (z1 - 7, z1 - h + 12):  # wall-anchor points
        r = r.cut(cylY(0, z, y0 - 1, y0 + t + 1, 5.0))
        spacers.append(box(-9, 9, y0 + t, y0 + t + RAIL_STANDOFF, z - 6, z + 6).cut(cylY(0, z, y0, y0 + t + RAIL_STANDOFF + 1, 5.0)))
    return r, union_all(spacers)


def sensor_assembly_parts():
    """All sensor parts in sensor-local coordinates."""
    out = dict(sensor_pcb())
    out["sensor_head"] = (sensor_head(), "body_charcoal")
    out["sensor_guard"] = (sensor_guard(), "body_gray")
    rail, spacers = sensor_rail()
    out["sensor_rail"] = (rail, "metal_steel")
    out["sensor_rail_spacers"] = (spacers, "plastic_black")
    zc = HEAD_Z0 + 8
    screws = union_all([cylY(sx * EAR_X, zc, HEAD_Y1 - 4.0 - 5.0, RAIL_Y0 + RAIL[2] + 3, 4.0).union(cylY(sx * EAR_X, zc, HEAD_Y1 - 4.0 - 5.0, HEAD_Y1 - 4.0, 11.0)) for sx in (-1, 1)])
    nuts = union_all([box(sx * EAR_X - 3.5, sx * EAR_X + 3.5, RAIL_Y0 + RAIL[2], RAIL_Y0 + RAIL[2] + 3.2, zc - 3.5, zc + 3.5) for sx in (-1, 1)])
    out["sensor_thumbscrews"] = (screws, "metal_steel")
    out["sensor_nuts"] = (nuts, "metal_steel")
    return out


SENSOR_WALL_Y = RAIL_Y0 + RAIL[2] + RAIL_STANDOFF
