"""
Dimensioned technical drawings (A3, third-angle projection) generated from the CAD solids.

    python3 drawings.py   →  ../drawings/*.svg  and  ../drawings/FLOODALERT_drawings.pdf

Views are true hidden-line projections (OCC HLR) of the same solids that are exported
as STEP/STL, so the drawings cannot drift from the model. Dimension values are read from
params.py / parts.py; dimensions that depend on photo estimates are flagged [PH].
"""
import datetime
import os
import subprocess
import sys

from OCP.BRepAdaptor import BRepAdaptor_Curve
from OCP.GCPnts import GCPnts_TangentialDeflection
from OCP.gp import gp_Ax2, gp_Dir, gp_Pnt
from OCP.HLRAlgo import HLRAlgo_Projector
from OCP.HLRBRep import HLRBRep_Algo, HLRBRep_HLRToShape
from OCP.TopAbs import TopAbs_EDGE
from OCP.TopExp import TopExp_Explorer
from OCP.TopoDS import TopoDS

sys.path.insert(0, os.path.dirname(__file__))
import cadquery as cq  # noqa: E402
import parts as P  # noqa: E402
from params import *  # noqa: E402,F403

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
OUT = os.path.join(ROOT, "drawings")
os.makedirs(OUT, exist_ok=True)
REV = "B"
DATE = datetime.date.today().isoformat()

# view name → (normal towards the viewer, image-right direction)
VIEWS = {
    "front": ((0, -1, 0), (1, 0, 0)),
    "rear": ((0, 1, 0), (-1, 0, 0)),
    "right": ((1, 0, 0), (0, 1, 0)),
    "left": ((-1, 0, 0), (0, -1, 0)),
    "bottom": ((0, 0, -1), (1, 0, 0)),
    "top": ((0, 0, 1), (1, 0, 0)),
}


# ---------------------------------------------------------------- projection
def _poly(edge, defl=0.05):
    c = BRepAdaptor_Curve(edge)
    d = GCPnts_TangentialDeflection(c, 0.12, defl)
    pts = []
    for i in range(1, d.NbPoints() + 1):
        p = d.Value(i)
        pts.append((p.X(), p.Y()))
    return pts


def _edges(shape):
    out = []
    if shape is None or shape.IsNull():
        return out
    ex = TopExp_Explorer(shape, TopAbs_EDGE)
    while ex.More():
        try:
            out.append(_poly(TopoDS.Edge_s(ex.Current())))
        except Exception:
            pass
        ex.Next()
    return out


def project(wp, view):
    """Hidden-line projection → (visible polylines, hidden polylines) in view coords (mm)."""
    n, x = VIEWS[view]
    shape = wp.val().wrapped if hasattr(wp, "val") else wp.wrapped
    algo = HLRBRep_Algo()
    algo.Add(shape)
    algo.Projector(HLRAlgo_Projector(gp_Ax2(gp_Pnt(0, 0, 0), gp_Dir(*n), gp_Dir(*x))))
    algo.Update()
    algo.Hide()
    h = HLRBRep_HLRToShape(algo)
    vis = _edges(h.VCompound()) + _edges(h.OutLineVCompound()) + _edges(h.Rg1LineVCompound())
    hid = _edges(h.HCompound()) + _edges(h.OutLineHCompound())
    return vis, hid


def to2d(p3, view):
    """Map a model point to the 2-D coordinates of a view (same frame HLR uses)."""
    n, x = VIEWS[view]
    y = (n[1] * x[2] - n[2] * x[1], n[2] * x[0] - n[0] * x[2], n[0] * x[1] - n[1] * x[0])
    return (sum(p3[i] * x[i] for i in range(3)), sum(p3[i] * y[i] for i in range(3)))


