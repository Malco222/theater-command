"""The light tanks the smaller armies really drove: the T-26, the LT vz. 38 and the Renault R35.

About fifty countries have no tank of their own in the game and borrowed one invented light tank. These are the three
real ones most of them had: each serves many armies, so each is built for the mark `_` (the game paints the owner's
coat, its second colour and its mark on her, as it does on tanks_any.light_tank).

Every shape is our own mesh, made from numbers here. The lengths, widths, heights, wheel and track sizes are the
published ones of each type (named in each builder); what lies between them is laid out from general knowledge of the
machines. Nothing is traced or taken from any other model.
"""

import math

import bpy  # noqa: F401  (first: it puts bmesh on the path)
import bmesh
from mathutils import Vector

from motorpool import LEFT, RIGHT, SIDES, X, Y, Z, outline, round_plan
from tanks_any import turn_to
from tanks_ger import coat
from works import Works


def heads(v, a, b, facing, every=0.12, r=0.0115, part=None):
    """A row of round rivet heads from a to b on a plate that faces `facing`."""
    if not v.fine:
        return
    a, b, f = Vector(a), Vector(b), Vector(facing).normalized()
    n = max(1, int(round((b - a).length / every)))
    for i in range(n + 1):
        v.lathe(a.lerp(b, i / n), f, [(r * 0.62, 0.0), (r * 0.45, r * 0.64), (-0.001, r)], "upper", 6, part=part)


def nut_ring(v, at, facing, ring_r, count, r=0.012, part=None):
    v.bolts(at, facing, ring_r, count, r=r, high=0.008, part=part)


def curled_guard(v, line, y0, y1, thick=0.012):
    """The end of a track guard: a sheet bent smoothly down along `line` (x, z points of its middle, going outward)."""
    pts = [Vector((x, z)) for x, z in (line if v.fine else line[::2] + ([line[-1]] if len(line) % 2 == 0 else []))]
    rows = []
    for i, p in enumerate(pts):
        d = (pts[min(i + 1, len(pts) - 1)] - pts[max(i - 1, 0)]).normalized()
        n = Vector((-d.y, d.x)) * (1.0 if d.x > 0 else -1.0) * (thick / 2)
        rows.append((p + n, p - n))
    bm = bmesh.new()
    rings = [[bm.verts.new((q.x, y, q.y)) for q, y in ((a, y0), (a, y1), (b, y1), (b, y0))] for a, b in rows]
    for r0, r1 in zip(rings, rings[1:]):
        for k in range(4):
            bm.faces.new((r0[k], r0[(k + 1) % 4], r1[(k + 1) % 4], r1[k]))
    bm.faces.new(rings[0])
    bm.faces.new(rings[-1][::-1])
    v.put(bm, "upper", 0.0)


def rim_bolts(v, part, x, y, z, s, h, r, count=12):
    """The ring of bolts that holds a sprocket's toothed rim on her drum, on a low step of its own."""
    v.use(part)
    out = Y * s
    c = Vector((x, y, z)) + out * h
    v.lathe(c, out, [(0.010, r - 0.026), (0.010, r + 0.022), (0.0, r + 0.026), (0.0, r - 0.030)], "upper", v.n(30, 10))
    nut_ring(v, c + out * 0.010, out, r, count, r=0.010, part=part)


