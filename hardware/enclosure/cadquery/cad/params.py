"""
FLOODALERT 3D — single source of truth for every dimension (millimetres).

Provenance tags used in comments:
  [DS]   typical datasheet / de-facto module standard — verify against your part
  [PH]   estimated from the reference photos (scale taken from a known part) — MEASURE
  [DES]  design decision made here (free to change)

Coordinate system (all parts, assembly):
  X  width, left → right when facing the front panel
  Y  depth, front face of the enclosure at Y = 0, towards the wall = +Y
  Z  height, bottom face of the enclosure at Z = 0
"""

# ---------------------------------------------------------------- enclosure [DES]
W = 152.0             # outer width  (Rev B: landscape panel, LCD left + vertical LED column right)
H = 114.0             # outer height
D = 68.0              # outer depth (front face → wall)
R_CORNER = 6.0        # vertical corner radius
FRONT_EDGE_R = 1.5    # front perimeter round-over
T_WALL = 2.4          # side walls (6 perimeters at 0.4 mm nozzle)
T_FRONT = 3.0         # front panel
T_BACK = 3.0          # back plate
SPLIT_Y = 34.0        # parting plane cover | base
LIP_H = 3.0           # base tongue height (labyrinth against splashes)
LIP_T = 1.2           # tongue thickness
LIP_CLR = 0.25        # tongue clearance per side
GASKET_W = 1.6        # optional 1.5 mm EPDM/silicone cord in the parting line
BOSS_D = 7.0          # corner screw bosses
BOSS_INSET = 7.5      # boss centre from outer edges
SCREW_CLR = 3.4       # M3 clearance
SCREW_HEAD_D = 6.2    # M3 socket head counterbore
SCREW_HEAD_H = 3.4    # counterbore depth
INSERT_D = 4.2        # M3 heat-set insert hole [DS]
INSERT_L = 6.0        # insert hole depth
SCREW_LEN = 35.0      # M3 × 35 socket head (cover → base inserts): 4.4 mm engagement in a 5.7 mm insert

# ------------------------------------------------------- LCD 2004 + I²C backpack
LCD_PCB = (98.0, 60.0, 1.6)     # [DS] module PCB
LCD_HOLES = (93.0, 55.0)        # [DS] mounting hole pitch
LCD_HOLE_D = 3.0                # [DS]
LCD_BEZEL = (97.0, 40.0, 9.5)   # [DS] frame + glass above PCB (height least certain)
LCD_VIEW = (76.0, 25.2)         # [DS] viewing area
LCD_CENTER_Z = 52.0             # [DES] module centre height
LCD_CENTER_X = -21.0            # [DES] module centre X (Rev B: LCD on the left, as on the team's DIY model)
TITLE_Z = 99.0                  # [DES] FLOODALERT wordmark height (subtitle 8 mm below)
LCD_WINDOW = (80.0, 29.0)       # [DES] front cut-out
LCD_WINDOW_CHAMFER = 1.2        # [DES]
BP_PCB = (42.0, 19.0, 1.6)      # [DS] PCF8574T backpack (photo 8c76a57e)
BP_STANDOFF = 2.5               # [DS] header spacer between LCD PCB and backpack
BP_COMP_H = 5.0                 # [DS] trimmer pot height
BP_OFFSET_X = -6.0              # [PH] backpack centre vs LCD centre
BP_CONN_LEN = 14.0              # [DS] 4-way Dupont housing exiting sideways

# ----------------------------------------------- indicator / interface board ("BNB")
IB_PCB = (65.0, 33.0, 1.6)      # [PH] hand-etched board, scale from Ø5 LEDs (photos 36e32101, 7458926b)
IB_CENTER_Z = 57.0              # [DES] board centre height
IB_CENTER_X = 51.5              # [DES] board centre X (right of the LCD)
IB_ROT = 90.0                   # [PH] board turned 90° CCW (seen from the front): LEDs form a vertical column,
                                #      L1 white at the bottom … L4 red at the top, buzzer below — as on the DIY model