# ---------------------------------------------------------------- sheet
class Sheet:
    W, H = 420.0, 297.0

    def __init__(self, title, number, of, part, material, scale_note):
        self.items = []
        self.title, self.number, self.of, self.part = title, number, of, part
        self.material, self.scale_note = material, scale_note

    def add(self, s):
        self.items.append(s)

    # --- views
    def view(self, wp, view, cx, top, s=1.0, label=None, hidden=True, label_dy=12):
        """Place a view so its bounding box is centred on sheet x = cx with its top edge at sheet y = top."""
        vis, hid = project(wp, view)
        allp = [p for pl in vis for p in pl]
        xs, ys = [p[0] for p in allp], [p[1] for p in allp]
        bb = (min(xs), min(ys), max(xs), max(ys))
        ox = cx - (bb[0] + bb[2]) / 2 * s
        oy = top + bb[3] * s
        v = View(self, view, ox, oy, s, bb)
        if hidden:
            for pl in hid:
                self.add(v.path(pl, "hid"))
        for pl in vis:
            self.add(v.path(pl, "vis"))
        if label:
            self.text(cx, v.Y(bb[1]) + label_dy, label, 3.5, anchor="middle", weight="bold")
        return v

    def text(self, x, y, t, size=3.0, anchor="start", weight="normal", fill="#111", rot=0):
        t = t.replace("&", "&amp;").replace("<", "&lt;")
        tr = f' transform="rotate({rot} {x:.2f} {y:.2f})"' if rot else ""
        self.add(f'<text x="{x:.2f}" y="{y:.2f}" font-size="{size}" text-anchor="{anchor}" font-weight="{weight}" fill="{fill}"{tr}>{t}</text>')

    def note_block(self, x, y, lines, size=2.8, lh=4.2):
        for i, l in enumerate(lines):
            self.text(x, y + i * lh, l, size, weight="bold" if i == 0 else "normal")

    def svg(self):
        tb = self._title_block()
        body = "\n".join(self.items)
        return f'''<svg xmlns="http://www.w3.org/2000/svg" width="{self.W}mm" height="{self.H}mm" viewBox="0 0 {self.W} {self.H}" font-family="DejaVu Sans, Arial, sans-serif">
<style>
.vis{{fill:none;stroke:#111;stroke-width:0.35;stroke-linejoin:round;stroke-linecap:round}}
.hid{{fill:none;stroke:#777;stroke-width:0.18;stroke-dasharray:1.6 0.9}}
.dim{{fill:none;stroke:#0b6b84;stroke-width:0.18}}
.ctr{{fill:none;stroke:#0b6b84;stroke-width:0.15;stroke-dasharray:6 1 1 1}}
.frame{{fill:none;stroke:#111;stroke-width:0.6}}
.thin{{fill:none;stroke:#111;stroke-width:0.25}}
text{{dominant-baseline:alphabetic}}
.dt{{fill:#0b6b84}}
</style>
<rect x="0" y="0" width="{self.W}" height="{self.H}" fill="#fff"/>
<rect class="frame" x="10" y="10" width="{self.W - 20}" height="{self.H - 20}"/>
{body}
{tb}
</svg>'''

    def _title_block(self):
        x0, y0, w, h = self.W - 10 - 180, self.H - 10 - 36, 180, 36
        r = [f'<rect class="thin" x="{x0}" y="{y0}" width="{w}" height="{h}" fill="#fff"/>']
        r.append(f'<line class="thin" x1="{x0}" y1="{y0 + 14}" x2="{x0 + w}" y2="{y0 + 14}"/>')
        r.append(f'<line class="thin" x1="{x0}" y1="{y0 + 25}" x2="{x0 + w}" y2="{y0 + 25}"/>')
        for xx in (60, 105, 140):
            r.append(f'<line class="thin" x1="{x0 + xx}" y1="{y0 + 14}" x2="{x0 + xx}" y2="{y0 + h}"/>')

        def t(x, y, s, size=2.6, weight="normal", fill="#111"):
            s = s.replace("&", "&amp;")
            r.append(f'<text x="{x}" y="{y}" font-size="{size}" font-weight="{weight}" fill="{fill}">{s}</text>')

        t(x0 + 3, y0 + 6.5, "FLOODALERT", 4.6, "bold")
        t(x0 + 42, y0 + 6.5, self.title, 3.4, "bold")
        t(x0 + 3, y0 + 11.6, "ESP32 flood early-warning monitor · 3D prototype", 2.4, fill="#444")
        cells = [("PART", self.part), ("MATERIAL", self.material), ("SCALE", self.scale_note), ("SHEET", f"{self.number} / {self.of}")]
        xs = [0, 60, 105, 140]
        for (k, v), xx in zip(cells, xs):
            t(x0 + xx + 2, y0 + 17.8, k, 1.9, fill="#666")
            t(x0 + xx + 2, y0 + 22.4, v, 2.5, "bold")
        t(x0 + 2, y0 + 28.8, "Units mm · 3rd-angle projection · general tol. ±0.3 (FDM) · do not scale", 1.9, fill="#444")
        t(x0 + 2, y0 + 33.0, f"Rev {REV} · {DATE} · [PH] = photo estimate: measure the real part before production", 1.9, fill="#9a3412")
        t(x0 + 142, y0 + 28.8, "Generated from", 1.9, fill="#666")
        t(x0 + 142, y0 + 33.0, "cad/drawings.py", 1.9, "bold")
        # projection symbol
        return "\n".join(r)

    def save(self, name):
        p = os.path.join(OUT, name + ".svg")
        with open(p, "w") as f:
            f.write(self.svg())
        return p


