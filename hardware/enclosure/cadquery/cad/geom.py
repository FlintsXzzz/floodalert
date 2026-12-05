"""Small geometry helpers on top of CadQuery. All coordinates are global (see params.py)."""
import math

import cadquery as cq

V = cq.Vector


def wrap(shape) -> cq.Workplane:
    return cq.Workplane("XY").newObject([shape])


def box(x0, x1, y0, y1, z0, z1) -> cq.Workplane:
    return cq.Workplane("XY").box(x1 - x0, y1 - y0, z1 - z0, centered=False).translate((x0, y0, z0))


def rbox(cx, y0, z0, w, d, h, r, axis="|Y") -> cq.Workplane:
    """Box centred on X, starting at y0/z0, edges parallel to `axis` rounded
    (default |Y: rounded corners as seen from the front)."""
    b = cq.Workplane("XY").box(w, d, h, centered=(True, False, False))
    if r > 0:
        b = b.edges(axis).fillet(r)
    return b.translate((cx, y0, z0))


def cyl(d, p0, p1) -> cq.Workplane:
    a, b = V(*p0), V(*p1)
    return wrap(cq.Solid.makeCylinder(d / 2, (b - a).Length, a, (b - a).normalized()))


def cylY(x, z, y0, y1, d):
    return cyl(d, (x, y0, z), (x, y1, z))


def cylZ(x, y, z0, z1, d):
    return cyl(d, (x, y, z0), (x, y, z1))


def cylX(y, z, x0, x1, d):
    return cyl(d, (x0, y, z), (x1, y, z))


def sphere(d, p) -> cq.Workplane:
    return wrap(cq.Solid.makeSphere(d / 2, V(*p), angleDegrees1=-90, angleDegrees2=90))


def tube(points, d) -> cq.Workplane:
    """Cable / wire: smooth spline swept with a circle."""
    pts = [V(*p) for p in points]
    path = cq.Wire.assembleEdges([cq.Edge.makeSpline(pts)])
    t0 = (pts[1] - pts[0]).normalized()
    circ = cq.Wire.makeCircle(d / 2, pts[0], t0)
    solid = cq.Solid.sweep(circ, [], path, makeSolid=True, isFrenet=False, mode=None, transitionMode="right")
    return wrap(solid)


def text_front(txt, size, x, z, depth, y=0.0, kind="regular", halign="center", font="DejaVu Sans"):
    """Text solid on a face whose outward normal is −Y (the front), extruded +Y by depth."""
    pl = cq.Plane(origin=(x, y, z), xDir=(1, 0, 0), normal=(0, -1, 0))
    return cq.Workplane(pl).text(txt, size, -depth, kind=kind, font=font, halign=halign, valign="center", combine=False)


def text_on(txt, size, origin, xdir, normal, depth, kind="regular", font="DejaVu Sans"):
    """Generic: text on a plane, extruded INTO the face (against the normal)."""
    pl = cq.Plane(origin=origin, xDir=xdir, normal=normal)
    return cq.Workplane(pl).text(txt, size, -depth, kind=kind, font=font, halign="center", valign="center", combine=False)


def union_all(parts):
    parts = [p for p in parts if p is not None]
    out = parts[0]
    for p in parts[1:]:
        out = out.union(p)
    return out


def hex_points(cx, cz, radius, pitch):
    pts = []
    rows = int(radius / (pitch * math.sqrt(3) / 2)) + 1
    for r in range(-rows, rows + 1):
        zz = r * pitch * math.sqrt(3) / 2
        off = (pitch / 2) if r % 2 else 0
        for c in range(-rows - 1, rows + 2):
            xx = c * pitch + off
            if xx * xx + zz * zz <= radius * radius:
                pts.append((cx + xx, cz + zz))
    return pts