IB_TOP_Y = 13.0                 # [DES] component face distance from enclosure front face
LED_D = 5.0                     # [DS] 5 mm LEDs
LED_H = 8.6                     # [DS] LED body height
LED_STANDOFF = 2.0              # [PH] lead length board → LED flange (set during soldering)
LED_X = (-16.0, -4.0, 8.0, 20.0)  # [PH] LED centres relative to board centre
LED_Y = 9.0                     # [PH] LED row above board centre
LED_COLORS_BOARD = ('white', 'yellow', 'green', 'red')  # as fitted in the photos
BUZ_D = 12.0                    # [DS] 12 mm buzzer
BUZ_H = 9.5                     # [DS]
BUZ_XY = (-24.0, -2.0)          # [PH] relative to board centre
TR_XY = [(-10.0, 3.0), (2.0, 3.0), (14.0, 3.0), (26.0, 3.0)]   # [PH] TO-92 transistors
TR_H = 5.0                      # [DS]
RES_XY = [(-13.0, -4.0), (-1.0, -4.0), (11.0, -4.0), (23.0, -4.0)]  # [PH] resistors
IB_CLAMP_W = 6.0                # [DES]
IB_CLAMP_LIP = 2.0              # [DES] lip overlapping the board edge

# --------------------------------------------- ESP32 DevKit V1, 30-pin, USB-C
ESP_PCB = (51.5, 28.3, 1.6)     # [DS] (length, width, thickness) — clones vary ±1 mm
ESP_HOLES = (46.5, 23.3)        # [DS] corner hole pitch — VERIFY
ESP_HOLE_D = 2.8                # [DS]
ESP_MODULE = (18.0, 25.5, 3.3)  # [DS] WROOM-32 can
ESP_USB = (9.0, 7.5, 3.2)       # [DS] USB-C receptacle (w, depth, h)
ESP_HEADER_H = 2.5              # [DS] header plastic
ESP_PIN_L = 6.0                 # [DS] pin length beyond plastic
DUPONT_L = 14.0                 # [DS] female Dupont housing
ESP_X = 35.0                    # [DES] board centre X
ESP_BOTTOM_Z = 26.0             # [DES] lower board edge (USB end) height
ESP_STANDOFF = 6.0              # [DES] component face ↔ back plate
ESP_STANDOFF_D = 4.6            # [DES] standoff Ø (module edge sits ~0.35 mm beside the upper pair)
USB_PLUG = (12.4, 6.6, 22.0)    # [DS] typical USB-C overmould (w, d, length)
USB_SLOT = (14.0, 8.5)          # [DES] floor slot

# ------------------------------------------------------------- cable entry, mounting
GLAND_HOLE = 12.5               # [DS] PG7 gland
GLAND_X = -38.0                 # [DES]
GLAND_FLANGE = (15.0, 5.0)      # [DS] gland body Ø, height
CABLE_D = 5.0                   # [DS] 5-core sensor cable OD (PG7 clamps 3–6.5 mm)
KEYHOLE_HEAD = 8.5              # [DES] for Ø4 pan-head wall screws
KEYHOLE_SHANK = 4.5             # [DES]
KEYHOLE_X = 40.0                # [DES]
KEYHOLE_Z = 88.0                # [DES]
ANCHOR_Z = 18.0                 # [DES] lower anti-lift screw holes
REAR_RIB = 0.0                  # [DES] reserved
VENT_SLOT = (22.0, 2.0)         # [DES] downward-facing condensation vents
VENT_N = 3

# ------------------------------------------------------------- water-level sensor
SENS_PCB = (25.0, 105.0, 1.6)   # [PH] copper-clad strip (photo 7931b0ae; no scale reference!)
SENS_TRACE_W = 1.6              # [PH]
SENS_TRACE_X = (3.1, 8.3, 13.5, 18.2, 22.9)      # [PH] trace centres from left edge
SENS_PAD_FROM_TOP = 4.0         # [PH] solder pads
SENS_TRACE_END = (88.4, 69.2, 47.5, 31.3, 93.5)  # [PH] trace end measured from the TOP edge — MEASURE: defines alarm heights
SENS_WIRE_COLORS = ('green', 'yellow', 'orange', 'red', 'brown')
SENS_LEVEL_OF_TRACE = (1, 2, 3, 4, 0)            # 0 = common (full length)
HEAD_IN = (27.0, 5.0)           # [DES] potting cavity (w, d)
HEAD = (35.0, 16.0, 30.0)       # [DES] sensor head (w, d, h)
HEAD_GRIP = 18.0                # [DES] PCB length captured in the head
GUARD_LEN = 92.0                # [DES] slotted guard below the head
GUARD_SLOT = (2.5, 20.0)        # [DES]
RAIL = (60.0, 220.0, 3.0)       # [DES] stainless/aluminium mounting rail (w, h, t)
RAIL_SLOT_W = 4.4               # [DES] M4 adjustment slots

NOZZLE = 0.4
MATERIAL = 'PETG or ASA (UV-stable outdoors); PLA only for indoor test fits'