class View:
    """Maps view coordinates (mm, y up) to sheet coordinates (mm, y down)."""

    def __init__(self, sheet, name, ox, oy, s, bb):
        self.sh, self.name, self.ox, self.oy, self.s, self.bb = sheet, name, ox, oy, s, bb

    def X(self, x):
        return self.ox + x * self.s

    def Y(self, y):
        return self.oy - y * self.s

    def pt(self, p3):
        u, v = to2d(p3, self.name)
        return u, v

    def path(self, pl, cls):
        d = "M" + " L".join(f"{self.X(x):.2f},{self.Y(y):.2f}" for x, y in pl)
        return f'<path class="{cls}" d="{d}"/>'

    # --- annotations (inputs in view coordinates)
    def hdim(self, x1, x2, y_at, y_line, txt=None, ph=False):
        """Horizontal dimension between x1 and x2; extension lines from y_at to y_line."""
        sh = self.sh
        X1, X2, Ya, Yl = self.X(x1), self.X(x2), self.Y(y_at), self.Y(y_line)
        sgn = 1 if Yl > Ya else -1
        sh.add(f'<path class="dim" d="M{X1:.2f},{Ya + sgn * 1.2:.2f} L{X1:.2f},{Yl + sgn * 1.5:.2f} M{X2:.2f},{Ya + sgn * 1.2:.2f} L{X2:.2f},{Yl + sgn * 1.5:.2f}"/>')
        self._arrowline(X1, Yl, X2, Yl)
        val = txt or f"{abs(x2 - x1):.1f}".rstrip("0").rstrip(".")
        sh.text((X1 + X2) / 2, Yl - 1.0, val + (" [PH]" if ph else ""), 2.9, "middle", fill="#0b6b84")

    def vdim(self, y1, y2, x_at, x_line, txt=None, ph=False):
        sh = self.sh
        Y1, Y2, Xa, Xl = self.Y(y1), self.Y(y2), self.X(x_at), self.X(x_line)
        sgn = 1 if Xl > Xa else -1
        sh.add(f'<path class="dim" d="M{Xa + sgn * 1.2:.2f},{Y1:.2f} L{Xl + sgn * 1.5:.2f},{Y1:.2f} M{Xa + sgn * 1.2:.2f},{Y2:.2f} L{Xl + sgn * 1.5:.2f},{Y2:.2f}"/>')
        self._arrowline(Xl, Y1, Xl, Y2)
        val = txt or f"{abs(y2 - y1):.1f}".rstrip("0").rstrip(".")
        sh.text(Xl - 1.0, (Y1 + Y2) / 2, val + (" [PH]" if ph else ""), 2.9, "middle", fill="#0b6b84", rot=-90)

    def _arrowline(self, x1, y1, x2, y2):
        import math
        sh = self.sh
        sh.add(f'<path class="dim" d="M{x1:.2f},{y1:.2f} L{x2:.2f},{y2:.2f}"/>')
        L = math.hypot(x2 - x1, y2 - y1) or 1
        ux, uy = (x2 - x1) / L, (y2 - y1) / L
        for (px, py, sx) in ((x1, y1, 1), (x2, y2, -1)):
            a = 2.2
            b = 0.7
            p1 = (px + sx * ux * a - uy * b, py + sx * uy * a + ux * b)
            p2 = (px + sx * ux * a + uy * b, py + sx * uy * a - ux * b)
            sh.add(f'<path d="M{px:.2f},{py:.2f} L{p1[0]:.2f},{p1[1]:.2f} L{p2[0]:.2f},{p2[1]:.2f} Z" fill="#0b6b84"/>')

    def leader(self, x, y, tx, ty, txt, anchor="start"):
        """Leader from a feature at view (x, y) to a label at SHEET (tx, ty)."""
        sh = self.sh
        X, Y = self.X(x), self.Y(y)
        sh.add(f'<path class="dim" d="M{X:.2f},{Y:.2f} L{tx:.2f},{ty:.2f} L{tx + (14 if anchor == "start" else -14):.2f},{ty:.2f}"/>')
        sh.add(f'<circle cx="{X:.2f}" cy="{Y:.2f}" r="0.6" fill="#0b6b84"/>')
        for i, line in enumerate(txt.split("\n")):
            sh.text(tx + (1 if anchor == "start" else -1), ty - 1.0 + i * 3.6, line, 2.7, anchor, fill="#0b6b84")

    def center(self, x, y, r=4):
        X, Y = self.X(x), self.Y(y)
        rr = r * self.s
        self.sh.add(f'<path class="ctr" d="M{X - rr:.2f},{Y:.2f} L{X + rr:.2f},{Y:.2f} M{X:.2f},{Y - rr:.2f} L{X:.2f},{Y + rr:.2f}"/>')