def bustled_drum(v, x0, y0, z0, z1, R, open_at, back, floor, part, bevel=0.018, facets=60):
    """An upright rolled drum whose sides run straight back from the points `open_at` degrees round from the front into
    a box behind (a wireless bustle) with rounded corners: one shell, one roof. `back`: (x, half-width, corner radius)
    of the box's back wall; `floor`: (height where its floor leaves the drum, how much it climbs in a metre)."""
    facets = v.n(facets, 16)
    a = math.radians(open_at)
    front = [(R * math.cos(t), R * math.sin(t)) for t in (-a + 2 * a * k / (facets * 2 // 3) for k in range(facets * 2 // 3 + 1))]
    drum = [(R * math.cos(t), R * math.sin(t)) for t in (a + (2 * math.pi - 2 * a) * k / (facets // 3) for k in range(1, facets // 3))]
    xb, wb, rb = back
    corners = round_plan([front[-1] + (0.0,), (xb, wb, rb), (xb, -wb, rb), front[0] + (0.0,)], 0.0, 5 if v.fine else 1)
    box = corners[1:-1]
    fl = lambda x: z0 + floor[0] + (front[0][0] - x) * floor[1]            # noqa: E731
    bm = bmesh.new()
    at = lambda p, z: bm.verts.new((x0 + p[0], y0 + p[1], z))              # noqa: E731
    f_lo, f_mid, f_hi = [at(p, z0) for p in front], [at(p, fl(front[0][0])) for p in front], [at(p, z1) for p in front]
    d_lo, d_mid = [at(p, z0) for p in drum], [at(p, fl(p[0])) for p in drum]
    b_mid, b_hi = [at(p, fl(p[0])) for p in box], [at(p, z1) for p in box]
    for lo, hi in ((f_lo, f_mid), (f_mid, f_hi), ([f_lo[-1]] + d_lo + [f_lo[0]], [f_mid[-1]] + d_mid + [f_mid[0]]), ([f_mid[-1]] + b_mid + [f_mid[0]], [f_hi[-1]] + b_hi + [f_hi[0]])):
        for k in range(len(lo) - 1):
            bm.faces.new((lo[k], lo[k + 1], hi[k + 1], hi[k]))
    bm.faces.new(f_hi + b_hi)
    bm.faces.new((f_lo + d_lo)[::-1])
    bm.faces.new([f_mid[-1]] + b_mid + [f_mid[0]] + d_mid[::-1])
    v.put(bm, coat, bevel, 2, 24.0, part=part)
    return front, box


def vickers_bogie(v, xs, s, ty, wz, y_hull, fine):
    """One bogie of the Vickers six-tonner and all her children: a cast box on a stub axle out of the hull's side, over
    two pairs of small twin wheels. One pair hangs from the box's own arm; the other from two packs of quarter leaf
    springs clamped in the box. Each pair rocks on a short balance beam that runs between its wheels' two discs."""
    xa, xb = (xs[0] + xs[1]) / 2, (xs[2] + xs[3]) / 2
    xm = (xa + xb) / 2 + 0.05
    t = 0.022                                                   # half the beams' thickness: they fit between the wheels' discs
    v.use("vehicle")
    if fine:
        v.rod((xm, y_hull, 0.46), (xm, s * (ty + 0.05), 0.46), 0.075, "shade", 14)
    lo, hi = sorted((s * (ty - 0.075), s * (ty + 0.075)))
    v.extrude([(xm - 0.13, 0.42), (xm - 0.05, 0.36), (xm + 0.08, 0.36), (xm + 0.15, 0.43), (xm + 0.13, 0.56), (xm + 0.04, 0.60), (xm - 0.09, 0.58)], lo, hi, "upper", bevel=0.012, segs=2)
    if not fine:
        v.slab((xa, s * ty - 0.03, 0.30), (xb, s * ty + 0.03, 0.46), "shade")
        return
    v.lathe((xm, s * (ty + 0.075), 0.46), Y * s, [(0.035, 0.0), (0.03, 0.035), (0.012, 0.055), (0.0, 0.058)], "upper", 14)
    nut_ring(v, (xm, s * (ty + 0.075), 0.46), Y * s, 0.075, 6, r=0.010)
    for w0, w1, xp in ((xs[0], xs[1], xa), (xs[2], xs[3], xb)):    # the balance beams, and the wheels' axles through their ends
        v.extrude([(w0 - 0.035, wz - 0.03), (w0 + 0.035, wz - 0.035), (xp, wz + 0.045), (w1 - 0.035, wz - 0.035), (w1 + 0.035, wz - 0.03), (w1 + 0.03, wz + 0.04), (xp + 0.06, wz + 0.15),
                   (xp - 0.06, wz + 0.15), (w0 - 0.03, wz + 0.04)], s * ty - t, s * ty + t, "upper", bevel=0.005)
        v.rod((xp, s * ty - 0.05, wz + 0.11), (xp, s * ty + 0.05, wz + 0.11), 0.028, "steel", 10)
    v.extrude([(xm + 0.06, 0.40), (xm + 0.06, 0.52), (xb - 0.01, wz + 0.155), (xb + 0.04, wz + 0.10), (xb - 0.03, wz + 0.075)], s * ty - 0.035, s * ty + 0.035, "upper", bevel=0.008)     # the box's own arm
    for y in (-0.036, 0.036):                                       # the two packs of leaves, six in each, the longest at the bottom
        for j in range(6):
            a, b = Vector((xm - 0.07, s * ty + y, 0.40 + j * 0.0155)), Vector((xa + j * 0.043, s * ty + y, wz + 0.145 + j * 0.0155 + j * 0.0065))
            d = b - a
            v.box((d.length, 0.058, 0.012), (a + b) / 2, "shade", 0.0, turn=turn_to(d, Vector((-d.z, 0, d.x)) * (1.0 if d.x > 0 else -1.0)))
    v.slab((xm - 0.17, s * ty - 0.072, 0.385), (xm - 0.135, s * ty + 0.072, 0.525), "upper", 0.006)              # the clamp round them
    v.rod((xa, s * ty - 0.07, wz + 0.13), (xa, s * ty + 0.07, wz + 0.13), 0.026, "upper", 10)


def t26(fine=True, tag="_"):
    """T-26 model 1933, the child of the Vickers six-ton tank: 4.65 m long, 2.44 m wide, 2.24 m high, 0.38 m clear of the
    ground, 9.4 tonnes. Eight twin wheels a side of 0.30 m, four return rollers of 0.254 m, tracks 0.26 m wide with
    108 links of 0.09 m; the drive at the front, the flat engine lying low at the back. (Measures: the type's published
    data.) What tells her from across a field: a drum of a turret with its bustle, set over to the left of a small
    riveted hull; the driver's box standing out ahead on the right; two rows of little wheels under four rollers."""
    v = Works("T26", "T-26 light tank", "tank", tag, fine)
    v.root(hull_pivot=(0.0, 0.0, 0.62))
    hw, bw, zg, zr = 0.70, 0.86, 1.00, 1.50          # half the tub between the tracks, half the fighting box; the guards; the box's roof

    # ---- the hull: a narrow tub with a bolted nose, a long low cover over the gearbox, the fighting box with the driver's
    # ---- own box standing out ahead of it on the right, and the engine's room, lower and narrower, behind -----------------
    v.hull([(x, hw, z) for x, z in [(-2.06, 0.60), (-1.90, 0.42), (-1.70, 0.38), (1.62, 0.38), (1.86, 0.44), (2.02, 0.56), (2.10, 0.72), (2.08, 0.90), (1.66, zg), (-2.08, zg)]], coat, bevel=0.012)
    v.hull([(2.08, hw, 0.895), (1.00, hw, 1.17), (1.00, hw, 0.90)], coat, bevel=0.010)
    v.hull([(1.02, bw, zg), (0.99, bw, zr), (-0.78, bw, zr), (-0.80, bw, zg)], coat, bevel=0.012)
    xd, yd0, yd1 = 1.34, -0.80, 0.05                 # the driver's box: its front plate, its right and left sides
    v.hull([(xd, yd0, 0.99), (xd, yd1, 0.99), (xd - 0.035, yd0, zr - 0.02), (xd - 0.035, yd1, zr - 0.02), (0.90, yd0, 0.99), (0.90, yd1, 0.99), (0.90, yd0, zr + 0.001), (0.90, yd1, zr + 0.001)], coat, bevel=0.012, both=False)
    v.hull([(-0.76, hw, zg), (-0.76, hw - 0.02, 1.38), (-2.00, hw - 0.04, 1.27), (-2.10, hw, zg)], coat, bevel=0.012)
    gl = Vector((1.00 - 2.08, 0, 1.17 - 0.895)).normalized()        # up the gearbox cover
    gn = Vector((gl.z, 0, -gl.x))
    dk = Vector((-2.00 + 0.76, 0, 1.27 - 1.38)).normalized()        # back along the engine deck
    dn = Vector((dk.z, 0, -dk.x))
    fn = Vector((0.49, 0, 0.035)).normalized()                      # the way the driver's plate looks
    fu = Vector((-0.035, 0, 0.49)).normalized()
    g_at = lambda u, y: Vector((2.08, y, 0.895)) + gl * u + gn * 0.002          # noqa: E731
    d_at = lambda u, y: Vector((-0.76, y, 1.38)) + dk * u + dn * 0.002          # noqa: E731
    f_at = lambda z, y: Vector((xd, y, 0.99)) + fu * (z - 0.99) + fn * 0.002    # noqa: E731
    yd = (yd0 + yd1) / 2
    # the driver's way in: an upper flap with his slit, hung at its top, and a lower door on side hinges
    v.hatch_rect("hatch_driver", "hull", f_at(1.375, yd), (0.17, 0.56), fn, fu, hinge="front", opens=100.0, thick=0.022, handle=False)
    v.visor(f_at(1.385, yd) + fn * 0.020, fn, 0.26, 0.085, 0.028, part="hatch_driver", brow=False)
    v.use("hull")
    v.box((0.19, 0.60, 0.018), f_at(1.19, yd) + fn * 0.009, "upper", 0.006, turn=turn_to(fu, fn))
    if fine:
        for z in (1.13, 1.25):
            v.rod(f_at(z - 0.03, yd1 - 0.09) + fn * 0.012, f_at(z + 0.03, yd1 - 0.09) + fn * 0.012, 0.014, "upper", 8)
        v.handle(f_at(1.19, yd - 0.19) + fn * 0.018, f_at(1.19, yd - 0.09) + fn * 0.018, fn, 0.007, 0.032, "steel")
    # the gearbox cover's two inspection lids, the bolted joint of the nose, hooks, the one big lamp and the horn beside it
    for s, u, wide in ((LEFT, 0.42, 0.44), (RIGHT, 0.36, 0.40)):
        v.box((0.32, wide, 0.016), g_at(u, s * 0.33) + gn * 0.008, "upper", 0.005, turn=turn_to(gl, gn))
        if fine:
            for du in (-0.13, 0.13):
                for dy in (-0.16, 0.16):
                    v.bolt(g_at(u + du, s * 0.33 + dy) + gn * 0.016, gn, 0.012)
            for dy in (-0.11, 0.11):
                v.hinge(g_at(u + 0.165, s * 0.33 + dy - 0.04) + gn * 0.014, g_at(u + 0.165, s * 0.33 + dy + 0.04) + gn * 0.014, 0.011)
            v.handle(g_at(u - 0.05, s * 0.33 - 0.05) + gn * 0.016, g_at(u - 0.05, s * 0.33 + 0.05) + gn * 0.016, gn, 0.007, 0.03, "steel")
    v.headlamp((1.12, 0.46, 1.24), X, 0.095, stalk=0.07)
    if fine:
        v.lathe((1.05, 0.24, 1.29), X, [(0.10, 0.0), (0.10, 0.045), (0.03, 0.022), (0.0, 0.03), (0.0, 0.0)], "steel", v.n(14, 6))
    for s in (LEFT, RIGHT):
        v.hook((2.085, s * 0.46, 0.62), X, 0.085)
        v.hook((-2.06, s * 0.46, 0.66), -X, 0.085)
    # rivets along every seam of her plates
    for s in (LEFT, RIGHT):
        sn = Y * s
        for z in (zg + 0.045, zr - 0.045):
            heads(v, (0.94, s * (bw + 0.001), z), (-0.74, s * (bw + 0.001), z), sn, 0.118)
        for x in (0.95, 0.10, -0.73):
            heads(v, (x, s * (bw + 0.001), zg + 0.13), (x, s * (bw + 0.001), zr - 0.13), sn, 0.10)
        heads(v, (-0.86, s * (hw - 0.018), 1.33), (-1.94, s * (hw - 0.036), 1.235), Vector((0, s * 0.38, 0.02)), 0.115)
        heads(v, g_at(0.06, s * 0.655), g_at(0.72 if s < 0 else 1.02, s * 0.655), gn, 0.118)
        heads(v, (2.094, s * 0.655, 0.60), (2.092, s * 0.655, 0.84), X, 0.08)
        heads(v, d_at(0.05, s * 0.62), d_at(1.18, s * 0.62), dn, 0.125)
    heads(v, (2.095, -0.56, 0.845), (2.095, 0.56, 0.845), X, 0.10)
    heads(v, g_at(0.045, -0.56), g_at(0.045, 0.56), gn, 0.118)
    heads(v, (1.002, 0.12, zr - 0.045), (1.002, 0.80, zr - 0.045), X, 0.118)
    heads(v, (1.018, 0.12, 1.215), (1.018, 0.62, 1.215), X, 0.118)
    for y in (yd0 + 0.045, yd1 - 0.045):
        heads(v, f_at(1.14, y), f_at(1.45, y), fn, 0.095)
    heads(v, f_at(1.462, yd0 + 0.12), f_at(1.462, yd1 - 0.12), fn, 0.10)
    heads(v, (xd - 0.06, yd0 - 0.001, zr - 0.06), (1.06, yd0 - 0.001, zr - 0.06), -Y, 0.09)
    heads(v, (xd - 0.045, yd0 - 0.001, 1.10), (1.06, yd0 - 0.001, 1.10), -Y, 0.09)
    heads(v, (0.93, -0.72, zr + 0.001), (-0.70, -0.72, zr + 0.001), Z, 0.12)
    heads(v, (-0.72, -0.62, zr + 0.001), (-0.72, 0.62, zr + 0.001), Z, 0.12)
    v.port(Vector((0.62, -(bw + 0.002), 1.28)), -Y, 0.04)
    if fine:
        v.vent((-0.52, -0.60, zr), 0.10, 0.05)                                # the fan that clears the fighting box, in its back right corner
    if fine:
        nut_ring(v, (-0.52, -0.60, zr + 0.002), Z, 0.125, 8, r=0.009)

    # ---- the guards: one long shelf a side, curling down at each end, on brackets; what she carries on them -------------
    for s in (LEFT, RIGHT):
        y0, y1 = s * hw, s * 1.22
        v.slab((-1.98, y0, zg - 0.014), (1.86, y1, zg), coat, 0.004)
        curled_guard(v, [(1.85, zg - 0.007), (1.95, 0.988), (2.06, 0.962), (2.16, 0.915), (2.25, 0.845), (2.325, 0.745)], y0, y1)
        curled_guard(v, [(-1.97, zg - 0.007), (-2.07, 0.984), (-2.17, 0.948), (-2.255, 0.890), (-2.325, 0.805)], y0, y1)
        if fine:
            v.slab((-1.98, y1 - s * 0.012, zg - 0.035), (1.86, y1, zg - 0.010), "upper", 0.003)
            for x in (-1.75, -0.85, 0.05, 0.95, 1.70):              # brackets under the shelf
                v.plate([(x, s * hw, zg - 0.015), (x, s * hw, zg - 0.13), (x, s * 1.18, zg - 0.032), (x, s * 1.18, zg - 0.015)], 0.008, "shade")
    v.bin((-0.62, 0.89, zg), (0.18, 1.18, zg + 0.20), lid_side=Y)
    v.bin((-1.92, -1.18, zg), (-1.30, -0.76, zg + 0.17), lid_side=-Y)
    v.jack((-1.10, -0.99, zg), 0.0)
    if fine:
        v.crowbar((0.55, -1.12, zg + 0.018), 0.0, 1.25)
    v.shovel((0.86, 1.04, zg + 0.022), 0.0, 0.92)
    if fine:
        v.axe((0.40, -1.00, zg + 0.02), 0.0, 0.75)
    v.roll((-1.78, 0.96, zg + 0.10), (-0.86, 0.96, zg + 0.10), 0.095)
    if fine:
        v.cable([(1.52, -0.93, zg + 0.014), (0.95, -0.92, zg + 0.013), (0.10, -0.915, zg + 0.013), (-0.72, -0.92, zg + 0.013)], 0.012)

    # ---- the engine's deck: louvred lids, the raised cowl over the fan's outlet, the silencer across the tail ------------
    for s in (LEFT, RIGHT):
        v.box((0.60, 0.56, 0.018), d_at(0.37, s * 0.31) + dn * 0.009, "upper", 0.006, turn=turn_to(dk, dn))
        v.louvres(d_at(0.40, s * 0.31) + dn * 0.018, (0.42, 0.40), dn, count=8, down=dk)
        if fine:
            for dy in (-0.17, 0.17):
                v.hinge(d_at(0.075, s * 0.31 + dy - 0.045) + dn * 0.016, d_at(0.075, s * 0.31 + dy + 0.045) + dn * 0.016, 0.012)
            v.handle(d_at(0.62, s * 0.31 - 0.06) + dn * 0.018, d_at(0.62, s * 0.31 + 0.06) + dn * 0.018, dn, 0.007, 0.03, "steel")
    cw = lambda u, y, h: d_at(u, y) + dn * h                                   # noqa: E731
    v.grille(d_at(0.96, 0.0) + dn * 0.002, (0.96, 0.44), dn, Y, slats=9, deep=0.02)
    v.hull([cw(0.75, 0.52, 0.125), cw(1.17, 0.52, 0.125), cw(0.75, -0.52, 0.125), cw(1.17, -0.52, 0.125), cw(0.79, 0.49, 0.150), cw(1.13, 0.49, 0.150), cw(0.79, -0.49, 0.150), cw(1.13, -0.49, 0.150)], "upper", bevel=0.006, both=False)
    v.box((0.02, 1.00, 0.125), cw(0.765, 0.0, 0.0625), "upper", 0.003, turn=turn_to(dk, dn))
    for s in (LEFT, RIGHT):
        v.box((0.40, 0.012, 0.125), cw(0.96, s * 0.495, 0.0625), "upper", 0.003, turn=turn_to(dk, dn))
    if fine:
        for k in range(9):                                                      # the bars across the cowl's open back
            y = -0.44 + k * 0.11
            v.rod(cw(1.155, y, 0.0), cw(1.155, y, 0.125), 0.006, "upper", 5, caps=False)
        for y in (-0.42, -0.14, 0.14, 0.42):
            for u in (0.82, 1.10):
                v.lathe(cw(u, y, 0.150), dn, [(0.007, 0.0), (0.005, 0.007), (0.0, 0.011)], "upper", 6)
    tx0 = -2.215
    v.silencer((tx0, -0.52, 1.13), (tx0, 0.52, 1.13), 0.098, bands=3, pipe=[(-1.99, -0.30, 1.30), (-2.09, -0.30, 1.31), (-2.17, -0.30, 1.26), (tx0, -0.30, 1.19)], tail=((tx0, 0.50, 1.13), (-0.25, 1.0, -0.15)))
    for y in (-0.26, 0.0, 0.26):
        v.slab((tx0, y - 0.018, 1.015), (-2.04, y + 0.018, 1.04), "shade")
    v.socket("exhaust.1", (tx0 - 0.03, 0.63, 1.11), (-0.25, 1.0, -0.15))
    if fine:
        heads(v, (-2.076, -0.62, 1.04), (-2.076, 0.62, 1.04), -X, 0.11)

    # ---- the running gear: two bogies a side of eight small twin wheels ------------------------------------------------
    ty, r_w, thick = 1.09, 0.150, 0.022
    wz = r_w + thick
    xs = [-1.29, -0.95, -0.57, -0.23, 0.23, 0.57, 0.95, 1.29]
    v.running(xs, r_w, ty, (1.88, 0.655, 0.262), (-1.86, 0.60, 0.235), rollers=[(x, 0.785, 0.117) for x in (-1.18, -0.42, 0.40, 1.16)], wheel_z=wz,
              wheel=dict(w=0.052, tyre=0.032, gap=0.056, bolts=5, sides=22, hub=0.44, axle=0.0),
              sprocket_kw=dict(teeth=18, wide=0.20, tooth=0.026, bolts=8, sides=28, hub=0.42),
              idler_kw=dict(wide=0.18, kind="dish", holes=6, tyre=0.02 if fine else 0.0, sides=26),
              roller_kw=dict(wide=0.15, tyre=0.018, reach=0.26, sides=18),
              track=dict(pitch=0.09, wide=0.26, thick=thick, sag=0.012, style={"kind": "plate", "horn": "centre", "horn_high": 0.050, "grouser": 0.012, "cleats": False, "bar": 0.26}))
    for s in (LEFT, RIGHT):
        if fine:
            rim_bolts(v, "sprocket_" + ("l" if s > 0 else "r"), 1.88, s * ty, 0.655, s, 0.10, 0.205)
        for k in (0, 4):
            vickers_bogie(v, xs[k:k + 4], s, ty, wz, s * hw, fine)
        v.use("hull")
        v.lathe((1.88, s * (hw - 0.01), 0.655), Y * s, [(0.29, 0.0), (0.29, 0.08), (0.22, 0.13), (0.10, 0.17), (0.0, 0.19), (0.0, 0.0)], "upper", v.n(22, 8))
        v.lathe((-1.86, s * (hw - 0.01), 0.60), Y * s, [(0.29, 0.0), (0.29, 0.05), (0.09, 0.08), (0.0, 0.10), (0.0, 0.0)], "upper", v.n(16, 6))
        nut_ring(v, (1.88, s * (hw + 0.06), 0.655), Y * s, 0.165, 8, r=0.012)

    # ---- the turret: a drum with a bustle, over on the left; two lids in its roof ----------------------------------------
    x0, y0, zt, th, R = 0.20, 0.20, zr, 0.63, 0.63
    v.ring_well((x0, y0, zt), 0.58)
    v.part("turret", "hull", (x0, y0, zt), axis=(0, 0, -1), kind="turn", note="trains all round: + to the right, clockwise seen from above; the game turns it")
    roof = zt + th
    bustled_drum(v, x0, y0, zt + 0.02, roof, R, 114.0, (-1.04, 0.43, 0.17), (0.17, 0.10), "turret")
    v.lathe((x0, y0, zt - 0.02), Z, [(0.055, R - 0.02), (0.055, R + 0.012), (0.0, R + 0.012), (0.0, 0.0)], "shade", v.n(48, 12))
    lid_x, lid = x0 - 0.20, (0.46, 0.37)
    for name, s in (("hatch_commander", RIGHT), ("hatch_gunner", LEFT)):
        v.hatch_rect(name, "turret", (lid_x, y0 + s * 0.205, roof), lid, Z, X, hinge="front", opens=105.0, thick=0.020)
    v.socket("commander", (lid_x, y0 - 0.205, roof - 0.25), X, part="turret", note="the commander, head and shoulders out when the lid is open: this point is 0.25 under the hatch's rim, and his feet go 0.92 under it")
    v.use("turret")
    for s in (LEFT, RIGHT) if fine else ():                                     # the two periscope sights, a hood on a short collar each
        px, py = x0 + 0.27, y0 + s * 0.27
        v.lathe((px, py, roof - 0.004), Z, [(0.030, 0.0), (0.030, 0.060), (0.0, 0.075), (0.0, 0.0)], "upper", v.n(16, 6))
        v.lathe((px, py, roof + 0.02), Z, [(0.100, 0.0), (0.096, 0.028), (0.078, 0.042), (0.0, 0.042), (0.0, 0.0)], "upper", v.n(16, 6))
        if fine:
            v.box((0.006, 0.046, 0.030), (px + 0.041, py, roof + 0.062), "glass")
    if fine:
        v.vent((x0 + 0.27, y0, roof - 0.004), 0.075, 0.045)
        for s in (LEFT, RIGHT):
            a = math.radians(52.0)                                              # a slit and, under it, a pistol port in each cheek
            n = Vector((math.cos(a), s * math.sin(a), 0))
            v.visor(Vector((x0, y0, zt + 0.42)) + n * (R - 0.006), n, 0.17, 0.065, 0.024, brow=False)
            v.port(Vector((x0, y0, zt + 0.25)) + n * (R - 0.004), n, 0.036)
        bx = x0 - 1.04
        v.box((0.014, 0.44, 0.30), (bx - 0.004, y0, zt + 0.43), "upper", 0.006)            # the door in the bustle's back, by which the gun is drawn
        for y in (-0.18, -0.06, 0.06, 0.18):
            for z in (0.31, 0.55):
                v.bolt((bx - 0.011, y0 + y, zt + z), -X, 0.010)
        v.port(Vector((bx - 0.010, y0, zt + 0.43)), -X, 0.042)
        for at in ((0.45, 0.0), (-0.52, 0.42), (-0.52, -0.42)):
            v.lift_eye((x0 + at[0], y0 + at[1], roof - 0.002), Z, Y, 0.028)
        v.weld((x0 - 0.28, y0 + 0.565, roof - 0.001), (x0 - 0.86, y0 + 0.455, roof - 0.001), Z, 0.006)
        v.weld((x0 - 0.28, y0 - 0.565, roof - 0.001), (x0 - 0.86, y0 - 0.455, roof - 0.001), Z, 0.006)

    # ---- the gun: the 45 mm in its pressed box of a shield, the machine gun on its right, the sight on its left ----------
    tx, tz = x0 + R - 0.10, zt + 0.30
    for s in (LEFT, RIGHT):                                                     # the cheeks in the turret's face that the shield works between
        v.slab((x0 + R - 0.17, y0 + s * 0.311, tz - 0.215), (x0 + R - 0.018, y0 + s * 0.352, tz + 0.215), "upper", 0.010, segs=2)
    v.part("gun", "turret", (tx, y0, tz), axis=(0, -1, 0), limits=[-6.0, 22.0], kind="turn", note="lifts at the trunnions: + muzzle up; the game lays it")
    arc = [(math.cos(math.radians(a)) * 0.205, math.sin(math.radians(a)) * 0.205) for a in range(-78, 79, 12 if fine else 39)]
    v.extrude([(tx + c, tz + z) for c, z in arc] + [(tx - 0.10, tz + 0.19), (tx - 0.10, tz - 0.19)], y0 - 0.305, y0 + 0.305, "upper", bevel=0.022, segs=3, angle=30.0)
    v.lathe((tx + 0.17, y0, tz), X, [(0.085, 0.0), (0.085, 0.072), (0.065, 0.088), (0.0, 0.098), (0.0, 0.0)], "upper", v.n(22, 8))
    if fine:
        v.lathe((tx + 0.165, y0, tz - 0.088), X, [(0.13, 0.0), (0.128, 0.026), (0.11, 0.036), (0.0, 0.038), (0.0, 0.0)], "upper", v.n(14, 6))      # the recoil gear's nose under the barrel
    v.mg((tx + 0.185, y0 - 0.185, tz + 0.01), X, 0.20)
    v.socket("coax", (tx + 0.39, y0 - 0.185, tz + 0.01), X)
    if fine:
        v.lathe((tx + 0.185, y0 - 0.185, tz + 0.01), X, [(0.03, 0.0), (0.03, 0.040), (0.0, 0.050), (0.0, 0.0)], "upper", 14)
        v.lathe((tx + 0.185, y0 + 0.185, tz + 0.02), X, [(0.025, 0.0), (0.025, 0.016), (0.022, 0.030), (0.0, 0.034), (0.0, 0.0)], "upper", 12)
        v.lathe((tx + 0.211, y0 + 0.185, tz + 0.02), X, [(0.0, 0.0), (0.0, 0.015)], "glass", 10)
        for y in (-0.265, 0.265):
            for z in (-0.11, 0.0, 0.11):
                v.bolt((tx + math.sqrt(0.205 ** 2 - z ** 2) + 0.001, y0 + y, tz + z), Vector((math.sqrt(0.205 ** 2 - z ** 2), 0, z)), 0.010)
    v.part("barrel", "gun", (tx + 0.24, y0, tz), slide=(-1, 0, 0), slide_limits=[0.0, 0.25], axis=(0, -1, 0), kind="slide", note="runs back along its own length when she fires (metres)")
    v.barrel((tx + 0.24, y0, tz), 1.28, 0.045, r0=0.056, r1=0.040, brake=None, sleeve=(0.16, 0.066) if fine else None, steps=((0.40, 0.050),) if fine else ())
    v.socket("muzzle", (tx + 1.52, y0, tz), X)
    v.m.info["bore"] = 0.045
    v.m.info["brake"] = False

    # ---- sockets for what happens to her ------------------------------------------------------------------------
    v.socket("engine", d_at(0.6, 0.0) + dn * 0.05, Z, part="hull", note="engine deck: smoke and the first fire")
    v.socket("fire.1", d_at(0.37, 0.31) + dn * 0.05, Z, part="hull")
    v.socket("fire.2", (lid_x, y0 - 0.205, roof + 0.1), Z, part="turret", note="out of the commander's hatch")
    v.socket("fire.3", f_at(1.375, yd) + fn * 0.05, fn, part="hull", note="out of the driver's flap")
    v.socket("ring", (x0, y0, zt), Z, part="hull", note="the turret ring: where the blast comes from when her ammunition goes")
    v.socket("hit.front", f_at(1.28, yd), fn, part="hull")
    v.socket("hit.left", (0.3, bw + 0.01, 1.25), Y, part="hull")
    v.socket("hit.right", (0.3, -bw - 0.01, 1.25), -Y, part="hull")
    v.socket("hit.rear", (-2.08, 0.0, 0.85), -X, part="hull")
    v.socket("hit.turret", (x0, y0 + R, zt + 0.32), Y, part="turret")
    v.socket("case", (x0 - 0.2, y0 - R, zt + 0.35), -Y, part="turret", note="where the empty case is thrown out")
    sl = Vector((-1.04 + 0.256, 0.43 - 0.5755, 0)).normalized()                 # her nation's mark on each side of the bustle, on its flat
    for s in (LEFT, RIGHT):
        c = Vector((-0.256, 0.5755, 0)) + sl * 0.34
        v.mark(tag, (x0 + c.x, y0 + s * c.y, zt + 0.42), Vector((sl.y, s * -sl.x, 0)), 0.14, part="turret")
    v.tank_clips(recoil=0.22, kick=0.5, gun_low=-6.0, hatches=["hatch_commander", "hatch_gunner", "hatch_driver"],
                 traverse=16.0, idle_cue="tank_idle_loop", drive_cue="light_tank_loop", gun_cue="tank_gun_01", blow=(-0.7, 2.2, 0.34, 165.0))
    v.camouflage(cell=0.62, grain=0.30 if fine else 0.62)
    return v


def rocker_spring(v, xa, xb, s, ty, wz, y_hull, fine, top=0.735):
    """Two big road wheels under one leaf spring, as the Czech tanks have them: the pack clamped at its middle to a
    bracket on the hull's side, an end pressing on each wheel's cranked arm."""
    xm = (xa + xb) / 2
    y0, y1 = s * (y_hull + 0.012), s * (ty - 0.055)
    lo, hi = min(y0, y1), max(y0, y1)
    v.use("vehicle")
    v.extrude([(xm - 0.13, 0.46), (xm + 0.13, 0.46), (xm + 0.09, 0.70), (xm + 0.06, top + 0.10), (xm - 0.06, top + 0.10), (xm - 0.09, 0.70)], lo - 0.02 * (s < 0), hi - 0.05 * s if s > 0 else hi + 0.02, "upper", bevel=0.010)
    if not fine:
        return
    for j in range(8):                                    # the leaves, the longest at the bottom, their ends drooping a little
        half = (xb - xa) / 2 + 0.02 - j * 0.050
        z = top + j * 0.0125
        for e in (-1.0, 1.0):
            a, b = Vector((xm, (lo + hi) / 2, z + 0.004)), Vector((xm + e * half, (lo + hi) / 2, z - 0.05 * (half / 0.5) ** 2))
            d = b - a
            v.box((d.length, 0.062, 0.0105), (a + b) / 2, "shade", 0.0, turn=turn_to(d, Vector((-d.z, 0, d.x)) * (1.0 if d.x > 0 else -1.0)))
    v.box((0.11, hi - lo + 0.012, 0.15), (xm, (lo + hi) / 2, top + 0.045), "upper", 0.008)
    for dx in (-0.032, 0.032):
        v.bolt((xm + dx, (lo + hi) / 2, top + 0.12), Z, 0.014, 0.014)
    for e, xw in ((-1.0, xa), (1.0, xb)):                 # the cranked arms: a pivot low on the bracket, out and along to the wheel, a lug up to the spring's end
        v.rod((xm + e * 0.10, s * y_hull, 0.52), (xm + e * 0.10, s * (ty - 0.055), 0.52), 0.045, "upper", 12)
        v.extrude([(xm + e * 0.06, 0.485), (xm + e * 0.06, 0.560), (xw - e * 0.04, wz + 0.085), (xw - e * 0.02, top - 0.075), (xw + e * 0.045, top - 0.075), (xw + e * 0.07, wz), (xw - e * 0.02, wz - 0.07)],
                  lo + 0.01, hi - 0.01, "upper", bevel=0.010)


def rim_heads(v, part, at, s, r, count, h, big=0.010):
    """A ring of rivets on a wheel's web just inside her rim (they turn with her)."""
    if not v.fine:
        return
    c = Vector(at) + Y * (s * h)
    for k in range(count):
        a = 2 * math.pi * k / count
        v.lathe(c + Vector((math.cos(a) * r, 0, math.sin(a) * r)), Y * s, [(big * 0.7, 0.0), (big * 0.5, big * 0.6), (0.0, big)], "upper", 5, part=part)


def plate_turret(v, x0, y0, plan, top, z0, roof_at, part, rows=(0.09, 0.91), every=0.10, bevel=0.012, skip=()):
    """A turret of flat riveted plates on `plan` (left half's points going back, mirrored), its roof on `top` at the
    height roof_at(x). `skip`: the faces left without rivets."""
    def both(half):
        return [tuple(p) for p in half] + [(x, -y) for x, y in reversed(half)]
    lo = [Vector((x0 + x, y0 + y, z0)) for x, y in both(plan)]
    hi = [Vector((x0 + x, y0 + y, roof_at(x))) for x, y in both(top)]
    n = len(lo)
    bm = bmesh.new()
    a, b = [bm.verts.new(p) for p in lo], [bm.verts.new(p) for p in hi]
    bm.faces.new(a[::-1])
    bm.faces.new(b)
    for k in range(n):
        bm.faces.new((a[k], a[(k + 1) % n], b[(k + 1) % n], b[k]))
    v.put(bm, coat, bevel, 2, 14.0, part=part)
    mid = sum(lo + hi, Vector()) / (2 * n)
    for k in range(n):
        if k in skip:
            continue
        p, q, tp, tq = lo[k], lo[(k + 1) % n], hi[k], hi[(k + 1) % n]
        nrm = (q - p).cross(tp - p).normalized()
        if nrm.dot((p + q) / 2 - mid) < 0:
            nrm = -nrm
        for f in rows:
            e, g = p.lerp(tp, f), q.lerp(tq, f)
            d = (g - e).normalized() * 0.045
            heads(v, e + d, g - d, nrm, every, part=part)
        for u in (0.045, -0.045):                        # and down both ends of the plate
            d = (q - p).normalized() * abs(u)
            e, g = (p + d, tp + d) if u > 0 else (q - d, tq - d)
            heads(v, e.lerp(g, 0.30), e.lerp(g, 0.70), nrm, every, part=part)
    return lo, hi


def lt38(fine=True, tag="_"):
    """LT vz. 38, the Czech TNH: 4.61 m long, 2.14 m wide, 2.25 m high, 0.40 m clear of the ground, 9.4 tonnes. Four
    single road wheels a side of 0.775 m in two leaf-sprung pairs, two return rollers over the front ones, tracks 0.293 m
    wide with links of 0.104 m; the drive at the front; the driver on the right, the wireless man and the hull's machine
    gun on the left. (Measures: the type's published data.) What tells her from across a field: four big wheels nearly
    touching, a neat riveted box, a small angular turret with a cupola on its left and a slim gun with its recoil
    cylinder riding on top, a second machine gun in a ball beside it."""
    v = Works("LT38", "LT vz. 38 light tank", "tank", tag, fine)
    v.root(hull_pivot=(0.0, 0.0, 0.66))
    hw, bw, zg, zr = 0.74, 0.82, 1.03, 1.50          # half the tub between the tracks, half the box; the guards; the box's roof

    # ---- the hull: a tub with an upright nose, a long low plate over the gearbox, the box with its front in two steps
    # ---- (the driver's plate stands ahead of the wireless man's), the engine's room falling away behind --------------------
    v.hull([(x, hw, z) for x, z in [(-2.10, 0.62), (-1.92, 0.42), (1.74, 0.40), (1.98, 0.47), (2.13, 0.62), (2.16, 0.81), (1.42, zg), (-2.12, zg)]], coat, bevel=0.012)
    v.hull([(2.16, hw, 0.815), (1.10, hw, 1.13), (1.10, hw, 0.90)], coat, bevel=0.010)
    xl, xr, ym = 1.12, 1.29, 0.02                    # the wireless man's plate, the driver's, and where they part
    v.hull([(xl, bw, zg), (xl - 0.02, bw, zr), (-0.74, bw, zr), (-0.74, bw, zg)], coat, bevel=0.012)
    v.hull([(xr, -bw + 0.001, zg - 0.02), (xr, ym, zg - 0.02), (xr - 0.02, -bw + 0.001, zr - 0.015), (xr - 0.02, ym, zr - 0.015), (1.00, -bw + 0.001, zg - 0.02), (1.00, ym, zg - 0.02), (1.00, -bw + 0.001, zr + 0.001), (1.00, ym, zr + 0.001)], coat, bevel=0.012, both=False)
    v.hull([(-0.72, bw - 0.015, zg), (-0.72, bw - 0.015, 1.455), (-1.92, bw - 0.03, 1.235), (-2.13, bw - 0.03, 1.12), (-2.13, bw - 0.03, zg)], coat, bevel=0.012)
    gl = Vector((1.10 - 2.16, 0, 1.13 - 0.815)).normalized()        # up the plate over the gearbox
    gn = Vector((gl.z, 0, -gl.x))
    dk = Vector((-1.92 + 0.72, 0, 1.235 - 1.455)).normalized()      # back along the engine deck
    dn = Vector((dk.z, 0, -dk.x))
    tl = Vector((-2.13 + 1.92, 0, 1.12 - 1.235)).normalized()       # down the last plate of it
    tn = Vector((tl.z, 0, -tl.x))
    g_at = lambda u, y: Vector((2.16, y, 0.815)) + gl * u + gn * 0.002          # noqa: E731
    d_at = lambda u, y: Vector((-0.72, y, 1.455)) + dk * u + dn * 0.002         # noqa: E731
    v.visor((xr - 0.004, -0.42, 1.345), X, 0.36, 0.13, 0.045)                   # the driver's visor, the wireless man's little one, his gun in its ball
    v.visor((xl - 0.004, 0.27, 1.355), X, 0.20, 0.10, 0.035)
    v.mg_ball((xl + 0.012, 0.53, 1.255), X, 0.095, socket="hull_mg", length=0.40)
    v.use("hull")
    v.port(Vector((xr, -0.13, 1.35)), X, 0.026)
    v.hatch_rect("hatch_driver", "hull", (0.93, 0.44, zr), (0.27, 0.50), Z, X, hinge="front", opens=105.0, thick=0.020)
    v.use("hull")
    # the gearbox's lids side by side, the nose's bolted joint, hooks, one big lamp on the left
    for s in (LEFT, RIGHT):
        v.box((0.44, 0.40, 0.016), g_at(0.47, s * 0.235) + gn * 0.008, "upper", 0.005, turn=turn_to(gl, gn))
        if fine:
            for du in (-0.15, 0.15):
                v.hinge(g_at(0.47 + du - 0.04, s * 0.445) + gn * 0.014, g_at(0.47 + du + 0.04, s * 0.445) + gn * 0.014, 0.012)
            v.handle(g_at(0.41, s * 0.11) + gn * 0.016, g_at(0.53, s * 0.11) + gn * 0.016, gn, 0.007, 0.032, "steel")
            for du in (-0.18, 0.18):
                for dy in (-0.16, 0.16):
                    v.bolt(g_at(0.47 + du, s * 0.235 + dy) + gn * 0.016, gn, 0.011)
        v.hook((2.13, s * 0.47, 0.62), X, 0.09)
        v.hook((-2.11, s * 0.47, 0.72), -X, 0.09)
    v.headlamp((1.78, 0.93, zg), X, 0.085, stalk=0.12)
    if fine:
        v.lathe((1.74, -0.93, zg + 0.07), X, [(0.09, 0.0), (0.09, 0.050), (0.03, 0.020), (0.0, 0.028), (0.0, 0.0)], "steel", 14)
    # rivets along every seam
    for s in (LEFT, RIGHT):
        sn = Y * s
        xf = xl if s > 0 else xr
        for z in (zg + 0.05, zr - 0.05):
            heads(v, (xf - 0.06, s * (bw + 0.001), z), (-0.68, s * (bw + 0.001), z), sn, 0.115)
        for x in (xf - 0.05, 0.30, -0.69):
            heads(v, (x, s * (bw + 0.001), zg + 0.14), (x, s * (bw + 0.001), zr - 0.13), sn, 0.10)
        heads(v, (-0.80, s * (bw - 0.012), 1.390), (-1.90, s * (bw - 0.027), 1.188), Vector((0, s * 0.42, 0.01)), 0.115)
        heads(v, (-0.80, s * (bw - 0.012), zg + 0.05), (-2.08, s * (bw - 0.027), zg + 0.05), sn, 0.12)
        heads(v, g_at(0.06, s * 0.70), g_at(0.84 if s < 0 else 1.0, s * 0.70), gn, 0.115)
        heads(v, d_at(0.05, s * 0.76), d_at(1.15, s * 0.75), dn, 0.12)
        heads(v, (2.153, s * 0.70, 0.67), (2.158, s * 0.70, 0.79), X, 0.07)
        v.port(Vector((0.72, s * (bw + 0.002), 1.31)), sn, 0.038)
    heads(v, (2.163, -0.60, 0.775), (2.163, 0.60, 0.775), X, 0.10)
    heads(v, (2.135, -0.60, 0.65), (2.135, 0.60, 0.65), X, 0.10)
    heads(v, g_at(0.045, -0.60), g_at(0.045, 0.60), gn, 0.115)
    for y0, y1, x in ((-bw + 0.05, ym - 0.05, xr), (ym + 0.06, bw - 0.05, xl)):
        heads(v, (x - 0.017, y0, zr - 0.055), (x - 0.017, y1, zr - 0.055), X, 0.095)
        heads(v, (x - 0.004, y0, 1.155), (x - 0.004, y1, 1.155), X, 0.095)
        heads(v, (x - 0.008, y0, 1.24), (x - 0.013, y0, 1.36), X, 0.10)
    heads(v, (-0.69, -0.70, zr + 0.001), (-0.69, 0.70, zr + 0.001), Z, 0.12)
    heads(v, (-2.129, -0.70, 1.07), (-2.129, 0.70, 1.07), -X, 0.11)
    heads(v, (-2.11, -0.62, 0.95), (-2.11, 0.62, 0.95), -X, 0.12)

    # ---- the guards: a long shelf a side, bent down at the front, short at the back, and what lies on them -----------------
    y_out = 1.068
    for s in (LEFT, RIGHT):
        y0, y1 = s * hw, s * y_out
        v.slab((-2.06, y0, zg - 0.014), (1.88, y1, zg), coat, 0.004)
        curled_guard(v, [(1.87, zg - 0.007), (1.98, 1.005), (2.10, 0.945), (2.21, 0.855), (2.30, 0.745)], y0, y1)
        curled_guard(v, [(-2.05, zg - 0.007), (-2.14, 1.010), (-2.22, 0.965), (-2.30, 0.895)], y0, y1)
        if fine:
            v.slab((-2.06, y1 - s * 0.010, zg - 0.032), (1.88, y1, zg - 0.010), "upper", 0.003)
            for x in (-1.70, -0.75, 0.20, 1.15, 1.70):
                v.plate([(x, s * hw, zg - 0.015), (x, s * hw, zg - 0.12), (x, s * 1.04, zg - 0.030), (x, s * 1.04, zg - 0.015)], 0.008, "shade")
    v.bin((-1.62, 0.85, zg), (-0.92, 1.05, zg + 0.19), lid_side=Y)
    v.bin((0.98, 0.86, zg), (1.42, 1.05, zg + 0.13), lid_side=Y)
    v.jack((-1.35, -0.94, zg), 0.0)
    v.shovel((-0.10, 0.95, zg + 0.022), 0.0, 0.92)
    if fine:
        v.crowbar((0.35, -0.90, zg + 0.018), 0.0, 1.25)
        v.axe((-0.35, -0.98, zg + 0.02), 0.0, 0.75)
        v.cable([(1.55, -1.01, zg + 0.014), (0.95, -1.005, zg + 0.013), (0.10, -1.01, zg + 0.013), (-0.80, -1.00, zg + 0.013)], 0.011)
    v.jack_block((-1.86, -0.93, zg), (0.24, 0.20, 0.11))

    # ---- the engine's deck: two long doors that meet in the middle, the fan's grille across the back under its cover -------
    for s in (LEFT, RIGHT):
        v.box((0.74, 0.50, 0.018), d_at(0.46, s * 0.262) + dn * 0.009, "upper", 0.006, turn=turn_to(dk, dn))
        if fine:
            for u in (0.18, 0.46, 0.74):
                v.hinge(d_at(u - 0.05, s * 0.520) + dn * 0.016, d_at(u + 0.05, s * 0.520) + dn * 0.016, 0.013)
            for u in (0.28, 0.64):
                v.handle(d_at(u - 0.05, s * 0.065) + dn * 0.018, d_at(u + 0.05, s * 0.065) + dn * 0.018, dn, 0.007, 0.032, "steel")
            v.louvres(d_at(0.46, s * 0.30) + dn * 0.018, (0.40, 0.20), dn, count=4, down=Y * s)
        v.lathe(d_at(0.30, s * 0.665), dn, [(0.030, 0.0), (0.030, 0.045), (0.018, 0.058), (0.0, 0.060), (0.0, 0.0)], "upper", v.n(16, 6))     # the fuel tanks' fillers
    v.grille(d_at(1.045, 0.0) + dn * 0.002, (1.16, 0.26), dn, Y, slats=6, deep=0.022)
    v.box((0.30, 1.22, 0.014), d_at(1.045, 0.0) + dn * 0.062, "upper", 0.005, turn=turn_to(dk, dn))
    if fine:
        for y in (-0.56, -0.19, 0.19, 0.56):
            for u in (0.93, 1.16):
                v.rod(d_at(u, y), d_at(u, y) + dn * 0.060, 0.012, "upper", 6, caps=False)
                v.bolt(d_at(u, y) + dn * 0.069, dn, 0.013)
    tx0, tz0 = -2.225, 0.985
    v.silencer((tx0, -0.50, tz0), (tx0, 0.38, tz0), 0.090, bands=2, pipe=[(-2.10, 0.12, 1.10), (-2.17, 0.12, 1.11), (tx0, 0.12, 1.05)], tail=((tx0, -0.48, tz0), (-0.25, -1.0, -0.15)))
    for y in (-0.30, 0.20):
        v.slab((tx0, y - 0.018, tz0 - 0.105), (-2.10, y + 0.018, tz0 - 0.080), "shade")
    v.socket("exhaust.1", (tx0 - 0.03, -0.62, tz0 - 0.02), (-0.25, -1.0, -0.15))
    v.headlamp((-2.14, 0.62, 1.075), -X, 0.035, stalk=0.0)

    # ---- the running gear: four big single wheels a side --------------------------------------------------------------------
    ty, r_w, thick = 0.921, 0.3875, 0.028
    wz = r_w + thick
    xs = [-1.24, -0.44, 0.36, 1.16]
    sp, idl = (1.86, 0.655, 0.312), (-1.90, 0.590, 0.262)
    v.running(xs, r_w, ty, sp, idl, rollers=[(-0.04, 0.815, 0.105), (0.76, 0.825, 0.105)], wheel_z=wz,
              wheel=dict(w=0.085, tyre=0.052, double=False, bolts=8, sides=40, hub=0.27, dish=0.34, cap=0.7, axle=0.0),
              sprocket_kw=dict(teeth=19, wide=0.17, tooth=0.026, bolts=8, sides=30, hub=0.40),
              idler_kw=dict(wide=0.15, kind="dish", holes=8, sides=28),
              roller_kw=dict(wide=0.11, tyre=0.018, reach=0.18, sides=20),
              track=dict(pitch=0.104, wide=0.293, thick=thick, sag=0.022, style={"kind": "plate", "horn": "twin", "horn_gap": 0.068, "horn_high": 0.048, "grouser": 0.012, "cleats": False, "bar": 0.24}))
    for letter, s in SIDES:
        for i, x in enumerate(xs):
            rim_heads(v, f"wheel_{letter}{i + 1}", (x, s * ty, wz), s, 0.285, 14, 0.026)
        if fine:
            rim_bolts(v, f"sprocket_{letter}", sp[0], s * ty, sp[1], s, 0.085, 0.262, 14)
            for k in range(8):                           # the round holes in the sprocket's face
                a = 2 * math.pi * (k + 0.5) / 8
                v.lathe((sp[0] + math.cos(a) * 0.178, s * (ty + 0.087), sp[1] + math.sin(a) * 0.178), Y * s, [(0.0, 0.0), (0.0, 0.036)], "black", 12, part=f"sprocket_{letter}")
        for a, b in ((0, 1), (2, 3)):
            rocker_spring(v, xs[a], xs[b], s, ty, wz, hw, fine)
        v.use("hull")
        v.lathe((sp[0], s * (hw - 0.01), sp[1]), Y * s, [(0.115, 0.0), (0.115, 0.13), (0.07, 0.19), (0.0, 0.21), (0.0, 0.0)], "upper", v.n(22, 8))
        if fine:
            v.lathe((idl[0], s * (hw - 0.01), idl[1]), Y * s, [(0.115, 0.0), (0.115, 0.05), (0.05, 0.09), (0.0, 0.11), (0.0, 0.0)], "upper", 16)

    # ---- the turret: flat riveted plates, narrow in front and behind; the commander's cupola on its left ----------------------
    x0, zt, th = 0.12, zr, 0.53
    v.ring_well((x0, 0.0, zt), 0.62)
    v.part("turret", "hull", (x0, 0.0, zt), axis=(0, 0, -1), kind="turn", note="trains all round: + to the right, clockwise seen from above; the game turns it")
    roof_at = lambda x: zt + th - max(0.0, x - 0.10) * 0.075                     # noqa: E731  (the roof falls a little to the front)
    plan = [(0.665, 0.475), (0.420, 0.670), (-0.330, 0.670), (-0.870, 0.440)]
    top = [(0.585, 0.440), (0.375, 0.600), (-0.310, 0.600), (-0.800, 0.385)]
    plate_turret(v, x0, 0.0, plan, top, zt + 0.03, roof_at, "turret", skip=(7,))
    v.lathe((x0, 0.0, zt - 0.02), Z, [(0.055, 0.60), (0.055, 0.645), (0.0, 0.645), (0.0, 0.0)], "shade", v.n(44, 12))
    roof = zt + th
    v.use("turret")
    cup = v.cupola((x0 - 0.18, 0.225, roof - 0.004), 0.265, 0.170, slits=4, start=math.radians(45), sides=36)
    v.hatch_round("hatch_commander", "turret", cup, 0.205, Z, -X, thick=0.025, opens=100.0, split=False)
    v.socket("commander", cup + Z * -0.25, X, part="turret", note="the commander, head and shoulders out when the lid is open: this point is 0.25 under the hatch's rim, and his feet go 0.92 under it")
    v.use("turret")
    if fine:
        v.periscope((x0 + 0.24, 0.27, roof_at(0.24)), X, (0.06, 0.10, 0.075))
        v.vent((x0 + 0.02, -0.33, roof - 0.004), 0.085, 0.045)
        nut_ring(v, cup - Z * 0.170, Z, 0.315, 12, r=0.010)
        for s in (LEFT, RIGHT):
            sn = Vector((0, 1.0 * s, 0.14)).normalized()
            v.visor(Vector((x0 + 0.27, s * 0.638, zt + 0.32)), sn, 0.15, 0.065, 0.024, brow=False)
            cn = Vector((0.195, s * 0.245, 0.045)).normalized()
            v.port(Vector((x0 + 0.532, s * 0.572, zt + 0.17)) - cn * 0.022, cn, 0.030)
        for x, y in ((0.42, 0.32), (0.42, -0.32), (-0.66, 0.24), (-0.66, -0.24)):
            v.lift_eye((x0 + x, y, roof_at(x) - 0.002), Z, Y, 0.028)
        v.box((0.014, 0.40, 0.24), (x0 - 0.844, 0.0, zt + 0.29), "upper", 0.006, turn=turn_to(Vector((-1, 0, 0.14)), Vector((0.14, 0, 1))))
        for y in (-0.16, 0.0, 0.16):
            for z in (0.20, 0.38):
                v.bolt((x0 - 0.853 - 0.0 + (z - 0.29) * 0.14, y, zt + z), Vector((-1, 0, 0.14)), 0.010)

    # ---- the guns: the 37 mm with its recoil cylinder riding over it, in a small round shield; the machine gun in a ball on
    # ---- its right. Both turn about one line across the turret's face --------------------------------------------------------
    tx, tz, gy = x0 + 0.60, zt + 0.265, 0.02
    fnv = Vector((0.50, 0, 0.08)).normalized()
    v.use("turret")
    v.box((0.018, 0.40, 0.36), (tx + 0.030, gy, tz + 0.01), "upper", 0.006, turn=turn_to(fnv, Vector((-0.08, 0, 0.50))))      # the bolted plate the gun works through
    if fine:
        for y in (-0.175, 0.175):
            for z in (-0.145, 0.0, 0.145):
                v.bolt(Vector((tx + 0.040 - z * 0.16, gy + y, tz + 0.01 + z)), fnv, 0.011)
        v.lathe((tx + 0.036, -0.315, tz - 0.01), fnv, [(0.030, 0.093), (0.030, 0.128), (0.0, 0.138), (0.0, 0.0)], "upper", 22)                     # the ball's ring
        nut_ring(v, Vector((tx + 0.036, -0.315, tz - 0.01)) + fnv * 0.030, fnv, 0.112, 8, r=0.009)
        v.port(Vector((tx + 0.030, 0.325, tz + 0.045)), fnv, 0.030)
    v.part("gun", "turret", (tx, gy, tz), axis=(0, -1, 0), limits=[-10.0, 25.0], kind="turn", note="lifts at the trunnions: + muzzle up; the game lays it")
    arc = [(math.cos(math.radians(a)) * 0.120, math.sin(math.radians(a)) * 0.120) for a in range(-80, 81, 16 if fine else 40)]
    v.extrude([(tx + c, tz + z) for c, z in arc] + [(tx - 0.05, tz + 0.10), (tx - 0.05, tz - 0.10)], gy - 0.105, gy + 0.105, "upper", bevel=0.020, segs=3, angle=30.0)
    v.lathe((tx + 0.10, gy, tz), X, [(0.10, 0.0), (0.10, 0.052), (0.06, 0.066), (0.0, 0.074), (0.0, 0.0)], "upper", v.n(20, 8))
    v.lathe((tx + 0.03, gy, tz + 0.088), X, [(0.52, 0.0), (0.52, 0.026), (0.50, 0.036), (0.10, 0.036), (0.09, 0.046), (0.0, 0.046), (0.0, 0.0)], "upper", v.n(18, 8))      # the recoil cylinder
    if fine:
        v.slab((tx + 0.42, gy - 0.016, tz + 0.02), (tx + 0.46, gy + 0.016, tz + 0.08), "upper", 0.004)
        v.ball((tx + 0.012, -0.315, tz - 0.01), 0.096, "upper", 22, 14)
    else:
        v.ball((tx + 0.012, -0.315, tz - 0.01), 0.10, "upper", 8, 5)
    v.mg((tx + 0.095, -0.315, tz - 0.01), X, 0.34)
    v.socket("coax", (tx + 0.44, -0.315, tz - 0.01), X, note="the turret's own machine gun, in its ball")
    v.part("barrel", "gun", (tx + 0.18, gy, tz), slide=(-1, 0, 0), slide_limits=[0.0, 0.2], axis=(0, -1, 0), kind="slide", note="runs back along its own length when she fires (metres)")
    v.barrel((tx + 0.18, gy, tz), 1.20, 0.037, r0=0.042, r1=0.031, brake=None, steps=((0.34, 0.037),) if fine else ())
    if fine:
        v.lathe((tx + 1.30, gy, tz), X, [(0.055, 0.031), (0.055, 0.040), (0.005, 0.040), (0.0, 0.031)], "upper", 20)                              # the ring at the muzzle
    v.socket("muzzle", (tx + 1.40, gy, tz), X)
    v.m.info["bore"] = 0.037
    v.m.info["brake"] = False
    v.aerial("aerial", "hull", (0.45, 0.94, zg), 1.7)

    # ---- sockets for what happens to her ------------------------------------------------------------------------
    v.socket("engine", d_at(0.5, 0.0) + dn * 0.05, Z, part="hull", note="engine deck: smoke and the first fire")
    v.socket("fire.1", d_at(1.04, 0.3) + dn * 0.10, Z, part="hull")
    v.socket("fire.2", (cup.x, cup.y, cup.z + 0.1), Z, part="turret", note="out of the commander's cupola")
    v.socket("fire.3", (0.93, 0.44, zr + 0.05), Z, part="hull", note="out of the lid in the box's roof")
    v.socket("ring", (x0, 0.0, zt), Z, part="hull", note="the turret ring: where the blast comes from when her ammunition goes")
    v.socket("hit.front", (xr + 0.01, -0.35, 1.22), X, part="hull")
    v.socket("hit.left", (0.0, bw + 0.01, 1.26), Y, part="hull")
    v.socket("hit.right", (0.0, -bw - 0.01, 1.26), -Y, part="hull")
    v.socket("hit.rear", (-2.12, 0.0, 0.85), -X, part="hull")
    v.socket("hit.turret", (x0, 0.66, zt + 0.27), Y, part="turret")
    v.socket("case", (x0 - 0.3, -0.62, zt + 0.32), -Y, part="turret", note="where the empty case is thrown out")
    for s in (LEFT, RIGHT):                              # her nation's mark on each side of the turret, behind the slit
        v.mark(tag, (x0 - 0.06, s * 0.6365, zt + 0.275), Vector((0.0, s, 0.14)), 0.14, part="turret")
    v.tank_clips(recoil=0.18, kick=0.5, gun_low=-10.0, hatches=["hatch_commander", "hatch_driver"],
                 traverse=18.0, idle_cue="tank_idle_loop", drive_cue="light_tank_loop", gun_cue="tank_gun_01", blow=(-0.7, 2.2, 0.32, 165.0))
    v.camouflage(cell=0.62, grain=0.30 if fine else 0.62)
    return v


def flowing(points, k=4):
    """A smooth line through (x, z) points, k steps between each pair: the section of a casting that has no corner."""
    out = []
    n = len(points)
    for i in range(n - 1):
        p0, p1, p2, p3 = points[max(i - 1, 0)], points[i], points[i + 1], points[min(i + 2, n - 1)]
        for j in range(k):
            t = j / k
            out.append(tuple(0.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t ** 3) for a, b, c, d in zip(p0, p1, p2, p3)))
    return out + [points[-1]]


def rubber_pack(v, xa, xb, y, z, r=0.056, discs=5):
    """The Renault's spring: thick rubber rings strung on a rod with thin steel plates between them."""
    a, b = min(xa, xb), max(xa, xb)
    step = (b - a) / discs
    ring = []
    for k in range(discs):
        x = k * step
        ring += [(x + 0.003, r * 0.66), (x + step * 0.28, r * 0.97), (x + step * 0.72, r * 0.97), (x + step - 0.003, r * 0.66)]
    v.lathe((a, y, z), X, ring[::-1], "rubber", v.n(16, 8))
    for k in range(discs + 1):
        v.lathe((a + k * step - 0.003, y, z), X, [(0.006, 0.0), (0.006, r * 0.92), (0.0, r * 0.92), (0.0, 0.0)], "steel", v.n(14, 8))


def crank_arm(v, xp, zp, xw, wz, xl, zl, lo, hi):
    """A wheel's cranked arm: from its pin (xp, zp) down to the wheel at (xw, wz), with a lug up to the spring at (xl, zl)."""
    e = 1.0 if xw > xp else -1.0
    v.extrude([(xp - e * 0.045, zp - 0.035), (xw - e * 0.03, wz - 0.045), (xw + e * 0.045, wz - 0.020), (xw + e * 0.040, wz + 0.040), (xl + e * 0.055, zp + 0.055), (xl + e * 0.030, zl + 0.035), (xl - e * 0.012, zl + 0.035), (xl - e * 0.030, zp + 0.065), (xp - e * 0.045, zp + 0.045)],
              lo, hi, "upper", bevel=0.009)


def rubber_bogie(v, xa, xb, s, y_hull, wz, fine):
    """Two of the Renault's small wheels on cranked arms about one pin, the rubber pack lying between the arms' tops."""
    xm, zp, zl, ys = (xa + xb) / 2, 0.415, 0.605, s * 0.752
    v.use("vehicle")
    lo, hi = sorted((s * (y_hull - 0.01), s * (y_hull + 0.045)))
    v.extrude([(xm - 0.13, 0.34), (xm + 0.13, 0.34), (xm + 0.10, 0.50), (xm + 0.055, 0.68), (xm - 0.055, 0.68), (xm - 0.10, 0.50)], lo, hi, "upper", bevel=0.012)
    if not fine:
        v.box((0.40, 0.10, 0.10), (xm, ys, zl), "rubber")
        return
    lo, hi = sorted((s * (y_hull + 0.020), s * (y_hull + 0.082)))
    for e, xw in ((-1.0, min(xa, xb)), (1.0, max(xa, xb))):
        crank_arm(v, xm + e * 0.035, zp, xw, wz, xm + e * 0.190, zl, lo, hi)
        v.box((0.026, 0.125, 0.125), (xm + e * 0.186, ys, zl), "upper", 0.008)                 # the plate the rubber bears on
        v.lathe((xm + e * 0.199, ys, zl), X * e, [(0.024, 0.0), (0.024, 0.016), (0.0, 0.024), (0.0, 0.0)], "steel", 8)
        v.lathe((xm + e * 0.035, s * (y_hull + 0.03), zp), Y * s, [(0.075, 0.0), (0.075, 0.020), (0.062, 0.040), (0.0, 0.040), (0.0, 0.0)], "upper", 16)
    rubber_pack(v, xm - 0.172, xm + 0.172, ys, zl)


def r35(fine=True, tag="_"):
    """Renault R35: 4.02 m long, 1.87 m wide, 2.13 m high, 0.32 m clear of the ground, 10.6 tonnes. A hull of three rounded
    steel castings bolted together, the driver a little to the left behind a hood with a door in its face; five small road
    wheels a side (the front one alone, the others in two pairs) on arms sprung by rubber rings; three return rollers;
    tracks 0.26 m wide with short links of 0.065 m; the drive at the front; the small one-man cast turret the French light
    tanks shared, a tall domed look-out on it, its door behind, and the stubby 37 mm of 1918. (Measures: the type's
    published data; the wheels' places follow from her weight on the ground, 0.92 kg to the square centimetre.)"""
    v = Works("R35", "Renault R35 light tank", "tank", tag, fine)
    v.root(hull_pivot=(0.0, 0.0, 0.62))
    hw, zg, zg2, zr = 0.655, 0.975, 0.900, 1.285      # half the hull between the tracks; the guards before and behind their step; the roof
    seg = 5 if fine else 1

    # ---- the hull: the round nose, the fighting room with its sides leaning in, the engine's room falling away; a flat tub below ---
    v.hull([(x, hw - 0.004, z) for x, z in [(-1.87, 0.62), (-1.72, 0.37), (-1.55, 0.33), (1.42, 0.33), (1.42, 0.84), (-1.87, 0.84)]], coat, bevel=0.030, segs=3)
    nose = [(1.22, 0.33), (1.50, 0.345), (1.735, 0.42), (1.885, 0.545), (1.945, 0.685), (1.925, 0.810), (1.835, 0.905), (1.66, 0.968), (1.44, 1.010), (1.22, 1.045)]
    v.extrude(flowing(nose, 4) if fine else nose[::2] + [nose[-1]], -hw, hw, coat, bevel=0.055 if fine else 0.03, segs=seg, angle=32.0)
    v.hull([(1.255, hw, 0.80), (1.255, hw, 0.99), (1.235, 0.60, 1.055), (0.76, 0.53, zr), (-0.605, 0.53, zr), (-0.605, hw, 1.02), (-0.605, hw, 0.80)], coat, bevel=0.055, segs=seg, angle=20.0)
    v.hull([(-0.600, hw - 0.002, 0.80), (-0.600, hw - 0.002, 1.015), (-0.600, 0.528, zr - 0.004), (-1.46, 0.515, 1.165), (-1.87, 0.53, 0.955), (-1.87, hw - 0.002, 0.80), (-1.46, hw - 0.002, 1.00)], coat, bevel=0.055, segs=seg, angle=20.0)
    gl = Vector((0.76 - 1.235, 0, zr - 1.055)).normalized()         # up the plate before the turret
    gn = Vector((gl.z, 0, -gl.x))
    dk = Vector((-1.46 + 0.60, 0, 1.165 - zr)).normalized()         # back along the engine's deck
    dn = Vector((dk.z, 0, -dk.x)) * -1.0
    dn = dn if dn.z > 0 else -dn
    tl = Vector((-1.87 + 1.46, 0, 0.955 - 1.165)).normalized()      # down the last of it
    tn = Vector((-tl.z, 0, tl.x))
    tn = tn if tn.z > 0 else -tn
    g_at = lambda u, y: Vector((1.235, y, 1.055)) + gl * u + gn * 0.002         # noqa: E731
    d_at = lambda u, y: Vector((-0.600, y, zr - 0.004)) + dk * u + dn * 0.002   # noqa: E731
    t_at = lambda u, y: Vector((-1.46, y, 1.165)) + tl * u + tn * 0.002         # noqa: E731
    # the driver's hood, and the door in its face that drops forward, a flap with his slits over it
    yd, xh = 0.09, 1.150
    hn = Vector((0.275, 0, 0.060)).normalized()
    v.hull([(xh, yd - 0.265, 1.055), (xh, yd + 0.265, 1.055), (xh - 0.060, yd - 0.235, 1.330), (xh - 0.060, yd + 0.235, 1.330), (0.66, yd - 0.215, 1.330), (0.66, yd + 0.215, 1.330), (0.60, yd - 0.265, 1.08), (0.60, yd + 0.265, 1.08)],
           coat, bevel=0.035, segs=seg, both=False, angle=20.0)
    v.hatch_rect("hatch_driver", "hull", Vector((xh - 0.0245, yd, 1.153)) + hn * 0.003, (0.135, 0.41), hn, Z, hinge="back", opens=100.0, thick=0.026, handle=False)
    v.use("hull")
    v.box((0.036, 0.42, 0.088), Vector((xh - 0.046, yd, 1.270)) + hn * 0.018, "upper", 0.010, turn=turn_to(hn, Vector((-hn.z, 0, hn.x))), segs=2)
    if fine:
        for y in (-0.105, 0.0, 0.105):
            v.box((0.006, 0.060, 0.010), Vector((xh - 0.046, yd + y, 1.274)) + hn * 0.037, "black", turn=turn_to(hn, Vector((-hn.z, 0, hn.x))))
        for y in (-0.15, 0.15):
            v.hinge((xh - 0.050, yd + y - 0.03, 1.324), (xh - 0.050, yd + y + 0.03, 1.324), 0.013)
        for y in (-0.225, 0.225):
            v.lathe(Vector((xh - 0.0135, yd + y * 1.03, 1.108)), hn, [(0.016, 0.0), (0.016, 0.010), (0.0, 0.016), (0.0, 0.0)], "upper", 8)
    # the joints between the castings: a thick lip each, bolted through
    def lip(a, b, up, wide=0.075, high=0.024, every=0.105):
        a, b, up = Vector(a), Vector(b), Vector(up).normalized()
        along = (b - a).normalized()
        v.box(((b - a).length, wide, high), (a + b) / 2 + up * high * 0.35, "upper", 0.009, turn=turn_to(along, up), segs=2)
        if fine:
            k = max(1, int((b - a).length / every))
            for i in range(k + 1):
                v.bolt(a.lerp(b, (i + 0.25) / (k + 0.5)) + up * high * 0.85, up, 0.014, 0.012)
    v.use("hull")
    nn = Vector((0.20, 0, 1.0))
    lip((1.285, -0.605, 1.036), (1.285, 0.605, 1.036), nn)
    lip((-0.603, -0.50, zr - 0.002), (-0.603, 0.50, zr - 0.002), Z)
    for s in (LEFT, RIGHT):
        side = Vector((0, s * 0.265, 0.125)).normalized()
        lip((1.17, s * (hw - 0.012), 1.005), (-0.55, s * (hw - 0.012), 1.005), Y * s, wide=0.050, high=0.026, every=0.135)
        lip((-0.66, s * (hw - 0.014), 0.965), (-1.50, s * (hw - 0.014), 0.945), Y * s, wide=0.050, high=0.026, every=0.135)
        lip((-0.603, s * 0.632, 1.055), (-0.603, s * 0.545, 1.245), side, wide=0.075, every=0.09)
        v.hook((1.865, s * 0.40, 0.545), X, 0.085)
        v.hook((-1.845, s * 0.44, 0.60), -X, 0.085)
    if fine:                                             # the covers over the gearbox and its brakes, on the nose
        for y in (-0.36, 0.36):
            v.lathe((1.62, y, 0.978), Vector((0.30, 0, 1.0)), [(0.018, 0.0), (0.018, 0.085), (0.004, 0.100), (-0.02, 0.100), (-0.02, 0.0)], "upper", 28)
            nut_ring(v, Vector((1.62, y, 0.978)) + Vector((0.30, 0, 1.0)).normalized() * 0.018, Vector((0.30, 0, 1.0)), 0.068, 6, r=0.009)
        for y in (-0.16, 0.16):
            v.lathe((1.938, y, 0.76), X, [(0.012, 0.0), (0.012, 0.030), (0.0, 0.036), (0.0, 0.0)], "upper", 14)
    v.headlamp((1.46, 0.79, zg), X, 0.075, stalk=0.115)

    # ---- the engine's deck: the radiator's big grille on the left, the engine's door on the right, a plate and caps behind ---------
    v.grille(d_at(0.44, 0.235) + dn * 0.002, (0.40, 0.62), dn, Y, slats=9, deep=0.026)
    v.box((0.62, 0.42, 0.018), d_at(0.44, -0.235) + dn * 0.009, "upper", 0.007, turn=turn_to(dk, dn), segs=2)
    if fine:
        for u in (0.24, 0.64):
            v.hinge(d_at(u - 0.05, -0.452) + dn * 0.016, d_at(u + 0.05, -0.452) + dn * 0.016, 0.014)
        v.handle(d_at(0.36, -0.075) + dn * 0.018, d_at(0.52, -0.075) + dn * 0.018, dn, 0.008, 0.036, "steel")
        v.louvres(d_at(0.44, -0.27) + dn * 0.018, (0.22, 0.30), dn, count=5, down=dk)
        for u in (0.17, 0.71):
            for y in (-0.10, -0.40):
                v.bolt(d_at(u, y) + dn * 0.018, dn, 0.011)
    v.box((0.30, 0.86, 0.016), t_at(0.235, 0.0) + tn * 0.008, "upper", 0.006, turn=turn_to(tl, tn))
    if fine:
        for y in (-0.38, -0.13, 0.13, 0.38):
            for u in (0.115, 0.355):
                v.bolt(t_at(u, y) + tn * 0.016, tn, 0.011)
        v.handle(t_at(0.235, -0.08) + tn * 0.016, t_at(0.235, 0.08) + tn * 0.016, tn, 0.008, 0.034, "steel")
    v.lathe(d_at(0.79, 0.36), dn, [(0.034, 0.0), (0.034, 0.045), (0.022, 0.056), (0.0, 0.058), (0.0, 0.0)], "upper", v.n(16, 6))
    # the tail plate: an inspection door, the tow hook, a small lamp
    v.box((0.018, 0.56, 0.22), (-1.876, 0.0, 0.79), "upper", 0.006)
    if fine:
        for y in (-0.24, 0.0, 0.24):
            for z in (0.70, 0.88):
                v.bolt((-1.885, y, z), -X, 0.012)
    v.box((0.10, 0.12, 0.10), (-1.90, 0.0, 0.58), "upper", 0.012)
    if fine:
        v.tube([(-1.93, 0.0, 0.60), (-1.99, 0.0, 0.61), (-2.005, 0.0, 0.565), (-1.985, 0.0, 0.525), (-1.955, 0.0, 0.535)], 0.014, "steel", 8)

    # ---- the guards: over the front half of the track, a step down behind the turret, curled at both ends -------------------
    y_out = 0.935
    for s in (LEFT, RIGHT):
        y0, y1 = s * (hw - 0.02), s * y_out
        v.slab((-0.50, y0, zg - 0.012), (1.715, y1, zg), coat, 0.004)
        v.slab((-0.500, y0, zg2 - 0.012), (-0.488, y1, zg - 0.001), coat, 0.003)
        v.slab((-1.715, y0, zg2 - 0.012), (-0.490, y1, zg2), coat, 0.004)
        curled_guard(v, [(1.705, zg - 0.006), (1.77, 0.963), (1.83, 0.940), (1.89, 0.900), (1.94, 0.850), (1.98, 0.785), (2.005, 0.710)], y0, y1)
        curled_guard(v, [(-1.705, zg2 - 0.006), (-1.77, 0.886), (-1.84, 0.860), (-1.905, 0.815), (-1.96, 0.750), (-2.005, 0.665)], y0, y1)
        if fine:
            v.slab((-0.49, y1 - s * 0.008, zg - 0.034), (1.71, y1, zg - 0.008), "upper", 0.003)       # the turned-down edge
            v.slab((-1.71, y1 - s * 0.008, zg2 - 0.034), (-0.49, y1, zg2 - 0.008), "upper", 0.003)
            for x, z in ((1.30, zg), (0.55, zg), (-0.25, zg), (-0.95, zg2), (-1.55, zg2)):
                v.plate([(x, s * hw, z - 0.013), (x, s * hw, z - 0.085), (x, s * 0.91, z - 0.024), (x, s * 0.91, z - 0.013)], 0.008, "shade")
    v.bin((-0.36, 0.700, zg), (0.42, 0.915, zg + 0.150), lid_side=Y)                      # her long tool box, left
    v.shovel((-1.62, 0.752, zg2 + 0.022), 0.0, 0.90)
    v.jack((0.72, -0.80, zg), 0.0)
    v.jack_block((0.12, -0.80, zg), (0.22, 0.18, 0.10))
    if fine:
        v.axe((-0.62, 0.905, zg2 + 0.018), 180.0, 0.72)
        v.crowbar((0.45, -0.905, zg + 0.018), 0.0, 1.10)
        v.cable([(1.28, 0.735, zg + 0.013), (1.08, 0.80, zg + 0.013), (0.86, 0.87, zg + 0.013), (0.66, 0.84, zg + 0.013), (0.54, 0.74, zg + 0.013)], 0.011)
    yx, zx = -0.800, zg2 + 0.118                          # the silencer lying along the right guard behind the step
    v.silencer((-1.52, yx, zx), (-0.72, yx, zx), 0.092, bands=3, pipe=[(-0.72, -0.60, 1.09), (-0.665, -0.68, 1.09), (-0.655, yx, zx + 0.02), (-0.73, yx, zx)], tail=((-1.50, yx, zx - 0.02), (-1.0, -0.08, -0.05)))
    if fine:
        for x in (-1.32, -0.92):
            v.slab((x - 0.016, yx - 0.055, zg2), (x + 0.016, yx + 0.055, zx - 0.060), "shade")
    v.socket("exhaust.1", (-1.66, yx - 0.02, zx - 0.02), (-1.0, -0.08, 0.05))

    # ---- the running gear: five small rubber-tyred wheels a side, the front one on an arm of its own ------------------------
    ty, r_w, thick = 0.805, 0.200, 0.026
    wz = r_w + thick
    xs = [-1.10, -0.60, -0.02, 0.48, 1.04]
    sp, idl = (1.620, 0.640, 0.262), (-1.625, 0.470, 0.236)
    v.running(xs, r_w, ty, sp, idl, rollers=[(-0.86, 0.755, 0.070), (0.03, 0.775, 0.070), (0.86, 0.785, 0.070)], wheel_z=wz,
              wheel=dict(w=0.112, tyre=0.034, double=False, bolts=6, sides=24 if fine else 14, hub=0.34, dish=0.30, cap=0.7, axle=0.0),
              sprocket_kw=dict(teeth=20, wide=0.150, tooth=0.022, bolts=8, sides=28, hub=0.42),
              idler_kw=dict(wide=0.13, kind="dish", holes=6, sides=26),
              roller_kw=dict(wide=0.11, tyre=0.014, reach=0.15, sides=16),
              track=dict(pitch=0.065, wide=0.260, thick=thick, sag=0.012, style={"kind": "plate", "horn": "twin", "horn_gap": 0.066, "horn_high": 0.042, "grouser": 0.010, "cleats": False, "bar": 0.21}))
    for letter, s in SIDES:
        rubber_bogie(v, xs[0], xs[1], s, hw, wz, fine)
        rubber_bogie(v, xs[2], xs[3], s, hw, wz, fine)
        x1, ys = xs[4], s * 0.752                        # the wheel in front: her arm's lug pushes a pack back against a stop of its own
        v.use("vehicle")
        lo, hi = sorted((s * (hw - 0.01), s * (hw + 0.045)))
        v.extrude([(x1 - 0.40, 0.34), (x1 - 0.10, 0.34), (x1 - 0.08, 0.50), (x1 - 0.20, 0.68), (x1 - 0.40, 0.68)], lo, hi, "upper", bevel=0.012)
        if fine:
            lo, hi = sorted((s * (hw + 0.020), s * (hw + 0.082)))
            crank_arm(v, x1 - 0.195, 0.415, x1, wz, x1 - 0.090, 0.605, lo, hi)
            v.lathe((x1 - 0.195, s * (hw + 0.03), 0.415), Y * s, [(0.075, 0.0), (0.075, 0.020), (0.062, 0.040), (0.0, 0.040), (0.0, 0.0)], "upper", 16)
            v.box((0.026, 0.125, 0.125), (x1 - 0.094, ys, 0.605), "upper", 0.008)
            v.box((0.040, 0.140, 0.135), (x1 - 0.375, ys, 0.605), "upper", 0.010)
            rubber_pack(v, x1 - 0.355, x1 - 0.107, ys, 0.605, discs=4)
            rim_bolts(v, f"sprocket_{letter}", sp[0], s * ty, sp[1], s, 0.076, 0.205, 12)
        else:
            v.box((0.26, 0.10, 0.10), (x1 - 0.23, ys, 0.605), "rubber")
        v.use("hull")
        v.lathe((sp[0], s * (hw - 0.03), sp[1]), Y * s, [(0.090, 0.0), (0.090, 0.150), (0.055, 0.200), (0.0, 0.215), (0.0, 0.0)], "upper", v.n(26, 8))      # the final drive's drum
        if fine:
            nut_ring(v, (sp[0], s * (hw - 0.03) + s * 0.055, sp[1]), Y * s, 0.180, 10, r=0.010)
            v.lathe((idl[0], s * (hw - 0.02), idl[1]), Y * s, [(0.085, 0.0), (0.085, 0.05), (0.04, 0.085), (0.0, 0.10), (0.0, 0.0)], "upper", 16)

    # ---- the turret: one small rounded casting, its walls leaning in; the domed look-out; the door in its back ---------------
    x0, zt = 0.04, zr
    v.ring_well((x0, 0.0, zt), 0.50)
    v.part("turret", "hull", (x0, 0.0, zt), axis=(0, 0, -1), kind="turn", note="trains all round: + to the right, clockwise seen from above; the game turns it")
    v.cast([{"z": zt + 0.018, "xc": x0, "af": 0.560, "ar": 0.610, "b": 0.545, "n": 2.75},
            {"z": zt + 0.150, "xc": x0, "af": 0.540, "ar": 0.585, "b": 0.525, "n": 2.80},
            {"z": zt + 0.310, "xc": x0, "af": 0.482, "ar": 0.520, "b": 0.472, "n": 2.90},
            {"z": zt + 0.460, "xc": x0, "af": 0.395, "ar": 0.425, "b": 0.392, "n": 2.75}], "upper", sides=v.n(60, 16), top=0.065, steps=4, between=4)
    v.lathe((x0, 0.0, zt - 0.02), Z, [(0.050, 0.50), (0.050, 0.545), (0.0, 0.545), (0.0, 0.0)], "shade", v.n(40, 12))
    roof = zt + 0.525
    xc, yc, rc = x0 - 0.045, 0.0, 0.222
    v.use("turret")
    dome = [(0.115 + math.sin(math.radians(a)) * 0.190, math.cos(math.radians(a)) * rc) for a in range(90, -1, -10 if fine else -30)]
    v.lathe((xc, yc, roof - 0.004), Z, dome + [(0.026, rc + 0.004), (0.022, rc + 0.034), (0.0, rc + 0.038), (0.0, 0.0)], "upper", v.n(40, 12))
    if fine:
        nut_ring(v, (xc, yc, roof + 0.018), Z, rc + 0.020, 10, r=0.009)
        for a in (0.0, 120.0, 240.0):                    # his three slits, each under a cast brow
            f = Vector((math.cos(math.radians(a)), math.sin(math.radians(a)), 0.0))
            c = Vector((xc, yc, roof + 0.105)) + f * (rc - 0.012)
            v.box((0.040, 0.150, 0.058), c, "upper", 0.012, turn=turn_to(f, Z), segs=2)
            v.box((0.006, 0.105, 0.012), c + f * 0.019, "black", turn=turn_to(f, Z))
        v.lathe((xc, yc, roof + 0.293), Z, [(0.024, 0.0), (0.024, 0.026), (0.012, 0.040), (0.0, 0.040), (0.0, 0.0)], "upper", 14)
        for s in (LEFT, RIGHT):                          # the gunner's sight blocks in the walls, the lifting eyes
            sn = Vector((0.16, s, 0.40)).normalized()
            v.visor(Vector((x0 + 0.13, s * 0.472, zt + 0.282)), sn, 0.17, 0.080, 0.030, brow=False)
            v.lift_eye((x0 + 0.27, s * 0.270, roof - 0.030), Vector((0.2, s * 0.3, 1)), X, 0.026)
        v.lift_eye((x0 - 0.36, 0.0, roof - 0.030), Vector((-0.4, 0, 1)), Y, 0.026)
        v.vent((x0 + 0.215, -0.13, roof - 0.004), 0.050, 0.030)
    bn = Vector((-1.0, 0, 0.42)).normalized()            # the door he climbs through and sits on, hinged at its foot
    bc = Vector((x0 - 0.528, 0.0, zt + 0.245))
    v.box((0.036, 0.420, 0.330), bc, "upper", 0.012, turn=turn_to(bn, Vector((0.42, 0, 1.0))), segs=2)
    v.hatch_rect("hatch_commander", "turret", bc + bn * 0.018, (0.285, 0.370), bn, Z, hinge="back", opens=112.0, thick=0.030)
    v.socket("commander", (x0 - 0.66, 0.0, zt + 0.24), -X, part="turret", note="the commander sits out on his door at the back of the turret")

    # ---- the gun: the short 37 mm in a rounded shield, its machine gun close on its right -----------------------------------
    tx, tz, gy, my = x0 + 0.455, zt + 0.225, 0.055, -0.120
    v.use("turret")
    fn = Vector((1.0, 0, 0.26)).normalized()
    v.box((0.050, 0.500, 0.340), Vector((tx + 0.052, 0.0, tz + 0.002)), "upper", 0.020, turn=turn_to(fn, Vector((-0.26, 0, 1.0))), segs=3)       # the thick collar cast round the opening
    if fine:
        for y in (-0.222, 0.222):
            for z in (-0.125, 0.0, 0.125):
                v.bolt(Vector((tx + 0.078 - z * 0.26, y, tz + 0.006 + z)), fn, 0.012, 0.010)
    v.part("gun", "turret", (tx, 0.0, tz), axis=(0, -1, 0), limits=[-16.0, 16.0], kind="turn", note="lifts at the trunnions: + muzzle up; the game lays it")
    v.lathe((tx, 0.0, tz), Y, [(0.200, 0.0), (0.200, 0.100), (0.190, 0.128), (0.165, 0.142), (-0.165, 0.142), (-0.190, 0.128), (-0.200, 0.100), (-0.200, 0.0)], "upper", v.n(36, 12))
    v.lathe((tx + 0.10, gy, tz), X, [(0.155, 0.0), (0.155, 0.050), (0.140, 0.062), (0.075, 0.068), (0.055, 0.088), (0.0, 0.092), (0.0, 0.0)], "upper", v.n(24, 8))
    v.lathe((tx + 0.10, my, tz), X, [(0.075, 0.0), (0.075, 0.038), (0.060, 0.050), (0.0, 0.054), (0.0, 0.0)], "upper", v.n(18, 8))
    v.mg((tx + 0.13, my, tz), X, 0.24)
    v.socket("coax", (tx + 0.40, my, tz), X, note="the turret's own machine gun")
    if fine:
        v.port(Vector((tx + 0.128, gy + 0.085, tz + 0.058)), X, 0.018)                    # the telescope's eye
    v.part("barrel", "gun", (tx + 0.22, gy, tz), slide=(-1, 0, 0), slide_limits=[0.0, 0.12], axis=(0, -1, 0), kind="slide", note="runs back along its own length when she fires (metres)")
    v.barrel((tx + 0.22, gy, tz), 0.40, 0.037, r0=0.044, r1=0.034, brake=None, steps=((0.14, 0.039),) if fine else ())
    if fine:
        v.lathe((tx + 0.555, gy, tz), X, [(0.062, 0.034), (0.062, 0.041), (0.008, 0.041), (0.0, 0.034)], "upper", 20)
    v.socket("muzzle", (tx + 0.63, gy, tz), X)
    v.m.info["bore"] = 0.037
    v.m.info["brake"] = False
    v.aerial("aerial", "hull", (-0.40, 0.80, zg), 1.5)

    # ---- sockets for what happens to her ------------------------------------------------------------------------
    v.socket("engine", d_at(0.44, 0.0) + dn * 0.05, Z, part="hull", note="engine deck: smoke and the first fire")
    v.socket("fire.1", d_at(0.44, 0.235) + dn * 0.06, Z, part="hull")
    v.socket("fire.2", (x0 - 0.62, 0.0, zt + 0.27), -X, part="turret", note="out of the turret's door")
    v.socket("fire.3", (xh + 0.03, yd, 1.17), X, part="hull", note="out of the driver's door")
    v.socket("ring", (x0, 0.0, zt), Z, part="hull", note="the turret ring: where the blast comes from when her ammunition goes")
    v.socket("hit.front", (1.95, -0.25, 0.80), X, part="hull")
    v.socket("hit.left", (0.0, hw + 0.01, 1.08), Y, part="hull")
    v.socket("hit.right", (0.0, -hw - 0.01, 1.08), -Y, part="hull")
    v.socket("hit.rear", (-1.89, 0.0, 0.85), -X, part="hull")
    v.socket("hit.turret", (x0, 0.52, zt + 0.22), Y, part="turret")
    v.socket("case", (x0 - 0.25, -0.50, zt + 0.25), -Y, part="turret", note="where the empty case is thrown out")
    for s in (LEFT, RIGHT):                              # her nation's mark on each side of the turret, behind the sight block
        v.mark(tag, (x0 - 0.17, s * 0.492, zt + 0.225), Vector((-0.14, s, 0.32)), 0.13, part="turret")
    v.tank_clips(recoil=0.11, kick=0.4, gun_low=-12.0, hatches=["hatch_commander", "hatch_driver"],
                 traverse=16.0, idle_cue="tank_idle_loop", drive_cue="light_tank_loop", gun_cue="tank_gun_01", blow=(-0.6, 2.1, 0.32, 165.0))
    v.camouflage(cell=0.58, grain=0.28 if fine else 0.60)
    return v