def fmt(v):
    return f"{v:.1f}".rstrip("0").rstrip(".")


# ================================================================ SHEETS
def sheet_ga(n, N):
    """General arrangement: front, right, bottom of the closed product."""
    sh = Sheet("General arrangement", n, N, "Assembly FA-000", "ASA / PETG", "1:1")
    prod = P.cover().union(P.base()).union(P.cable_gland())
    l1x, l1z = P.LED_PTS[0]
    fv = sh.view(prod, "front", 105, 30, 1.0, "FRONT", label_dy=8)
    fv.hdim(-W / 2, W / 2, 0, -10)
    fv.vdim(0, H, -W / 2, -W / 2 - 12)
    fv.hdim(LCD_CENTER_X - LCD_WINDOW[0] / 2, LCD_CENTER_X + LCD_WINDOW[0] / 2, LCD_CENTER_Z + LCD_WINDOW[1] / 2, H + 7, f"window {fmt(LCD_WINDOW[0])} × {fmt(LCD_WINDOW[1])}")
    fv.vdim(0, l1z, W / 2, W / 2 + 10, f"L1 LED {fmt(l1z)}", ph=True)
    fv.vdim(0, LCD_CENTER_Z, W / 2, W / 2 + 20, f"LCD centre {fmt(LCD_CENTER_Z)}")
    rv = sh.view(prod, "right", 252, 30, 1.0, "RIGHT", label_dy=8)
    rv.hdim(0, D, H, H + 16)
    rv.hdim(0, SPLIT_Y, H, H + 7, f"cover {fmt(SPLIT_Y)}")
    rv.hdim(SPLIT_Y, D, H, H + 7, f"base {fmt(D - SPLIT_Y)}")
    rv.leader(P.GLAND_Y, -12, 296, 168, "PG7 gland\n(cable ø3–6.5)")
    bv = sh.view(prod, "bottom", 105, 180, 1.0, None)
    sh.text(105, 280, "BOTTOM", 3.5, "middle", "bold")
    bv.hdim(-W / 2, GLAND_X, -P.GLAND_Y, -D - 8, f"{fmt(GLAND_X + W / 2)}")
    bv.hdim(-W / 2, P.ESP_X, -P.GLAND_Y, -D - 16, f"{fmt(P.ESP_X + W / 2)}")
    bv.vdim(0, -P.GLAND_Y, -W / 2, -W / 2 - 10, fmt(P.GLAND_Y))
    bv.leader(-4, -(SPLIT_Y + 9), 192, 214, f"{VENT_N} vent slots {fmt(VENT_SLOT[0])} × {fmt(VENT_SLOT[1])}")
    bv.leader(P.ESP_X, -P.USB_Y, 192, 236, f"USB-C slot {fmt(USB_SLOT[0])} × {fmt(USB_SLOT[1])}")
    sh.note_block(300, 36, [
        "NOTES",
        f"1. Overall {fmt(W)} × {fmt(H)} × {fmt(D)} mm (W × H × D).",
        "2. Rev B layout follows the team's DIY model: LCD left,",
        "   LED column right (L1 bottom … L4 top), buzzer below.",
        "3. All openings face down; 3 mm labyrinth tongue at the",
        "   parting line. Splash-resistant by design only —",
        "   NOT IP-rated, not tested.",
        "4. Cover is removable; LCD + indicator board stay on it,",
        "   ESP32 stays on the base.",
        f"5. Wall {fmt(T_WALL)}, front {fmt(T_FRONT)}, back {fmt(T_BACK)} mm. ASA or PETG.",
        f"6. 4 × M3 × {fmt(SCREW_LEN)} socket head, through ø{fmt(SCREW_CLR)}, cbore",
        f"   ø{fmt(SCREW_HEAD_D)} × {fmt(SCREW_HEAD_H)}, into heat-set inserts.",
        "7. Buzzer grille: 13 × ø1.5 holes, hex pattern.",
        "8. LED column and buzzer follow the existing hand-",
        "   etched board [PH]: measure, update params.py.",
        "9. Wall mount: 2 keyholes + 2 anti-lift screws (sheet 3).",
    ], size=2.6, lh=3.9)
    return sh.save(f"{n:02d}_general_arrangement")


def sheet_cover(n, N):
    sh = Sheet("Front cover", n, N, "FA-100 cover", "ASA / PETG black", "1:1")
    cov = P.cover()
    leds = P.LED_PTS
    fv = sh.view(cov, "front", 100, 45, 1.0, "FRONT (outside)", hidden=False, label_dy=20)
    for x, z in leds:
        fv.center(x, z, 4)
    fv.vdim(0, leds[0][1], W / 2, W / 2 + 8, fmt(leds[0][1]), ph=True)
    for i in range(3):
        fv.vdim(leds[i][1], leds[i + 1][1], W / 2, W / 2 + 8, fmt(leds[i + 1][1] - leds[i][1]), ph=True)
    fv.hdim(leds[0][0], W / 2, leds[0][1], -10, fmt(W / 2 - leds[0][0]), ph=True)
    fv.hdim(-W / 2, LCD_CENTER_X, LCD_CENTER_Z, -10, fmt(LCD_CENTER_X + W / 2))
    fv.vdim(0, LCD_CENTER_Z, LCD_CENTER_X - LCD_WINDOW[0] / 2, -W / 2 + 10, fmt(LCD_CENTER_Z))
    fv.hdim(-W / 2, -W / 2 + BOSS_INSET, H - BOSS_INSET, H + 7, fmt(BOSS_INSET))
    fv.hdim(-W / 2 + BOSS_INSET, W / 2 - BOSS_INSET, H - BOSS_INSET, H + 14, fmt(W - 2 * BOSS_INSET))
    fv.vdim(BOSS_INSET, H - BOSS_INSET, -W / 2 + BOSS_INSET, -W / 2 - 9, fmt(H - 2 * BOSS_INSET))
    fv.leader(leds[3][0], leds[3][1], 150, 30, f"4 × ø{fmt(LED_D + 0.4)} LED windows")
    fv.leader(P.BUZ_X, P.BUZ_Z, 150, 196, "buzzer grille 13 × ø1.5")
    fv.leader(LCD_CENTER_X + LCD_WINDOW[0] / 2, LCD_CENTER_Z + 5, 70, 196, f"window {fmt(LCD_WINDOW[0])} × {fmt(LCD_WINDOW[1])}, chamfer {fmt(LCD_WINDOW_CHAMFER)} × 45°")
    fv.leader(LCD_CENTER_X - 20, TITLE_Z, 20, 30, "labels engraved 0.6 deep (white inlay / paint)")
    iv = sh.view(cov, "rear", 300, 45, 1.0, "INSIDE (from the wall side)", hidden=False, label_dy=20)
    for x, z in P.LCD_HOLE_PTS:
        iv.center(-x, z, 5)
    xs = [-x for x, _ in P.LCD_HOLE_PTS]
    zs = [z for _, z in P.LCD_HOLE_PTS]
    iv.hdim(min(xs), max(xs), max(zs), H + 8, f"LCD {fmt(LCD_HOLES[0])}")
    iv.vdim(min(zs), max(zs), max(xs), W / 2 + 10, fmt(LCD_HOLES[1]))
    iv.leader(-P.LCD_HOLE_PTS[0][0], P.LCD_HOLE_PTS[0][1], 322, 196, f"4 × LCD stand-off ø6, pilot ø2.2 (M2.5 × 6), length {fmt(P.LCD_PCB_Y0 - T_FRONT)}")
    bx = sorted({round(x, 2) for x, _ in P.IB_CLAMP_BOSS})
    bz = sorted({round(z, 2) for _, z in P.IB_CLAMP_BOSS})
    iv.hdim(-bx[1], -bx[0], bz[0], -10, f"clamp bosses {fmt(bx[1] - bx[0])}")
    iv.vdim(bz[0], bz[1], -bx[0], -W / 2 - 10, fmt(bz[1] - bz[0]), ph=True)
    sh.note_block(20, 222, [
        "NOTES",
        f"1. Print face-down (front on the bed): engraved labels and the {fmt(LCD_WINDOW_CHAMFER)} mm window chamfer print cleanly.",
        "2. Labels: 0.6 mm engraving, filled by a white inlay (exports/stl/cover_inlay_labels_white.stl) or paint.",
        "3. Optional 1.5 mm clear PC/acrylic lens glued in the pocket behind the window (splash shield).",
        "4. LED column and buzzer grille follow the EXISTING board, mounted turned 90° as on the DIY model [PH] — verify before printing.",
    ], size=2.6, lh=3.8)
    return sh.save(f"{n:02d}_front_cover")


def sheet_base(n, N):
    sh = Sheet("Rear base", n, N, "FA-200 base", "ASA / PETG charcoal", "1:1")
    base = P.base()
    rv = sh.view(base, "rear", 100, 45, 1.0, "REAR (wall side)", hidden=False, label_dy=20)
    for sx in (-1, 1):
        rv.center(-sx * KEYHOLE_X, KEYHOLE_Z, 6)
        rv.center(-sx * KEYHOLE_X, ANCHOR_Z, 5)
    rv.hdim(-KEYHOLE_X, KEYHOLE_X, KEYHOLE_Z + 9, H + 8, f"keyholes {fmt(2 * KEYHOLE_X)}")
    rv.vdim(0, KEYHOLE_Z, KEYHOLE_X, W / 2 + 10, fmt(KEYHOLE_Z))
    rv.vdim(0, ANCHOR_Z, -KEYHOLE_X, -W / 2 - 10, fmt(ANCHOR_Z))
    rv.hdim(-W / 2, W / 2, 0, -10)
    rv.leader(-KEYHOLE_X, KEYHOLE_Z, 22, 28, f"2 × keyhole ø{fmt(KEYHOLE_HEAD)} / {fmt(KEYHOLE_SHANK)}, slide 9 mm, Ø4 pan-head screw")
    rv.leader(KEYHOLE_X, ANCHOR_Z, 148, 205, "2 × ø4.5 anti-lift screw")
    fv = sh.view(base, "front", 295, 45, 1.0, "INSIDE (cover removed)", hidden=False, label_dy=20)
    hx = sorted({x for x, _ in P.ESP_HOLE_PTS})
    hz = sorted({z for _, z in P.ESP_HOLE_PTS})
    for x, z in P.ESP_HOLE_PTS:
        fv.center(x, z, 4)
    fv.hdim(hx[0], hx[1], hz[1], H + 8, f"ESP32 {fmt(ESP_HOLES[1])}")
    fv.vdim(hz[0], hz[1], hx[1], W / 2 + 10, fmt(ESP_HOLES[0]))
    fv.hdim(0, P.ESP_X, hz[0], -10, f"{fmt(P.ESP_X)} from centre")
    fv.vdim(0, hz[0], hx[1], W / 2 + 20, fmt(hz[0]))
    fv.leader(hx[0], hz[1], 218, 28, f"4 × ESP32 stand-off ø{fmt(ESP_STANDOFF_D)} × {fmt(ESP_STANDOFF)}, pilot ø2.2 (M2.5 self-tap) [DS: verify pitch]")
    fv.leader(-W / 2 + BOSS_INSET, BOSS_INSET, 232, 205, f"4 × M3 heat-set insert ø{fmt(INSERT_D)} ↧{fmt(INSERT_L)}")
    fv.leader(GLAND_X, 4, 300, 214, f"PG7 hole ø{fmt(GLAND_HOLE)}")
    sh.note_block(20, 225, [
        "NOTES",
        "1. Print back-plate down; keyhole channels and tongue need no supports.",
        f"2. Tongue {fmt(LIP_T)} × {fmt(LIP_H)} mm fits inside the cover walls with {fmt(LIP_CLR)} mm clearance per side.",
        "3. Optional 1.5 mm EPDM/silicone cord in the parting line — improves splash resistance, not an IP rating.",
        "4. ESP32 hole pitch varies between DevKit clones: measure your board and update ESP_HOLES.",
    ], size=2.6, lh=3.8)
    return sh.save(f"{n:02d}_rear_base")


def sheet_sensor(n, N):
    sh = Sheet("Water-level sensor", n, N, "FA-300 sensor kit", "FR-4 + ASA / PETG", "1:1 (rail 1:2)")
    pcb = cq.Workplane().add([wp.val() for wp, _ in P.sensor_pcb().values()]).combine()
    w, L, t = SENS_PCB
    pv = sh.view(pcb, "front", 50, 62, 1.0, "SENSOR PCB (copper side)", hidden=False)
    bottom = -L
    for i, end in enumerate(SENS_TRACE_END):
        lv = SENS_LEVEL_OF_TRACE[i]
        if lv == 0:
            continue
        pv.vdim(bottom, -end, w / 2, w / 2 + 8 + (lv - 1) * 9, f"L{lv} {fmt(L - end)}", ph=True)
    pv.hdim(-w / 2, w / 2, 0, 8)
    pv.vdim(bottom, 0, -w / 2, -w / 2 - 9)
    for xl in SENS_TRACE_X:
        pv.center(-w / 2 + xl, -SENS_PAD_FROM_TOP, 2)
    pv.leader(-w / 2 + SENS_TRACE_X[4], -SENS_TRACE_END[4], 22, 196, "COM (brown) runs full length")
    sh.text(20, 30, "Alarm heights = electrode tip above the board's bottom edge.", 2.8, weight="bold")
    sh.text(20, 34.5, f"Set the height on the rail so the L1 tip sits at a known datum (installation scene: channel floor + 60 mm → board bottom edge at + {fmt(60 - (SENS_PCB[1] - SENS_TRACE_END[0]))} mm).", 2.6)
    hg = P.sensor_head().union(P.sensor_guard())
    hv = sh.view(hg, "front", 170, 48, 1.0, "HEAD + GUARD (front)")
    hv.hdim(-HEAD[0] / 2, HEAD[0] / 2, P.HEAD_Z1, P.HEAD_Z1 + 18)
    hv.vdim(P.HEAD_Z0, P.HEAD_Z1, -HEAD[0] / 2, -HEAD[0] / 2 - 12)
    hv.vdim(P.HEAD_Z0 - GUARD_LEN, P.HEAD_Z0, -HEAD[0] / 2, -HEAD[0] / 2 - 12)
    hv.leader(0, P.HEAD_Z1 + 8, 200, 40, f"cable boss, bore ø{fmt(CABLE_D + 0.4)}\nstrain-relief ribs")
    hv.leader(HEAD[0] / 2 - 4, P.HEAD_Z0 - 40, 200, 205, f"slots {fmt(GUARD_SLOT[1] + 4)} × {fmt(GUARD_SLOT[0])}\nopen bottom (water + debris)")
    sv = sh.view(hg, "right", 245, 48, 1.0, "SIDE", hidden=False, label_dy=20)
    sv.hdim(P.HEAD_Y0, P.HEAD_Y1, P.HEAD_Z0 - GUARD_LEN, P.HEAD_Z0 - GUARD_LEN - 8)
    sv.leader(P.HEAD_Y1 - 2, P.HEAD_Z0 + 8, 262, 60, "M4 ear → rail slot")
    rail, _ = P.sensor_rail()
    rvv = sh.view(rail, "front", 335, 50, 0.5, "MOUNTING RAIL 1:2", hidden=False)
    z1 = P.HEAD_Z1 + 40
    rvv.hdim(-RAIL[0] / 2, RAIL[0] / 2, z1, z1 + 18)
    rvv.vdim(z1 - RAIL[1], z1, RAIL[0] / 2, RAIL[0] / 2 + 14)
    rvv.leader(P.EAR_X, z1 - 60, 362, 110, f"2 × slot {fmt(RAIL_SLOT_W)} wide\n±{fmt((RAIL[1] - 45 - 15) / 2 - 20)} mm height adjust")
    rvv.leader(0, z1 - 7, 362, 36, "2 × ø5 wall anchors\n+ 8 mm spacers")
    sh.note_block(270, 196, [
        "NOTES",
        "1. Sensor PCB is the EXISTING hand-etched board; all trace",
        "   positions are photo estimates [PH] (no scale in the photo).",
        "2. Head: fill with 2-part epoxy or neutral-cure silicone after",
        "   soldering the 5-core cable; covers all solder joints.",
        "3. Rail: 3 mm aluminium/stainless (laser cut) or printed 5 mm.",
    ], size=2.6, lh=3.8)
    return sh.save(f"{n:02d}_sensor")


def main():
    sheets = [sheet_ga, sheet_cover, sheet_base, sheet_sensor]
    paths = [f(i + 1, len(sheets)) for i, f in enumerate(sheets)]
    for p in paths:
        print("wrote", os.path.relpath(p, ROOT))
    # combined PDF via Chromium (one A3 page per sheet)
    html = os.path.join(OUT, "_print.html")
    with open(html, "w") as f:
        f.write("<html><head><style>@page{size:420mm 297mm;margin:0}body{margin:0}img{width:420mm;height:297mm;display:block;page-break-after:always}</style></head><body>")
        for p in paths:
            f.write(f'<img src="{os.path.basename(p)}">')
        f.write("</body></html>")
    js = f"""
const {{ chromium }} = require('playwright');
(async () => {{ const b = await chromium.launch(); const p = await b.newPage();
 await p.goto('file://{html}'); await p.waitForTimeout(500);
 await p.pdf({{ path: '{os.path.join(OUT, "FLOODALERT_drawings.pdf")}', width: '420mm', height: '297mm', printBackground: true }});
 for (const n of {[os.path.basename(x) for x in paths]!r}) {{
   const q = await b.newPage({{ viewport: {{ width: 1587, height: 1123 }}, deviceScaleFactor: 2 }});
   await q.goto('file://{OUT}/' + n); await q.screenshot({{ path: '{OUT}/' + n.replace('.svg', '.png') }}); await q.close(); }}
 await b.close(); }})();
"""
    subprocess.run(["node", "-e", js], check=True, cwd=os.path.join(ROOT, "render"))
    os.remove(html)
    print("wrote drawings/FLOODALERT_drawings.pdf + PNG previews")


if __name__ == "__main__":
    main()
