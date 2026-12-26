"""The heavy tanks of the Western Allies: the M26 Pershing for America, the Churchill for Britain and the dominions,
the ARL 44 for France.

Modelled to the real types' published measurements and layout; every shape is our own mesh, made from numbers here:
nothing traced or taken from any other model. What tells each from across a field:
- the Pershing: long and low, six big wheels a side on torsion bars, boxes the length of her fenders, a wide cast turret
  with its back standing far out over the engine, a 90 mm gun with two baffles at its muzzle;
- the Churchill: the track carried right round her long square hull and out ahead of it in two horns, eleven small
  wheels a side low on the ground, a louvred box on each flank for the engine's air;
- the ARL 44: the Char B1's tall side plates and many little wheels under a big sloped welded turret with a very long gun.
"""

import math

from mathutils import Vector

from motorpool import LEFT, RIGHT, X, Y, Z, desert_swap
from tanks_any import turn_to
from tanks_ger import ROOF_MG_HOW, coat, roof_mg_swap
from tanks_uk import arc, holed_plate
from works import Works


def on_plate(p0, p1):
    """A sloped plate seen from the side, its foot at p0 and its head at p1 (x, z): the way up it, the way out of it, and
    the place `u` metres up it at `y` across."""
    up = Vector((p1[0] - p0[0], 0, p1[1] - p0[1])).normalized()
    out = Vector((up.z, 0, -up.x))
    return up, out, lambda u, y: Vector((p0[0], y, p0[1])) + up * u + out * 0.002


def skin_at(v, part, x, z, side):
    """The place on the side of `part` at x along her and z up, seen from `side`, and the way out of it (a casting's own
    curve, so that what hangs on it lies on it)."""
    tree, _ = v._skin(part)
    at, n, _, _ = tree.ray_cast(Vector((x, side * 6.0, z)), Vector((0.0, -side, 0.0)), 6.0)
    return (at, n if n.y * side > 0 else -n) if at is not None else (Vector((x, side, z)), Y * side)


def pershing(fine=True, tag="USA"):
    """M26 Pershing: 6.33 m long without her gun (8.65 m with it), 3.51 m over the fenders, 2.78 m high, 41.9 tonnes.
    The engine and the drive at the back, six wheels a side on torsion bars with five return rollers, a cast nose with
    a hump between the two drivers, the 90 mm gun."""
    v = Works("Pershing", "M26 Pershing", "tank", tag, fine)
    v.dice = 0.2
    # (the surface pass of the other heavies; her nose, turret and gun shield are castings)
    v.worn_kw = dict(shade=True, shade_deep=0.42, ground="field", layers=2, marks=0.45, gear=0.8, rim=True,
                     cast=lambda p, part: part in ("turret", "gun") or (part == "hull" and p.x > 1.7 and abs(p.y) < 1.03))
    v.m.paints["canvas"], v.m.paints["cloth"] = "66684A", "5C5E44"
    v.root(hull_pivot=(0.0, 0.0, 0.85))
    hw, zb, zg, zr, yo = 1.02, 0.44, 1.12, 1.58, 1.755         # the hull's half-width; its belly; the fenders; the roof; the fenders' edge

    # ---- the hull: flat sides from belly to roof, a rounded cast nose, the glacis at 46 degrees --------------------
    k = v.n(7, 3)
    nose = [(2.50 + 0.47 * math.cos(a) ** 0.85, 0.90 + 0.46 * math.sin(a)) for a in [math.radians(-88.0 + 90.0 * i / k) for i in range(k + 1)]]
    x_tail = -3.02
    v.extrude([(-2.72, zb)] + nose + [(2.96, 0.98), (2.35, zr), (-2.90, zr), (x_tail, zr - 0.10), (x_tail, 0.94)], -hw, hw, coat, bevel=0.035, segs=3, angle=22.0)
    gl, gn, g_at = on_plate((2.96, 0.98), (2.35, zr))          # up the glacis
    # the hump cast into her nose between the two drivers, the ventilator's hood on its head
    v.hull([(2.70, 0.17, 1.24), (2.44, 0.25, 1.50), (2.24, 0.29, zr + 0.075), (1.72, 0.29, zr + 0.075), (1.55, 0.27, zr - 0.02), (2.40, 0.33, zr - 0.06), (1.60, 0.35, zr - 0.02)],
           "upper", bevel=0.05, segs=3)
    v.vent((1.98, 0.0, zr + 0.07), 0.15, 0.05)
    # the drivers' lids, a periscope turning in each; the bow gun in its ball on the right
    for lid, s in (("hatch_driver", LEFT), ("hatch_radio", RIGHT)):
        c = Vector((1.98, s * 0.66, zr))
        v.lathe(c, Z, [(0.0, 0.0), (0.0, 0.335), (0.022, 0.32), (0.030, 0.29), (0.030, 0.0)][::-1], "upper", v.n(26, 10))
        v.hatch_round(lid, "hull", c + Z * 0.030, 0.275, Z, Y * s, thick=0.035, opens=105.0, dome=0.012)
        v.periscope(c + Vector((0.09, 0.0, 0.072)), X, (0.10, 0.15, 0.075), part=lid)
        v.use("hull")
    v.lathe(g_at(0.40, -0.52) - gn * 0.03, gn, [(0.125, 0.0), (0.125, 0.11), (0.09, 0.17), (0.03, 0.215), (0.0, 0.225), (0.0, 0.0)], "upper", v.n(26, 8))
    v.mg_ball(g_at(0.40, -0.52) + gn * 0.10, Vector((0.95, 0, 0.10)).normalized(), 0.09, socket="hull_mg", length=0.38, ring=False)
    for s in (LEFT, RIGHT):
        lamp = g_at(0.52, s * 0.86) + gn * 0.075
        v.headlamp(lamp, X, 0.066, stalk=0.06)
        v.lamp_guard(lamp + Z * 0.06, 0.068, g_at(0.52, s * 0.86), gn, Y, gl)
        v.hook((2.95, s * 0.62, 0.80), X, 0.12)
        v.hook((x_tail + 0.01, s * 0.62, 0.86), -X, 0.12)
        if fine:                                               # a shackle hanging in each of the front eyes
            v.tube([(3.03, s * 0.55, 0.78), (3.11, s * 0.55, 0.70), (3.13, s * 0.62, 0.63), (3.11, s * 0.69, 0.70), (3.03, s * 0.69, 0.78)], 0.020, "steel", 6)
            v.lift_eye(g_at(0.78, s * 0.93), gn, Y, 0.045)
    if fine:
        # the seam where the cast nose is welded to the rolled sides and roof, the siren under its hoops
        for s in (LEFT, RIGHT):
            v.weld((1.42, s * (hw + 0.002), zb + 0.08), (1.42, s * (hw + 0.002), zr - 0.04), Y * s, r=0.010)
        v.weld((1.42, -0.98, zr + 0.001), (1.42, 0.98, zr + 0.001), Z, r=0.010)
        sir = g_at(0.34, 0.80) + gn * 0.085
        v.lathe(sir - X * 0.07, X, [(0.14, 0.0), (0.14, 0.066), (0.13, 0.066), (0.11, 0.05), (0.05, 0.062), (0.0, 0.05), (0.0, 0.0)], "upper", v.n(16, 8))
        v.rod(sir - Z * 0.02, g_at(0.30, 0.80), 0.016, "upper", 6)

    # ---- the engine's deck: eight armoured grilles in two sets, a cast beam across between them -------------------
    v.slab((-1.86, -hw + 0.03, zr - 0.02), (-1.74, hw - 0.03, zr + 0.035), "upper", 0.014, segs=2)
    v.slab((-0.80, -hw + 0.03, zr - 0.02), (-0.70, hw - 0.03, zr + 0.030), "upper", 0.012, segs=2)
    for s in (LEFT, RIGHT):
        for x in (-1.02, -1.50, -2.10, -2.58):
            v.grille((x, s * 0.49, zr + 0.002), (0.88, 0.44), Z, Y, slats=7, deep=0.034, frame_w=0.045)
        if fine:
            for x0_, x1_ in ((-1.32, -1.20), (-2.40, -2.28)):
                v.hinge((x0_, s * 0.955, zr + 0.022), (x1_, s * 0.955, zr + 0.022), 0.016)
            for x in (-1.02, -1.50, -2.10, -2.58):
                v.handle((x - 0.06, s * 0.10, zr + 0.036), (x + 0.06, s * 0.10, zr + 0.036), Z, 0.008, 0.035, "steel")
                for y in (0.085, 0.905):
                    v.bolt((x + 0.16, s * y, zr + 0.036), Z, 0.013, 0.008)
                    v.bolt((x - 0.16, s * y, zr + 0.036), Z, 0.013, 0.008)
    v.lathe((-1.80, 0.0, zr + 0.03), Z, [(0.05, 0.0), (0.05, 0.05), (0.03, 0.085), (0.0, 0.09), (0.0, 0.0)], "upper", v.n(18, 8))      # the radiator's filler cap

    # ---- the tail: the exhaust's outlet high in the middle, the barrel's travel lock on the deck's edge -------------
    v.slab((x_tail - 0.022, -0.86, 1.00), (x_tail, 0.86, 1.42), "upper", 0.010)
    v.lathe((x_tail - 0.02, 0.0, 1.27), -X, [(0.10, 0.0), (0.10, 0.10), (0.06, 0.145), (0.0, 0.16), (0.0, 0.0)], "upper", v.n(24, 8))
    v.slab((x_tail - 0.24, -0.19, 1.20), (x_tail - 0.10, 0.19, 1.34), "rust", 0.030, segs=2)
    for i, s in enumerate((LEFT, RIGHT)):
        v.slab((x_tail - 0.225, s * 0.19, 1.215), (x_tail - 0.115, s * 0.196, 1.325), "black")
        v.socket(f"exhaust.{i + 1}", (x_tail - 0.20, s * 0.22, 1.28), (-0.4, s, 0.2))
    v.slab((x_tail - 0.16, -0.10, 0.70), (x_tail + 0.02, 0.10, 0.92), "upper", 0.020, segs=2)                                      # the towing pintle's block
    v.hook((x_tail - 0.14, 0.0, 0.80), -X, 0.13)
    v.slab((x_tail - 0.17, -0.80, 1.10), (x_tail - 0.02, -0.56, 1.42), "upper", 0.016, segs=2)                                     # the box with the infantry's telephone
    if fine:
        v.handle((x_tail - 0.172, -0.72, 1.36), (x_tail - 0.172, -0.64, 1.36), -X, 0.007, 0.03, "steel")
        for y in [-0.80 + 1.60 * i / 9 for i in range(10)]:
            v.bolt((x_tail - 0.022, y, 1.03), -X, 0.015, 0.010)
            v.bolt((x_tail - 0.022, y, 1.395), -X, 0.015, 0.010)
        for s in (LEFT, RIGHT):                                # a tail lamp at each corner under its hoop
            t0 = Vector((x_tail - 0.002, s * 0.93, 1.30))
            v.lathe(t0, -X, [(0.036, 0.0), (0.036, 0.022), (0.03, 0.034), (0.0, 0.034), (0.0, 0.0)], "upper", 12)
            v.lathe(t0 - X * 0.036, -X, [(0.004, 0.0), (0.0, 0.02), (0.0, 0.0)], "red", 10)
            v.tube([t0 + Y * 0.05, t0 + Y * 0.05 - X * 0.07, t0 - Y * 0.05 - X * 0.07, t0 - Y * 0.05], 0.007, "upper", 5)
    # the travel lock, folded back over the tail: two arms from their hinges to the clamp that holds the barrel
    for s in (LEFT, RIGHT):
        v.slab((-2.96, s * 0.27, zr - 0.09), (-2.86, s * 0.36, zr + 0.055), "upper", 0.010)
        v.tube([(-2.92, s * 0.315, zr + 0.03), (-3.05, s * 0.30, zr + 0.035), (-3.16, s * 0.24, zr - 0.02), (-3.18, s * 0.13, zr - 0.07)], 0.028, "upper", v.n(10, 5))
    v.lathe((-3.13, 0.0, zr - 0.08), -X, [(0.09, 0.095), (0.09, 0.135), (0.0, 0.135), (0.0, 0.095), (0.09, 0.095)], "upper", v.n(22, 8))
    if fine:
        v.bolt((-3.17, 0.13, zr - 0.02), Z, 0.022, 0.03, "steel")

    # ---- the fenders the length of her, and the boxes on them --------------------------------------------------------
    for s in (LEFT, RIGHT):
        ya, yb = s * (hw - 0.01), s * yo
        v.slab((-2.95, ya, zg - 0.012), (2.52, yb, zg), coat, 0.003)
        pts = [(2.52, zg), (2.74, zg - 0.02), (2.92, zg - 0.09), (3.04, zg - 0.21)]
        for (xa, za), (xb, zb_) in zip(pts, pts[1:]):         # carried down over the front of the track
            v.plate([(xa, ya, za), (xa, yb, za), (xb, yb, zb_), (xb, ya, zb_)][::int(s)], 0.012, "upper", 0.002)
        v.plate([(-2.95, yb, zg), (-2.95, ya, zg), (-3.13, ya, zg - 0.08), (-3.13, yb, zg - 0.08)][::int(s)], 0.012, "upper", 0.002)
        if fine:
            v.slab((-2.95, s * (yo - 0.012), zg - 0.055), (2.52, yb, zg), "upper")                                            # its turned-down edge
            for x in [-2.75 + 0.55 * i for i in range(10)]:
                v.bolt((x, yb, zg - 0.028), Y * s, 0.012, 0.008)
            for x in (-2.2, -1.1, 0.0, 1.1, 2.2):            # the brackets it stands on
                v.plate([(x, ya, zg - 0.012), (x, s * 1.58, zg - 0.012), (x, ya, zg - 0.20)][::int(s)], 0.014, "shade")
        runs = ((1.38, 2.30), (0.42, 1.32), (-0.52, 0.36), (-1.60, -0.58), (-2.70, -1.66)) if s > 0 else ((1.52, 2.30), (0.30, 1.46), (-0.78, 0.24), (-1.84, -0.84), (-2.70, -1.90))
        v.dice = 0.42                                          # (a box's plates are small: their dirt needs fewer points)
        for i, (xa, xb) in enumerate(runs):
            high = 0.36 if i % 2 == 0 else 0.33
            v.bin((xa, s * (hw + 0.045), zg), (xb, s * 1.695, zg + high), bevel=0.014, latches=2, lid_side=Y * s)
            if fine:
                for x in (xa + 0.12, xb - 0.12):             # the lid's hinges along the hull, the strap round the box
                    v.hinge((x - 0.05, s * (hw + 0.05), zg + high + 0.006), (x + 0.05, s * (hw + 0.05), zg + high + 0.006), 0.012)
        v.dice = 0.2
        if fine:                                               # the tow cable along her side above the boxes
            v.cable([(2.05, s * (hw + 0.02), 1.535), (0.9, s * (hw + 0.02), 1.520), (-0.7, s * (hw + 0.02), 1.525), (-2.2, s * (hw + 0.02), 1.518), (-2.72, s * (hw + 0.02), 1.53)], 0.015)
    if fine:                                                   # the tools strapped on the lids
        v.shovel((-1.50, 1.42, zg + 0.36), 0.0, 0.95)
        v.axe((-0.45, 1.30, zg + 0.385), 0.0, 0.80)
        v.crowbar((-0.72, -1.40, zg + 0.385), 0.0, 0.95)
        v.shovel((-1.78, -1.36, zg + 0.36), 0.0, 0.90)
        v.jerrycan((-2.05, 1.40, zg + 0.365), 90.0, lay=False)
        v.jerrycan((-2.24, 1.40, zg + 0.365), 90.0, lay=False)
        v.crate((-2.30, -1.38, zg + 0.365), (0.52, 0.32, 0.22), 0.0)
        v.roll((0.62, -1.38, zg + 0.44), (1.30, -1.36, zg + 0.44), 0.085, "canvas", straps=2)

    # ---- the running gear: six pairs of big wheels on torsion bars, five rollers, the drive at the back ---------------
    ty, r_w, thick = 1.395, 0.33, 0.045
    xs = [-1.95 + 0.78 * i for i in range(6)]
    v.running(xs, r_w, ty, (-2.62, 0.72, 0.315), (2.66, 0.70, 0.30), rollers=[(x, 0.955, 0.075) for x in (-1.88, -0.98, 0.0, 0.98, 1.86)], drive="rear", wheel_z=r_w + thick,
              wheel=dict(w=0.15, tyre=0.045, gap=0.10, bolts=10, sides=36, hub=0.36, axle=0.12, dish=0.55),
              sprocket_kw=dict(teeth=13, wide=0.46, tooth=0.045, holes=0, bolts=10, sides=30, hub=0.52),
              idler_kw=dict(wide=0.40, kind="dish", tyre=0.04, hub=0.36),
              roller_kw=dict(wide=0.34, tyre=0.02, reach=0.30),
              track=dict(pitch=0.152, wide=0.61, thick=thick, sag=0.010, style={"kind": "plate", "horn": "centre", "horn_high": 0.09, "grouser": 0.018, "cleats": True, "bar": 0.30}),
              sprung=(0.08, 0.14))
    v.use("hull")
    for s in (LEFT, RIGHT):
        # the final drive out to the sprocket, the idler's arm, each wheel's trailing arm from its bar's end
        v.lathe((-2.62, s * (hw - 0.02), 0.72), Y * s, [(0.20, 0.0), (0.20, 0.13), (0.13, 0.20), (0.05, 0.235), (0.0, 0.24), (0.0, 0.0)], "upper", v.n(26, 8))
        v.lathe((2.40, s * (hw - 0.01), 0.60), Y * s, [(0.12, 0.0), (0.12, 0.08), (0.0, 0.11), (0.0, 0.0)], "upper", v.n(18, 6))
        if fine:
            v.bolts((-2.62, s * (hw + 0.035), 0.72), Y * s, 0.212, 12, r=0.014, high=0.012)
            v.rod((2.40, s * (hw + 0.09), 0.60), (2.66, s * (hw + 0.09), 0.70), 0.05, "shade", 8)
            for i, x in enumerate(xs):
                xa = x + 0.36
                v.lathe((xa, s * (hw - 0.01), 0.53), Y * s, [(0.10, 0.0), (0.10, 0.075), (0.0, 0.10), (0.0, 0.0)], "upper", 14)
                v.rod((xa, s * (hw + 0.075), 0.53), (x, s * (hw + 0.075), r_w + thick), 0.048, "shade", 8)
                if i in (0, 1, 4, 5):                        # the shock absorbers on the first two and the last two
                    v.rod((x + 0.02, s * (hw + 0.055), 0.44), (x + 0.16, s * (hw + 0.055), 0.98), 0.034, "shade", 8)
                    v.rod((x + 0.09, s * (hw + 0.055), 0.70), (x + 0.16, s * (hw + 0.055), 0.98), 0.046, "upper", 10)
                v.slab((x - 0.09, s * hw, 0.74), (x + 0.05, s * (hw + 0.10), 0.82), "shade", 0.008)                          # the stop its arm strikes

    # ---- the turret: one long casting, its back standing out over the engine --------------------------------------------
    x0, zt, th = 0.45, zr, 0.90
    v.ring_well((x0, 0.0, zt), 0.875)
    v.part("turret", "hull", (x0, 0.0, zt), axis=(0, 0, -1), kind="turn", note="trains all round: + to the right, clockwise seen from above; the game turns it")
    v.cast([{"z": zt + 0.025, "xc": x0, "af": 1.04, "ar": 0.96, "b": 0.985, "n": 2.35},
            {"z": zt + 0.13, "xc": x0, "af": 1.15, "ar": 1.06, "b": 1.06, "n": 2.55},
            {"z": zt + 0.25, "xc": x0, "af": 1.20, "ar": 1.74, "b": 1.095, "n": 2.95},
            {"z": zt + 0.36, "xc": x0, "af": 1.21, "ar": 2.00, "b": 1.105, "n": 3.20},
            {"z": zt + 0.60, "xc": x0, "af": 1.14, "ar": 2.02, "b": 1.06, "n": 3.25},
            {"z": zt + th - 0.08, "xc": x0, "af": 1.00, "ar": 1.95, "b": 0.97, "n": 3.20}], "upper", sides=v.n(72, 16), top=0.08, roof_rings=5)
    v.lathe((x0, 0, zt - 0.03), Z, [(0.06, 0.0), (0.06, 0.92), (0.0, 0.94), (0.0, 0.0)], "shade", v.n(40, 12))
    roof = zt + th
    # the commander on the right in his ring of six thick glasses, the loader's small lid on the left
    v.lathe((x0 - 0.30, -0.47, roof - 0.03), Z, [(0.045, 0.0), (0.045, 0.40), (0.02, 0.45), (0.0, 0.47), (0.0, 0.0)], "upper", v.n(34, 10))
    cup = v.cupola((x0 - 0.30, -0.47, roof + 0.01), 0.375, 0.165, slits=6, start=0.0, wall=0.055)
    v.hatch_round("hatch_commander", "turret", cup - Z * 0.012, 0.31, Z, -X, thick=0.032, opens=105.0)
    v.periscope(cup + Vector((0.12, 0.0, 0.028)), X, (0.09, 0.13, 0.075), part="hatch_commander")
    v.socket("commander", cup + Z * -0.25, X, part="turret", note="the commander, head and shoulders out when the lid is open: this point is 0.25 under the hatch's rim, and his feet go 0.92 under it")
    v.use("turret")
    v.lathe((x0 - 0.10, 0.50, roof - 0.02), Z, [(0.035, 0.0), (0.035, 0.27), (0.0, 0.30), (0.0, 0.0)], "upper", v.n(28, 10))
    v.hatch_round("hatch_loader", "turret", (x0 - 0.10, 0.50, roof + 0.015), 0.235, Z, -X, thick=0.030, opens=100.0, dome=0.012)
    v.use("turret")
    v.vent((x0 - 1.32, 0.10, roof - 0.005), 0.16, 0.065)
    v.periscope((x0 + 0.46, 0.46, roof - 0.012), X, (0.09, 0.16, 0.085))
    v.periscope((x0 + 0.40, -0.66, roof - 0.012), X, (0.09, 0.16, 0.085))
    # the .50 heavy machine gun on its post in front of the commander's ring, where he can reach its grips
    v.roof_gun("m2", (x0 + 0.62, -0.40, roof - 0.02), arc=(-40.0, 40.0), lay=(-10.0, 20.0))
    if fine:
        at, n = skin_at(v, "turret", x0 - 0.62, zt + 0.47, LEFT)
        v.port(at, n, 0.085)
        for at in ((x0 + 0.62, 0.70), (x0 + 0.62, -0.78), (x0 - 1.62, 0.66), (x0 - 1.62, -0.66)):
            v.lift_eye((at[0], at[1], roof - 0.05), Z, X, 0.045)
        # the commander's vane sight
        v.slab((x0 + 0.55, -0.545, roof - 0.03), (x0 + 0.62, -0.537, roof + 0.05), "steel")
        spots = {}
        for s in (LEFT, RIGHT):                                # (all found on the bare casting first: a rail is not a place to hang a rail on)
            spots[s] = [skin_at(v, "turret", x0 + x, zt + z, s) for x, z in ((0.62, 0.64), (0.12, 0.64), (-0.92, 0.46), (-1.58, 0.46))]
        for s in (LEFT, RIGHT):
            (a, na), (b, nb), (c, nc), (d, nd) = spots[s]
            v.handle(a, b, (na + nb).normalized(), 0.012, 0.075)                                  # the rail the riders hold
            # the blocks of spare track the crews hung on the back of the turret, on two rails welded to the casting
            way = (d - c).normalized()
            out = (nc + nd).normalized()
            out = (out - way * out.dot(way)).normalized()
            across = out.cross(way)
            off = 0.035
            v.spare_links(c + out * off, d + out * off, 4, 0.158, 0.46, out, thick=0.036, style={"kind": "plate", "grouser": 0.018, "cleats": True, "bar": 0.30}, bar=False)
            for e in (-1.0, 1.0):
                p = across * (e * 0.245)
                q0, q1 = c + p - way * 0.03, c + p + way * 0.67
                v.box(((q1 - q0).length, 0.035, 0.022), (q0 + q1) / 2 + out * (off + 0.055), "upper", 0.004, turn=turn_to(way, out))
                for q in (q0, q1):
                    v.rod(q + out * (off + 0.055), q - out * 0.10, 0.013, "upper", 6)
        # the rack across her back with what the crew live out of: the rolled tarpaulin, packs, a ration box
        xr = x0 - 1.99
        for z in (0.24, 0.50):
            v.tube([(xr + 0.22, 0.66, zt + z), (xr - 0.30, 0.62, zt + z), (xr - 0.30, -0.62, zt + z), (xr + 0.22, -0.66, zt + z)], 0.012, "upper", 6)
        for y in (-0.60, -0.20, 0.20, 0.60):
            v.tube([(xr + 0.06, y, zt + 0.24), (xr - 0.30, y, zt + 0.24), (xr - 0.30, y, zt + 0.50)], 0.010, "upper", 5)
        v.roll((xr - 0.14, -0.60, zt + 0.365), (xr - 0.14, 0.16, zt + 0.365), 0.115, "canvas", straps=3)
        v.box((0.24, 0.36, 0.24), (xr - 0.14, 0.40, zt + 0.375), "cloth", 0.05, segs=3)
        v.roll((xr - 0.10, -0.50, zt + 0.565), (xr - 0.10, 0.10, zt + 0.565), 0.085, "cloth", straps=2)
    v.aerial("aerial", "turret", (x0 - 1.62, 0.36, roof - 0.03), 2.2)
    for s in (LEFT, RIGHT):
        at, n = skin_at(v, "turret", x0 - 0.20, zt + 0.40, s)
        v.mark("USA", at + n * 0.002, n, 0.19, part="turret")

    # ---- the gun: the 90 mm in a wide thick shield ----------------------------------------------------------------------
    tx, tz = x0 + 0.92, zt + 0.42
    v.part("gun", "turret", (tx, 0.0, tz), axis=(0, -1, 0), limits=[-10.0, 20.0], kind="turn", note="lifts at the trunnions: + muzzle up; the game lays it")
    v.hull([(tx + 0.44, 0.40, tz + 0.17), (tx + 0.44, 0.40, tz - 0.17), (tx + 0.36, 0.64, tz + 0.27), (tx + 0.36, 0.64, tz - 0.27), (tx + 0.24, 0.70, tz + 0.33), (tx + 0.24, 0.70, tz - 0.33),
            (tx + 0.05, 0.66, tz + 0.30), (tx + 0.05, 0.66, tz - 0.30)], "upper", bevel=0.045, segs=3)
    v.lathe((tx + 0.38, 0, tz), X, [(0.40, 0.0), (0.40, 0.125), (0.36, 0.150), (0.16, 0.185), (0.06, 0.245), (0.0, 0.26), (0.0, 0.0)], "upper", v.n(30, 8))        # the collar the barrel runs in
    v.mg((tx + 0.40, 0.36, tz + 0.02), X, 0.17)
    v.socket("coax", (tx + 0.60, 0.36, tz + 0.02), X)
    if fine:
        v.lathe((tx + 0.40, -0.36, tz + 0.05), X, [(0.045, 0.0), (0.045, 0.05), (0.0, 0.065), (0.0, 0.0)], "upper", 16)                                       # the gunner's telescope
        v.lathe((tx + 0.446, -0.36, tz + 0.05), X, [(0.0, 0.0), (0.0, 0.028)][::-1], "black", 12)
        for y in (-0.42, 0.42):
            v.lift_eye((tx + 0.24, y, tz + 0.325), Z, X, 0.040)
        for y in (-0.60, 0.60):
            for z in (-0.18, 0.18):
                v.bolt((tx + 0.375, y, tz + z), X, 0.018, 0.012)
    v.part("barrel", "gun", (tx + 0.72, 0.0, tz), slide=(-1, 0, 0), slide_limits=[0.0, 0.32], axis=(0, -1, 0), kind="slide", note="runs back along its own length when she fires (metres)")
    v.barrel((tx + 0.72, 0, tz), 3.28, 0.090, r0=0.112, r1=0.074, brake="double", steps=((0.34, 0.094),))
    v.socket("muzzle", (tx + 0.72 + 3.30, 0, tz), X)
    v.m.info["bore"] = 0.090

    # ---- sockets for what happens to her ------------------------------------------------------------------------------------
    v.socket("engine", (-2.10, 0.0, zr + 0.04), Z, part="hull", note="engine deck: smoke and the first fire")
    v.socket("fire.1", (-2.10, 0.49, zr + 0.04), Z, part="hull")
    v.socket("fire.2", (cup.x, cup.y, cup.z + 0.1), Z, part="turret", note="out of the commander's hatch")
    v.socket("fire.3", (1.98, 0.66, zr + 0.05), Z, part="hull", note="out of the driver's hatch")
    v.socket("ring", (x0, 0.0, zt), Z, part="hull", note="the turret ring: where the blast comes from when her ammunition goes")
    v.socket("hit.front", g_at(0.42, 0.45), gn, part="hull")
    v.socket("hit.left", (0.1, 1.70, 1.30), Y, part="hull")
    v.socket("hit.right", (0.1, -1.70, 1.30), -Y, part="hull")
    v.socket("hit.rear", (x_tail - 0.02, 0.40, 1.20), -X, part="hull")
    v.socket("hit.turret", (x0 + 0.2, 1.10, zt + 0.42), Y, part="turret")
    v.socket("case", (x0 - 0.62, 1.10, zt + 0.47), Y, part="turret", note="where the empty case is thrown out: the loader's port in the left of the turret")
    v.tank_clips(recoil=0.30, kick=0.9, gun_low=-10.0, hatches=["hatch_commander", "hatch_loader", "hatch_driver", "hatch_radio"],
                 traverse=24.0, idle_cue="tank_idle_sherman_loop", drive_cue="tank_sherman_drive_loop", gun_cue="tank_gun_02", blow=(-1.2, 3.2, 0.48, 168.0))
    v.name_place((0.85, 1.28), long=0.8, high=0.12, lines=1)                                         # her crew's name (b477): on a box on her fender
    v.m.info.setdefault("file", {})["swaps"] = {
        "how": ROOF_MG_HOW,
        "roof_mg": roof_mg_swap(["roof_mg", "roof_mg_cradle"], "on", "the .50 heavy machine gun on its post in front of the commander's hatch",
                                "1944 on", "a tank whose crew took it off")}
    return v


def churchill(fine=True, tag="UK"):
    """Churchill Mark IV (Infantry Tank Mark IV, A22): 7.44 m long, 2.74 m over the tracks and 3.25 m over the air boxes,
    2.49 m high, 39 tonnes. The engine and the drive at the back, the track carried right round her long square hull,
    eleven small paired wheels a side of which the first and the last hang clear of the ground, a cast turret with the
    6-pounder in a slot in its face."""
    v = Works("Churchill", "Churchill IV", "tank", tag, fine)
    v.dice = 0.2
    v.worn_kw = dict(shade=True, shade_deep=0.42, ground="field", layers=2, marks=0.45, gear=0.8, rim=True, cast=lambda p, part: part in ("turret", "gun"))
    v.m.paints["canvas"], v.m.paints["cloth"] = "6A6A50", "5A5A44"
    v.root(hull_pivot=(0.0, 0.0, 0.80))
    hw, zb, zr, zg = 0.78, 0.52, 1.56, 1.505                   # the hull's half-width between the tracks; belly; roof; the guards over the tracks
    ty, wide, yo = 1.09, 0.56, 1.335                           # the track's middle and width; the face of the side armour
    idl, spr = (3.30, 0.95, 0.33), (-3.32, 0.82, 0.35)
    xd = 2.02                                                  # the driver's upright plate

    # ---- the hull between the tracks: a stepped nose low between the horns, the driver's plate upright behind it ----------
    v.extrude([(-3.02, 0.64), (-2.84, zb), (2.40, zb), (2.72, 0.72), (2.72, 1.02), (xd, 1.17), (-3.06, 1.17)], -hw, hw, coat, bevel=0.014, segs=2)
    v.extrude([(-3.06, 1.15), (xd, 1.15), (xd, zr), (-2.72, zr), (-3.06, 1.30)], -hw, hw, coat, bevel=0.016, segs=2)
    gl, gn, g_at = on_plate((2.72, 1.02), (xd, 1.17))          # the shallow plate from the nose back to the driver
    # the driver on the right behind a square visor door, the gunner on the left with his Besa in its mounting
    v.box((0.055, 0.40, 0.30), (xd + 0.026, -0.36, 1.37), "upper", 0.012, segs=2)
    v.lathe((xd + 0.052, -0.36, 1.38), X, [(0.034, 0.0), (0.034, 0.085), (0.014, 0.115), (0.0, 0.12), (0.0, 0.0)], "upper", v.n(24, 8))
    v.box((0.05, 0.36, 0.30), (xd + 0.022, 0.36, 1.37), "upper", 0.014, segs=2)
    v.mg_ball((xd + 0.05, 0.36, 1.37), X, 0.095, socket="hull_mg", length=0.36, ring=False)
    if fine:
        for y in (-0.54, -0.18):
            v.hinge((xd + 0.055, y, 1.27), (xd + 0.055, y, 1.47), 0.013)
        v.box((0.008, 0.09, 0.022), (xd + 0.088, -0.36, 1.385), "glass")
        for y in [-0.72 + 1.44 * i / 10 for i in range(11)]:   # the big coned bolts that hold the outer plates to the inner
            for z in (1.205, 1.525):
                v.bolt((xd + 0.001, y, z), X, 0.018, 0.013)
        for y in [-0.70 + 1.40 * i / 8 for i in range(9)]:
            v.bolt((2.721, y, 0.765), X, 0.018, 0.013)
            v.bolt((2.721, y, 0.985), X, 0.018, 0.013)
        v.bolts((xd + 0.047, 0.36, 1.37), X, 0.140, 8, r=0.012, start=math.radians(22.5))
    for s in (LEFT, RIGHT):
        v.headlamp(g_at(0.16, s * 0.58) + gn * 0.10, X, 0.060, stalk=0.07)
        v.lift_eye((2.72, s * 0.52, 0.86), X, Y, 0.055)
        v.hook((2.71, s * 0.30, 0.70), X, 0.11)
        v.hook((-3.05, s * 0.52, 0.80), -X, 0.11)
    if fine:                                                   # the tow rope lying across her nose, two spare links beside it
        v.cable([g_at(0.10, -0.40) + gn * 0.014, g_at(0.06, -0.05) + gn * 0.014, g_at(0.14, 0.28) + gn * 0.014, g_at(0.30, 0.38) + gn * 0.014, g_at(0.44, 0.10) + gn * 0.014,
                 g_at(0.42, -0.30) + gn * 0.014], 0.014)
    # the roof over the driver and his gunner: a two-leaved lid for each, a periscope before it
    for lid, s in (("hatch_driver", RIGHT), ("hatch_gunner", LEFT)):
        v.hatch_rect(lid, "hull", (1.70, s * 0.44, zr), (0.36, 0.50), Z, X, hinge="right" if s < 0 else "left", opens=105.0, thick=0.026)
        v.use("hull")
        v.periscope((1.945, s * 0.40, zr - 0.008), X, (0.07, 0.15, 0.075))

    # ---- the panniers beside her, inside the loop of each track, and the armour that closes them ---------------------------
    front_arm = arc(idl[0], idl[1], 0.165, 0.165, -125.0, 125.0, v.n(14, 5))
    rear_arm = arc(spr[0], spr[1], 0.245, 0.245, 58.0, 302.0, v.n(16, 6))
    out = [(-2.30, 0.41), (2.34, 0.41), (2.92, 0.68)] + front_arm + [(2.94, 1.235), (2.42, 1.345), (-2.42, 1.345), (-2.92, 1.200)] + rear_arm + [(-2.86, 0.62)]
    for s in (LEFT, RIGHT):
        lo, hi = sorted((s * hw, s * (yo - 0.03)))
        v.extrude([(-2.28, 0.43), (2.30, 0.43), (2.86, 0.70), (2.86, 1.21), (2.40, 1.32), (-2.40, 1.32), (-2.86, 1.17), (-2.86, 0.64)], lo, hi, "shade")
        lo, hi = sorted((s * (yo - 0.04), s * yo))
        v.extrude(out, lo, hi, coat, bevel=0.006)
        lo, hi = sorted((s * (hw - 0.01), s * (hw + 0.022)))   # the inner cheek of each horn, off the hull's side
        v.extrude([(2.30, 0.60), (2.92, 0.68)] + front_arm + [(2.94, 1.235), (2.30, 1.30)], lo, hi, coat, bevel=0.005)
        v.extrude([(-2.70, 1.24)] + rear_arm + [(-2.70, 0.58)], lo, hi, coat, bevel=0.005)
        f = Y * s
        # the square escape door, its pistol port in the middle, hinges at its front edge
        dx, dz = 0.98, 0.92
        v.box((0.56, 0.05, 0.54), (dx, s * (yo + 0.012), dz), "upper", 0.012, segs=2)
        v.lathe((dx, s * (yo + 0.036), dz + 0.03), f, [(0.020, 0.0), (0.020, 0.075), (0.012, 0.10), (0.0, 0.105), (0.0, 0.0)], "upper", v.n(22, 8))
        # the engine's air box: upright outside, its slats in a slope on top
        ax0, ax1, ay = -1.88, -0.74, 1.622
        v.hull([(x, s * y, z) for x in (ax0, ax1) for y, z in ((yo - 0.01, 0.70), (ay, 0.78), (ay, 1.21), (yo - 0.01, 1.40))], "upper", bevel=0.012, segs=2, both=False)
        tilt = Vector((0, s * 0.19, ay - yo + 0.01)).normalized()                                                              # out of the slope
        for xa in (-1.595, -1.025):
            v.grille(Vector((xa, s * (yo + ay - 0.01) / 2, 1.305)) + tilt * 0.003, (0.52, 0.30), tilt, X, slats=6, deep=0.026, frame_w=0.03)
        if fine:
            v.hinge((dx + 0.29, s * (yo + 0.02), dz + 0.10), (dx + 0.29, s * (yo + 0.02), dz + 0.20), 0.017)
            v.hinge((dx + 0.29, s * (yo + 0.02), dz - 0.20), (dx + 0.29, s * (yo + 0.02), dz - 0.10), 0.017)
            v.handle((dx - 0.20, s * (yo + 0.037), dz - 0.07), (dx - 0.20, s * (yo + 0.037), dz + 0.07), f, 0.009, 0.045, "steel")
            for x in (ax0 + 0.08, -1.31, ax1 - 0.08):
                for z in (0.83, 1.00, 1.16):
                    v.bolt((x, s * ay, z), f, 0.015, 0.011)
            v.slab((-1.335, s * ay, 0.79), (-1.285, s * (ay + 0.010), 1.20), "upper", 0.003)
            for x in (ax0 + 0.10, ax1 - 0.10):                 # the long clamps that let the crew take the box off for a train
                v.slab((x - 0.03, s * (yo + 0.02), 0.62), (x + 0.03, s * (yo + 0.05), 0.74), "upper", 0.005)
                v.bolt((x, s * (yo + 0.05), 0.66), f, 0.020, 0.014, "steel")
            for i in range(23):                                # the coned bolts along the head and the foot of the armour, and up it
                x = -2.30 + 4.60 * i / 22
                v.bolt((x, s * yo, 1.300), f, 0.017, 0.012)
                v.bolt((x, s * yo, 0.462), f, 0.017, 0.012)
            for x in (-2.52, -0.50, 0.52, 1.50, 2.30):
                for z in (0.62, 0.78, 0.94, 1.10):
                    v.bolt((x, s * yo, z), f, 0.017, 0.012)
            for x in (0.0, 2.32):                              # where one plate of the side ends and the next begins
                v.weld((x + 0.055, s * (yo + 0.001), 0.43), (x + 0.055, s * (yo + 0.001), 1.33), f, r=0.006)
            v.lift_eye((2.70, s * yo, 1.17), f, X, 0.045)
            v.lift_eye((-2.66, s * yo, 1.14), f, X, 0.045)
        # the axle ends in the horns: the idler's with its adjuster, the final drive's round bolted cover
        v.lathe((idl[0], s * (yo - 0.005), idl[1]), f, [(0.045, 0.0), (0.045, 0.055), (0.020, 0.075), (0.020, 0.115), (0.0, 0.12), (0.0, 0.0)], "upper", v.n(20, 8))
        v.lathe((spr[0], s * (yo - 0.005), spr[1]), f, [(0.065, 0.0), (0.065, 0.10), (0.035, 0.135), (0.035, 0.205), (0.0, 0.215), (0.0, 0.0)], "upper", v.n(28, 8))
        if fine:
            v.bolts((idl[0], s * (yo + 0.015), idl[1]), f, 0.095, 6, r=0.012)
            v.bolts((spr[0], s * (yo + 0.030), spr[1]), f, 0.170, 12, r=0.013)
            v.slab((2.98, s * (yo - 0.002), 0.90), (3.14, s * (yo + 0.018), 1.00), "upper", 0.004)
            v.bolt((3.06, s * (yo + 0.018), 0.95), f, 0.030, 0.020, "steel")

    # ---- the walks over the tracks, with the boxes that ride on them (her front guards torn away, as most crews had them) ---
    for s in (LEFT, RIGHT):
        ya, yb = s * (hw - 0.01), s * (ty + wide / 2 + 0.015)
        v.slab((-2.62, ya, zg - 0.012), (1.98, yb, zg), coat, 0.003)
        v.slab((-2.62, s * (ty + wide / 2 + 0.003), zg - 0.085), (1.98, yb, zg), "upper", 0.002)
        for (xa, za), (xb, zc) in zip([(-2.62, zg), (-2.98, zg - 0.05), (-3.32, zg - 0.16)], [(-2.98, zg - 0.05), (-3.32, zg - 0.16)]):       # carried down over the drive
            v.plate([(xb, ya, zc), (xb, yb, zc), (xa, yb, za), (xa, ya, za)][::int(s)], 0.012, "upper", 0.002)
        if fine:
            for x in [-2.45 + 0.54 * i for i in range(9)]:
                v.bolt((x, yb, zg - 0.045), Y * s, 0.013, 0.009)
                v.slab((x - 0.018, ya, zg), (x + 0.018, s * (hw + 0.03), zg + 0.05), "upper", 0.003)
            for x in (-1.72, -0.60, 0.62):                     # the seams between one length of the walk and the next
                v.slab((x - 0.004, ya, zg), (x + 0.004, yb, zg + 0.0015), "shade")
        v.dice = 0.42
        v.bin((-2.58, s * 0.83, zg), (-1.86, s * 1.36, zg + 0.31), bevel=0.014, latches=2, lid_side=Y * s)
        v.dice = 0.2
    if fine:
        v.shovel((-0.20, 1.24, zg + 0.012), 0.0, 0.95)
        v.crowbar((-0.35, 1.00, zg + 0.020), 0.0, 1.25)
        v.axe((0.95, 1.12, zg + 0.012), 0.0, 0.80)
        v.shovel((0.55, -1.22, zg + 0.012), 0.0, 0.95)
        v.jack((-0.95, -1.12, zg + 0.02), 0.0)
        v.roll((-1.62, 0.96, zg + 0.10), (-0.98, 0.98, zg + 0.10), 0.095, "canvas", straps=2)
        for i in range(3):                                     # the flat two-gallon tins every British crew carried
            v.box((0.12, 0.24, 0.27), (-1.66 + 0.135 * i, -1.10, zg + 0.137), "upper", 0.014, segs=2)
            v.handle((-1.66 + 0.135 * i, -1.14, zg + 0.272), (-1.66 + 0.135 * i, -1.06, zg + 0.272), Z, 0.007, 0.022, "steel")
        v.cable([(1.80, -0.96, zg + 0.014), (1.20, -0.90, zg + 0.014), (0.10, -0.92, zg + 0.014), (-0.55, -0.90, zg + 0.014)], 0.014)

    # ---- the engine's deck: four big lids, the exhausts lying along it, the hot air's way out across the tail ----------------
    for s in (LEFT, RIGHT):
        for x in (-1.36, -2.08):
            v.box((0.68, 0.70, 0.022), (x, s * 0.385, zr + 0.010), "upper", 0.006)
            if fine:
                for d in (-0.22, 0.22):
                    v.hinge((x + d - 0.05, s * 0.735, zr + 0.024), (x + d + 0.05, s * 0.735, zr + 0.024), 0.014)
                v.handle((x - 0.07, s * 0.09, zr + 0.021), (x + 0.07, s * 0.09, zr + 0.021), Z, 0.008, 0.035, "steel")
                for cx in (-0.30, 0.30):
                    for cy in (0.08, 0.68):
                        v.bolt((x + cx, s * cy, zr + 0.021), Z, 0.013, 0.009)
        v.lathe((-1.02, s * 0.36, zr - 0.005), Z, [(0.02, 0.0), (0.02, 0.085), (0.0, 0.10), (0.0, 0.0)], "upper", v.n(18, 8))
        v.tube([(-1.02, s * 0.36, zr), (-1.02, s * 0.36, zr + 0.06), (-1.07, s * 0.36, zr + 0.115), (-1.16, s * 0.36, zr + 0.125), (-1.30, s * 0.36, zr + 0.125)], 0.042, "rust", v.n(12, 5))
        v.silencer((-1.28, s * 0.36, zr + 0.135), (-2.06, s * 0.36, zr + 0.135), 0.105, bands=2)
        v.tube([(-2.05, s * 0.36, zr + 0.125), (-2.40, s * 0.36, zr + 0.125), (-2.74, s * 0.36, zr + 0.115), (-2.88, s * 0.36, zr + 0.05)], 0.040, "rust", v.n(12, 5))
        v.hull([(-2.85, s * 0.36 + d, zr + 0.075 + e) for d in (-0.045, 0.045) for e in (-0.035, 0.035)] + [(-3.14, s * 0.36 + d, zr - 0.10 + e) for d in (-0.13, 0.13) for e in (-0.016, 0.016)],
               "rust", bevel=0.006, both=False)                # the fishtail
        v.box((0.004, 0.23, 0.020), (-3.1425, s * 0.36, zr - 0.10), "black")
        v.socket(f"exhaust.{1 if s > 0 else 2}", (-3.18, s * 0.36, zr - 0.12), (-1.0, 0, -0.35))
        if fine:
            for x in (-1.45, -1.90):
                v.slab((x - 0.02, s * 0.30, zr + 0.01), (x + 0.02, s * 0.42, zr + 0.06), "shade")
    v.grille((-2.565, 0.0, zr + 0.002), (1.46, 0.22), Z, Y, slats=4, deep=0.030, frame_w=0.035)
    if fine:
        for y in (-0.10, 0.10):
            v.lathe((-0.99, y, zr), Z, [(0.030, 0.0), (0.030, 0.05), (0.0, 0.06), (0.0, 0.0)], "upper", 14)
    # the tail: the gearbox's round covers, the towing hook, a box, the lamp that lights the man behind
    for s in (LEFT, RIGHT):
        v.lathe((-3.058, s * 0.42, 1.00), -X, [(0.022, 0.0), (0.022, 0.145), (0.0, 0.16), (0.0, 0.0)], "upper", v.n(26, 8))
        if fine:
            v.bolts((-3.080, s * 0.42, 1.00), -X, 0.120, 10, r=0.013)
            for y in (0.10, 0.70):
                v.bolt((-3.06, s * y, 1.235), -X, 0.017, 0.012)
                v.bolt((-3.055, s * y, 0.72), -X, 0.017, 0.012)
    v.slab((-3.17, -0.09, 0.80), (-3.03, 0.09, 1.00), "upper", 0.014, segs=2)
    v.hook((-3.16, 0.0, 0.90), -X, 0.13)
    if fine:
        v.slab((-3.17, 0.56, 1.05), (-3.055, 0.76, 1.24), "upper", 0.010)
        v.lathe((-3.062, -0.68, 1.15), -X, [(0.05, 0.0), (0.05, 0.028), (0.0, 0.034), (0.0, 0.0)], "upper", 12)
        v.lathe((-3.112, -0.68, 1.15), -X, [(0.003, 0.0), (0.0, 0.018), (0.0, 0.0)], "red", 10)

    # ---- the running gear: eleven little paired wheels a side, each on its own springs; the top run slides on skids -------------
    r_w, thick = 0.127, 0.042
    xs = [-2.25 + 0.45 * i for i in range(11)]
    up = {0: 0.10, 10: 0.13}
    v.running(xs, r_w, ty, spr, idl, rollers=[(x, 1.345, 0.055) for x in (-2.44, -1.22, 0.0, 1.22, 2.44)], drive="rear", wheel_z=r_w + thick,
              wheel=dict(w=0.060, tyre=0.0, gap=0.11, bolts=0, sides=24, hub=0.42, axle=0.0, kind="steel"),
              sprocket_kw=dict(teeth=12, wide=0.40, tooth=0.045, holes=0, bolts=10, sides=30, hub=0.5),
              idler_kw=dict(wide=0.36, kind="dish", tyre=0.0, hub=0.40),
              roller_kw=dict(wide=0.30, tyre=0.0, reach=0.16),
              track=dict(pitch=0.206, wide=wide, thick=thick, sag=0.012, style={"kind": "plate", "horn": "centre", "horn_high": 0.055, "grouser": 0.022, "cleats": True, "bar": 0.26}),
              sprung=(0.05, 0.09), raised=up)
    v.use("hull")
    for s in (LEFT, RIGHT):
        for i, x in enumerate(xs):
            z = r_w + thick + up.get(i, 0.0)
            v.slab((x - 0.045, s * (ty - 0.045), z - 0.03), (x + 0.045, s * (ty + 0.045), 0.46), "shade", 0.006)                      # the pillar between a pair
            if fine:
                v.slab((x - 0.040, s * (ty + 0.125), z - 0.035), (x + 0.040, s * (ty + 0.150), 0.45), "upper", 0.006)               # the outer guide
                v.bolt((x, s * (ty + 0.150), z), Y * s, 0.024, 0.014, "steel")
                for d in (-0.085, 0.085):                      # her springs, seen between the wheels and the armour's foot
                    prof = [(0.44, 0.0)]
                    for k in range(5):
                        zk = 0.44 - k * (0.44 - z - 0.02) / 5.0
                        prof += [(zk, 0.034), (zk - 0.014, 0.034), (zk - 0.018, 0.024)]
                    prof += [(z + 0.02, 0.024), (z + 0.02, 0.0)]
                    v.lathe((x + d, s * (ty + 0.150), 0.0), Z, prof, "steel", 8)

    # ---- the turret: a cast box with rounded corners and an upright face, the gun in a slot in it ----------------------------------
    x0, zt, th = 0.55, zr, 0.72
    v.ring_well((x0, 0.0, zt), 0.69)
    v.part("turret", "hull", (x0, 0.0, zt), axis=(0, 0, -1), kind="turn", note="trains all round: + to the right, clockwise seen from above; the game turns it")
    v.cast([{"z": zt + 0.025, "xc": x0, "af": 0.80, "ar": 0.86, "b": 0.77, "n": 2.5},
            {"z": zt + 0.115, "xc": x0, "af": 0.96, "ar": 1.12, "b": 0.90, "n": 3.6},
            {"z": zt + 0.36, "xc": x0, "af": 0.98, "ar": 1.22, "b": 0.925, "n": 4.2},
            {"z": zt + th - 0.06, "xc": x0, "af": 0.93, "ar": 1.18, "b": 0.86, "n": 4.0}], "upper", sides=v.n(72, 16), top=0.06, roof_rings=4)
    v.lathe((x0, 0, zt - 0.03), Z, [(0.06, 0.0), (0.06, 0.74), (0.0, 0.76), (0.0, 0.0)], "shade", v.n(36, 12))
    roof = zt + th
    xf, gz = x0 + 0.985, zt + 0.385
    # the thick lip cast round the slot, the dark of the slot behind it
    v.slab((xf - 0.03, -0.37, gz - 0.165), (xf - 0.004, 0.37, gz + 0.165), "black")
    for z in (-1, 1):
        v.slab((xf - 0.10, -0.50, gz + z * 0.150), (xf + 0.050, 0.50, gz + z * 0.225), "upper", 0.022, segs=3)
    for y in (-1, 1):
        v.slab((xf - 0.10, y * 0.355, gz - 0.222), (xf + 0.049, y * 0.50, gz + 0.222), "upper", 0.022, segs=3)
    # the commander at the back on the left in his ring, the loader's two-leaved lid on the right
    v.lathe((x0 - 0.42, 0.36, roof - 0.02), Z, [(0.035, 0.0), (0.035, 0.36), (0.0, 0.39), (0.0, 0.0)], "upper", v.n(30, 10))
    cup = v.cupola((x0 - 0.42, 0.36, roof + 0.008), 0.315, 0.10, slits=0)
    v.hatch_round("hatch_commander", "turret", cup - Z * 0.012, 0.255, Z, Y, thick=0.028, opens=105.0, split=True)
    v.socket("commander", cup + Z * -0.25, X, part="turret", note="the commander, head and shoulders out when the lid is open: this point is 0.25 under the hatch's rim, and his feet go 0.92 under it")
    v.use("turret")
    for a in (-25.0, 25.0):
        d = Vector((math.cos(math.radians(a)), math.sin(math.radians(a)), 0))
        v.periscope(Vector((x0 - 0.42, 0.36, roof + 0.085)) + d * 0.29, d, (0.055, 0.13, 0.075))
    v.hatch_rect("hatch_loader", "turret", (x0 - 0.30, -0.42, roof), (0.58, 0.42), Z, X, hinge="right", opens=105.0, thick=0.026)
    v.use("turret")
    v.periscope((x0 + 0.46, 0.44, roof - 0.012), X, (0.08, 0.16, 0.085))
    v.periscope((x0 + 0.46, -0.44, roof - 0.012), X, (0.08, 0.16, 0.085))
    v.vent((x0 + 0.34, 0.0, roof - 0.008), 0.135, 0.06)
    # the big stowage box on the turret's back, balancing the gun
    v.dice = 0.42
    v.bin((x0 - 1.62, -0.60, zt + 0.17), (x0 - 1.17, 0.60, zt + 0.60), bevel=0.020, latches=3, lid_side=-X)
    v.dice = 0.2
    if fine:
        v.slab((x0 + 0.60, 0.40, roof - 0.01), (x0 + 0.66, 0.408, roof + 0.055), "steel")                                        # the vane sight
        for at in ((x0 + 0.66, 0.66), (x0 + 0.66, -0.66), (x0 - 0.98, 0.62), (x0 - 0.98, -0.62)):
            v.lift_eye((at[0], at[1], roof - 0.035), Z, X, 0.042)
        bomb, way = Vector((x0 + 0.62, -0.20, roof - 0.01)), Vector((0.55, 0, 0.83)).normalized()                                  # the smoke bomb thrower's mouth
        v.lathe(bomb, way, [(0.075, 0.0), (0.075, 0.034), (0.0, 0.040), (0.0, 0.0)], "upper", 14)
        v.lathe(bomb + way * 0.0762, way, [(0.0, 0.0), (0.0, 0.026)][::-1], "black", 12)
        spots = {s: [skin_at(v, "turret", x0 + x, zt + z, s) for x, z in ((-0.18, 0.36), (-0.36, 0.38), (-0.94, 0.38))] for s in (LEFT, RIGHT)}
        for s in (LEFT, RIGHT):
            (p, np), (c, nc), (d, nd) = spots[s]
            v.port(p, np, 0.075)
            # two spare links hung on the turret's side: more iron between the crew and the enemy
            way = (d - c).normalized()
            o = (nc + nd).normalized()
            o = (o - way * o.dot(way)).normalized()
            v.spare_links(c + o * 0.030, d + o * 0.030, 3, 0.206, 0.50, o, thick=0.036, style={"kind": "plate", "grouser": 0.022, "cleats": True, "bar": 0.26}, bar=False)
            across = o.cross(way)
            for e in (-1.0, 1.0):
                q0, q1 = c + across * (e * 0.262) - way * 0.02, c + across * (e * 0.262) + way * 0.62
                v.box(((q1 - q0).length, 0.030, 0.020), (q0 + q1) / 2 + o * 0.075, "upper", 0.004, turn=turn_to(way, o))
                for q in (q0, q1):
                    v.rod(q + o * 0.075, q - o * 0.10, 0.012, "upper", 6)
        v.roll((x0 - 1.40, -0.50, zt + 0.665), (x0 - 1.40, 0.34, zt + 0.665), 0.075, "canvas", straps=2)
    v.aerial("aerial", "turret", (x0 - 1.02, -0.30, roof - 0.01), 2.2)
    v.aerial("aerial_b", "turret", (x0 - 1.02, 0.02, roof - 0.01), 1.1)
    for s in (LEFT, RIGHT):
        at, n = skin_at(v, "turret", x0 + 0.38, zt + 0.40, s)
        v.mark(tag if tag != "_" else "UK", at + n * 0.002, n, 0.16, part="turret")

    # ---- the gun: the 6-pounder in its shield behind the slot, the Besa on its left ---------------------------------------------------
    tx = xf + 0.028 - 0.30
    v.part("gun", "turret", (tx, 0.0, gz), axis=(0, -1, 0), limits=[-12.0, 20.0], kind="turn", note="lifts at the trunnions: + muzzle up; the game lays it")
    v.lathe((tx, 0, gz), Y, [(0.345, 0.0), (0.345, 0.30), (-0.345, 0.30), (-0.345, 0.0)], "upper", v.n(48, 14))
    v.lathe((tx + 0.28, 0, gz), X, [(0.10, 0.0), (0.10, 0.088), (0.085, 0.100), (0.0, 0.112), (0.0, 0.0)], "upper", v.n(26, 8))
    v.mg((tx + 0.27, 0.185, gz), X, 0.20)
    v.socket("coax", (tx + 0.50, 0.185, gz), X)
    if fine:
        v.lathe((tx + 0.295, 0.285, gz + 0.03), X, [(0.012, 0.0), (0.012, 0.030), (0.0, 0.040), (0.0, 0.0)], "upper", 14)
        v.lathe((tx + 0.308, 0.285, gz + 0.03), X, [(0.0, 0.0), (0.0, 0.020)][::-1], "black", 10)
    v.part("barrel", "gun", (tx + 0.36, 0.0, gz), slide=(-1, 0, 0), slide_limits=[0.0, 0.26], axis=(0, -1, 0), kind="slide", note="runs back along its own length when she fires (metres)")
    v.barrel((tx + 0.36, 0, gz), 1.92, 0.057, r0=0.072, r1=0.045, brake=None, steps=((0.42, 0.058),))
    v.lathe((tx + 0.36 + 1.92, 0, gz), -X, [(0.13, 0.044), (0.13, 0.060), (0.012, 0.060), (0.0, 0.054), (0.0, 0.034)], "upper", v.n(24, 8))                      # the weight at her muzzle
    v.socket("muzzle", (tx + 0.36 + 1.94, 0, gz), X)
    v.m.info["bore"] = 0.057
    v.m.info["brake"] = False

    # ---- sockets for what happens to her ------------------------------------------------------------------------------------
    v.socket("engine", (-1.75, 0.0, zr + 0.04), Z, part="hull", note="engine deck: smoke and the first fire")
    v.socket("fire.1", (-1.36, 0.10, zr + 0.04), Z, part="hull")
    v.socket("fire.2", (cup.x, cup.y, cup.z + 0.1), Z, part="turret", note="out of the commander's hatch")
    v.socket("fire.3", (1.70, -0.44, zr + 0.05), Z, part="hull", note="out of the driver's hatch")
    v.socket("ring", (x0, 0.0, zt), Z, part="hull", note="the turret ring: where the blast comes from when her ammunition goes")
    v.socket("hit.front", (xd, 0.0, 1.36), X, part="hull")
    v.socket("hit.left", (0.25, yo, 0.92), Y, part="hull")
    v.socket("hit.right", (0.25, -yo, 0.92), -Y, part="hull")
    v.socket("hit.rear", (-3.06, 0.10, 1.10), -X, part="hull")
    v.socket("hit.turret", (x0 + 0.1, 0.92, zt + 0.36), Y, part="turret")
    v.socket("case", (x0 - 0.18, -0.92, zt + 0.36), -Y, part="turret", note="where the empty case is thrown out: the loader's port in the right of the turret")
    v.tank_clips(recoil=0.22, kick=0.5, gun_low=-12.0, hatches=["hatch_commander", "hatch_loader", "hatch_driver", "hatch_gunner"],
                 traverse=24.0, idle_cue="tank_idle_loop", drive_cue="tank_loop", gun_cue="tank_gun_01", blow=(-1.0, 2.8, 0.42, 166.0))
    v.name_place((0.02, 0.95), long=0.85, high=0.13, lines=1)                                       # her crew's name (b477): on the side armour between the door and the air box
    v.m.info.setdefault("file", {})["swaps"] = {"how": "paint: put the chosen coat's colours in place of the paints of the same names.", "paint": desert_swap(tag)}
    return v


def arl44(fine=True, tag="FRA"):
    """ARL 44: drawn in secret from 1940 on and built by the Char B1's own makers; 10.53 m long with her gun, 3.40 m wide,
    3.20 m high, 50 tonnes. The engine and the drive at the back, seventeen little steel wheels a side behind long
    armoured skirts, 120 mm of sloped front, a big welded turret with the 90 mm gun."""
    v = Works("ARL44", "ARL 44", "tank", tag, fine)
    v.dice = 0.2
    v.worn_kw = dict(shade=True, shade_deep=0.42, ground="field", layers=2, marks=0.45, gear=0.8, rim=True, cast=lambda p, part: part == "gun")
    v.m.paints["canvas"], v.m.paints["cloth"] = "6E6A50", "5C5A42"
    v.root(hull_pivot=(0.0, 0.0, 0.90))
    hw, zb, zg, zr = 1.11, 0.46, 1.30, 1.80                    # the hull's half-width; her belly; the guards over the tracks; the roof
    ty, wide, yo = 1.395, 0.50, 1.700                          # the track's middle and width; the skirt's face
    idl, spr = (3.02, 0.86, 0.35), (-3.02, 0.80, 0.35)

    # ---- the hull: a long narrow box, its nose a beak under a front plate at 45 degrees, the engine's roof falling to the tail --
    v.extrude([(-3.04, 0.80), (-2.86, zb), (2.62, zb), (3.10, 0.80), (3.42, 1.12), (2.74, zr), (-1.12, zr), (-3.26, 1.56), (-3.40, 1.42)], -hw, hw, coat, bevel=0.018, segs=2, angle=10.0)
    gl, gn, g_at = on_plate((3.42, 1.12), (2.74, zr))          # up the front plate
    dk = Vector((-3.26 + 1.12, 0, 1.56 - zr)).normalized()     # back along the engine's roof
    dn = Vector((dk.z, 0, -dk.x))
    d_at = lambda u, y: Vector((-1.12, y, zr)) + dk * u + dn * 0.002      # noqa: E731
    tl = Vector((-3.04 + 3.40, 0, 0.80 - 1.42)).normalized()              # down the undercut tail
    tn = Vector((tl.z, 0, -tl.x))
    t_at = lambda u, y: Vector((-3.40, y, 1.42)) + tl * u + tn * 0.002    # noqa: E731
    # the driver's look-out block let into the head of the front plate on the left, the machine gun's ball on the right
    v.hull([(2.98, 0.22, 1.60), (2.98, 0.78, 1.60), (2.86, 0.24, 1.855), (2.86, 0.76, 1.855), (2.50, 0.24, 1.855), (2.50, 0.76, 1.855), (2.50, 0.22, 1.78), (2.50, 0.78, 1.78)], "upper", bevel=0.022, segs=2, both=False)
    v.box((0.010, 0.30, 0.030), (2.925, 0.50, 1.735), "glass", turn=turn_to(Vector((0.43, 0, -0.9)), Vector((0.9, 0, 0.43))))
    v.lathe(g_at(0.52, -0.52) - gn * 0.02, gn, [(0.07, 0.0), (0.07, 0.13), (0.04, 0.165), (0.0, 0.17), (0.0, 0.0)], "upper", v.n(26, 8))
    v.mg_ball(g_at(0.52, -0.52) + gn * 0.07, Vector((0.97, 0, 0.12)).normalized(), 0.085, socket="hull_mg", length=0.34, ring=False)
    for lid, y in (("hatch_driver", 0.56), ("hatch_radio", -0.56)):
        c = Vector((2.12, y, zr))
        v.lathe(c, Z, [(0.028, 0.0), (0.028, 0.29), (0.0, 0.32), (0.0, 0.0)], "upper", v.n(26, 10))
        v.hatch_round(lid, "hull", c + Z * 0.026, 0.255, Z, Y if y > 0 else -Y, thick=0.030, opens=105.0, dome=0.012)
        v.use("hull")
        v.periscope((2.56, y - 0.06 if y < 0 else 0.50, zr + (0.045 if y > 0 else -0.01)), X, (0.08, 0.16, 0.08))
    for s in (LEFT, RIGHT):
        v.lift_eye(g_at(0.10, s * 0.62), gn, Y, 0.065)
        v.hook((3.22, s * 0.62, 0.90), Vector((0.8, 0, -0.55)).normalized(), 0.13)
        v.hook(t_at(0.46, s * 0.70), -X, 0.13)
        if fine:
            v.tube([(3.32, s * 0.55, 0.86), (3.42, s * 0.55, 0.77), (3.44, s * 0.62, 0.70), (3.42, s * 0.69, 0.77), (3.32, s * 0.69, 0.86)], 0.021, "steel", 6)
    if fine:
        # the seams where plate meets plate, and the spare links laid across the foot of the front plate
        for s in (LEFT, RIGHT):
            v.weld((3.36, s * (hw + 0.002), 1.12), (2.72, s * (hw + 0.002), 1.76), Y * s, r=0.011)
            v.weld((2.60, s * (hw + 0.002), zg + 0.05), (2.60, s * (hw + 0.002), zr - 0.05), Y * s, r=0.008)
        v.weld(g_at(0.958, -1.05), g_at(0.958, 1.05), gn, r=0.010)
        v.spare_links(g_at(0.20, -0.42) + gn * 0.030, g_at(0.20, 0.42) + gn * 0.030, 4, 0.21, 0.30, gn, thick=0.032, style={"kind": "plate", "grouser": 0.018, "cleats": False}, bar=False)
        for u in (0.035, 0.365):
            v.box((0.022, 0.96, 0.030), g_at(u, 0.0) + gn * 0.062, "upper", 0.004, turn=turn_to(gl, gn))
            for y in (-0.46, 0.46):
                v.rod(g_at(u, y), g_at(u, y) + gn * 0.066, 0.013, "upper", 6)

    # ---- the engine's roof: two round fans under their gratings, doors ahead of them, the slatted air way at the tail -------------
    for s in (LEFT, RIGHT):
        v.box((0.66, 0.92, 0.022), d_at(0.46, s * 0.54) + dn * 0.010, "upper", 0.006, turn=turn_to(dk, dn))
        v.lathe(d_at(1.22, s * 0.54), dn, [(0.030, 0.36), (0.030, 0.41), (0.0, 0.43), (0.0, 0.36)], "upper", v.n(34, 12))
        v.fan_grille(d_at(1.22, s * 0.54) + dn * 0.004, 0.37, up=dn, bars=7)
        v.grille(d_at(1.86, s * 0.54) + dn * 0.002, (0.92, 0.40), dn, Y, slats=6, deep=0.030, frame_w=0.040)
        if fine:
            v.handle(d_at(0.62, s * 0.30) + dn * 0.021, d_at(0.62, s * 0.46) + dn * 0.021, dn, 0.008, 0.035, "steel")
            for u in (0.24, 0.68):
                v.hinge(d_at(u - 0.05, s * 1.005) + dn * 0.020, d_at(u + 0.05, s * 1.005) + dn * 0.020, 0.014)
            for du in (-0.28, 0.28):
                for y in (0.13, 0.95):
                    v.bolt(d_at(0.46 + du, s * y) + dn * 0.020, dn, 0.013, 0.009)
    if fine:
        v.lathe(d_at(0.84, 0.0), dn, [(0.035, 0.0), (0.035, 0.07), (0.0, 0.085), (0.0, 0.0)], "upper", 16)
        v.weld(d_at(0.02, -1.05), d_at(0.02, 1.05), dn, r=0.009)
    # the undercut tail: the gearbox's bolted cover, the towing hook, the jack on its brackets, a lamp
    v.box((0.40, 0.80, 0.025), t_at(0.34, 0.0) + tn * 0.012, "upper", 0.008, turn=turn_to(tl, tn))
    v.slab((-3.42, -0.10, 0.82), (-3.10, 0.10, 1.00), "upper", 0.016, segs=2)
    v.hook((-3.40, 0.0, 0.91), -X, 0.14)
    if fine:
        for y in (-0.35, -0.12, 0.12, 0.35):
            for u in (0.17, 0.51):
                v.bolt(t_at(u, y) + tn * 0.025, tn, 0.017, 0.012)
        v.lathe((-3.40, 0.92, 1.44), -X, [(0.05, 0.0), (0.05, 0.030), (0.0, 0.036), (0.0, 0.0)], "upper", 12)
        v.lathe((-3.45, 0.92, 1.44), -X, [(0.003, 0.0), (0.0, 0.020), (0.0, 0.0)], "red", 10)
        v.cable([(-3.36, 0.75, 1.50), (-3.44, 0.45, 1.33), (-3.44, 0.0, 1.27), (-3.44, -0.45, 1.33), (-3.36, -0.75, 1.50)], 0.015)

    # ---- the guards over the tracks, the length of her, and what rides on them --------------------------------------------------------
    for s in (LEFT, RIGHT):
        ya, yb = s * (hw - 0.01), s * (yo + 0.004)
        v.slab((-3.00, ya, zg - 0.014), (2.96, yb, zg), coat, 0.003)
        for pts in ([(2.96, zg), (3.18, zg - 0.03), (3.37, zg - 0.12), (3.50, zg - 0.27)], [(-3.00, zg), (-3.22, zg - 0.04), (-3.40, zg - 0.15)]):
            for (xa, za), (xb, zc) in zip(pts, pts[1:]):       # carried down round each end of the track
                q = [(xa, ya, za), (xa, yb, za), (xb, yb, zc), (xb, ya, zc)][::int(s)]
                v.plate(q if xb > xa else q[::-1], 0.013, "upper", 0.002)
        v.dice = 0.42
        v.bin((1.62, s * 1.18, zg), (2.52, s * 1.66, zg + 0.34), bevel=0.014, latches=2, lid_side=Y * s)
        v.bin((0.10, s * 1.18, zg), (0.92, s * 1.66, zg + 0.30), bevel=0.014, latches=2, lid_side=Y * s)
        v.dice = 0.2
        # the silencer along the back of each guard, in its perforated guard's straps
        v.tube([(-1.18, s * (hw - 0.02), 1.60), (-1.18, s * 1.26, 1.58), (-1.24, s * 1.38, 1.54), (-1.36, s * 1.41, 1.50)], 0.050, "rust", v.n(12, 5))
        v.silencer((-1.36, s * 1.41, 1.49), (-2.62, s * 1.41, 1.49), 0.150, bands=3)
        v.tube([(-2.60, s * 1.41, 1.49), (-2.86, s * 1.41, 1.49), (-3.02, s * 1.43, 1.53), (-3.14, s * 1.46, 1.60)], 0.050, "rust", v.n(12, 5))
        v.lathe((-3.145, s * 1.4615, 1.603), Vector((-0.8, s * 0.2, 0.47)), [(0.004, 0.0), (0.004, 0.040), (0.0, 0.041), (0.0, 0.0)], "black", 12)
        v.socket(f"exhaust.{1 if s > 0 else 2}", (-3.18, s * 1.47, 1.62), (-0.8, s * 0.2, 0.45))
        lamp = Vector((2.80, s * 1.42, zg + 0.15))
        v.headlamp(lamp, X, 0.080, stalk=0.14)
        if fine:
            for x in (-1.60, -2.38):
                v.slab((x - 0.025, s * 1.32, zg), (x + 0.025, s * 1.50, zg + 0.07), "shade")
            for x in [-2.80 + 0.70 * i for i in range(9)]:     # the brackets off the hull
                v.plate([(x, ya, zg), (x, s * (hw + 0.10), zg), (x, ya, zg + 0.10)][::int(s)], 0.014, "upper")
    if fine:
        v.shovel((-0.42, 1.52, zg + 0.012), 0.0, 0.95)
        v.crowbar((-0.40, 1.30, zg + 0.020), 0.0, 1.10)
        v.axe((1.27, 1.42, zg + 0.012), 90.0, 0.42)
        v.jack((-0.55, -1.42, zg + 0.02), 0.0)
        v.shovel((-0.20, -1.25, zg + 0.012), 0.0, 0.95)
        v.jerrycan((1.18, -1.40, zg + 0.005), 90.0)
        v.jerrycan((1.37, -1.40, zg + 0.005), 90.0)
        v.roll((0.16, 1.42, zg + 0.40), (0.86, 1.42, zg + 0.40), 0.095, "canvas", straps=2)

    # ---- the armoured skirts: three long plates a side over the wheels' heads, two openings cut to reach the suspension ----------------
    outline = [(-2.44, 0.40), (2.42, 0.40), (2.92, 0.62), (3.16, 0.86), (3.12, 1.16), (3.02, zg - 0.02), (-3.02, zg - 0.02), (-3.16, 1.06), (-3.10, 0.70), (-2.90, 0.52)]
    holes = [[(c - 0.40, 0.60), (c - 0.34, 0.54), (c + 0.34, 0.54), (c + 0.40, 0.60), (c + 0.40, 1.00), (c + 0.34, 1.06), (c - 0.34, 1.06), (c - 0.40, 1.00)] for c in (1.28, -1.28)]
    for s in (LEFT, RIGHT):
        holed_plate(v, outline, holes, s * yo, 0.030, "upper", bevel=0.005)
        f = Y * s
        if fine:
            for c in (1.28, -1.28):                            # a lip of steel round each opening
                ring = [(c - 0.42, 0.59), (c - 0.35, 0.52), (c + 0.35, 0.52), (c + 0.42, 0.59), (c + 0.42, 1.01), (c + 0.35, 1.08), (c - 0.35, 1.08), (c - 0.42, 1.01)]
                v.tube([(x, s * (yo + 0.004), z) for x, z in ring], 0.013, "upper", 6, closed=True)
            for x in (0.0, 2.44, -2.44):                       # where one plate ends and the next begins, a bolted strap behind it
                v.slab((x - 0.006, s * (yo - 0.01), 0.42), (x + 0.006, s * (yo + 0.0015), zg - 0.03), "shade")
                for z in (0.50, 0.70, 0.90, 1.10):
                    for d in (-0.055, 0.055):
                        v.bolt((x + d, s * yo, z), f, 0.017, 0.012)
            for x in [-2.90 + 0.42 * i for i in range(15)]:
                v.bolt((x + 0.02, s * yo, 1.215), f, 0.017, 0.012)
        else:
            for c in (1.28, -1.28):
                v.slab((c - 0.38, s * yo, 0.57), (c + 0.38, s * (yo + 0.003), 1.03), "black")
        # the hub caps of the end wheels
        for (hx, hz, _), r in ((idl, 0.13), (spr, 0.17)):
            v.lathe((hx, s * (yo - 0.002), hz), f, [(0.05, 0.0), (0.045, r * 0.55), (0.018, r), (0.0, r * 1.04), (0.0, 0.0)], "upper", v.n(22, 8))
            if fine:
                v.bolts((hx, s * (yo + 0.018), hz), f, r * 0.80, 8, r=0.012)

    # ---- the running gear -----------------------------------------------------------------------------------------------------------------
    r_w, thick = 0.135, 0.036
    xs = [-2.50 + 5.00 * i / 16 for i in range(17)]
    v.running(xs, r_w, ty, spr, idl, rollers=[(x, 1.055, 0.095) for x in (-1.75, 0.0, 1.75)], drive="rear", wheel_z=r_w + thick,
              wheel=dict(w=0.070, tyre=0.0, gap=0.08, bolts=0, sides=16, hub=0.45, axle=0.12, kind="steel"),
              sprocket_kw=dict(teeth=13, wide=0.40, tooth=0.042, holes=0, bolts=8, sides=28, hub=0.45),
              idler_kw=dict(wide=0.38, kind="spoke", spokes=8),
              roller_kw=dict(wide=0.26, tyre=0.0, reach=0.16),
              track=dict(pitch=0.21, wide=wide, thick=thick, sag=0.010, style={"kind": "plate", "horn": "centre", "horn_high": 0.06, "grouser": 0.022, "cleats": True, "bar": 0.24}))
    v.use("vehicle")
    for s in (LEFT, RIGHT):
        yb = s * (ty + 0.115)
        for i in range(0, 16, 2):                              # the beam joining each pair of wheels, its hanger and spring up behind the skirt
            c = (xs[i] + xs[i + 1]) / 2
            v.slab((xs[i] - 0.03, yb, 0.12), (xs[i + 1] + 0.03, yb + s * 0.024, 0.225), "shade", 0.006)
            v.slab((c - 0.05, yb, 0.17), (c + 0.05, yb + s * 0.045, 0.56), "shade", 0.006)
            if fine:
                v.lathe((c, yb - s * 0.115, 0.0), Z, [(0.80, 0.0)] + [q for k in range(6) for q in ((0.80 - 0.07 * k, 0.062), (0.77 - 0.07 * k, 0.062), (0.755 - 0.07 * k, 0.046))] + [(0.38, 0.046), (0.38, 0.0)], "steel", 10)
                if i % 4 == 0:                                 # the beam that carries two pairs
                    v.slab((c - 0.06, yb - s * 0.02, 0.50), (c + 0.625 + 0.06, yb + s * 0.03, 0.60), "shade", 0.008)
    v.use("hull")
    for s in (LEFT, RIGHT):
        v.lathe((spr[0], s * (hw - 0.01), spr[1]), Y * s, [(0.07, 0.0), (0.07, 0.17), (0.0, 0.20), (0.0, 0.0)], "upper", v.n(24, 8))
        v.lathe((idl[0], s * (hw - 0.01), idl[1]), Y * s, [(0.07, 0.0), (0.07, 0.10), (0.0, 0.12), (0.0, 0.0)], "upper", v.n(18, 6))

    # ---- the turret: flat plates welded, leaning in, a long tail over the engine ---------------------------------------------------------------
    x0, zt, th = 0.36, zr, 1.00
    v.ring_well((x0, 0.0, zt), 0.98)
    v.part("turret", "hull", (x0, 0.0, zt), axis=(0, 0, -1), kind="turn", note="trains all round: + to the right, clockwise seen from above; the game turns it")
    v.lathe((x0, 0, zt - 0.03), Z, [(0.075, 0.0), (0.075, 1.03), (0.0, 1.05), (0.0, 0.0)], "shade", v.n(44, 14))
    low = [(1.10, 0.66), (0.62, 1.10), (-0.72, 1.16)]
    wide_ = [(1.24, 0.64), (0.72, 1.17), (-0.82, 1.21), (-1.86, 0.90), (-1.96, 0.72)]
    head = [(0.98, 0.52), (0.60, 0.84), (-0.80, 0.90), (-1.74, 0.68), (-1.80, 0.56)]
    pts = [(x0 + x, y, zt + 0.045) for x, y in low] + [(x0 + x, y, zt + 0.30) for x, y in wide_] + [(x0 + x, y, zt + th) for x, y in head]
    v.hull(pts, "upper", bevel=0.022, segs=2, angle=8.0)
    roof = zt + th
    # the commander at the left in his ring of glasses, the loader's lid on the right, one more in the tail to load her through
    cup = v.cupola((x0 - 0.42, 0.42, roof - 0.005), 0.36, 0.20, slits=8, start=0.0, wall=0.055)
    v.hatch_round("hatch_commander", "turret", cup - Z * 0.012, 0.295, Z, -X, thick=0.032, opens=105.0, dome=0.022)
    v.socket("commander", cup + Z * -0.25, X, part="turret", note="the commander, head and shoulders out when the lid is open: this point is 0.25 under the hatch's rim, and his feet go 0.92 under it")
    v.use("turret")
    v.lathe((x0 - 0.36, -0.44, roof - 0.005), Z, [(0.022, 0.0), (0.022, 0.29), (0.0, 0.31), (0.0, 0.0)], "upper", v.n(28, 10))
    v.hatch_round("hatch_loader", "turret", (x0 - 0.36, -0.44, roof + 0.015), 0.255, Z, -X, thick=0.028, opens=100.0, dome=0.012)
    v.use("turret")
    v.vent((x0 + 0.26, -0.04, roof - 0.005), 0.17, 0.075)
    v.vent((x0 - 1.42, 0.0, roof - 0.005), 0.14, 0.060)
    v.periscope((x0 + 0.56, 0.42, roof - 0.005), X, (0.09, 0.18, 0.095))
    v.periscope((x0 + 0.52, -0.46, roof - 0.005), X, (0.09, 0.18, 0.095))
    if fine:
        for at in ((x0 + 0.76, 0.52), (x0 + 0.76, -0.52), (x0 - 1.56, 0.58), (x0 - 1.56, -0.58)):
            v.lift_eye((at[0], at[1], roof - 0.004), Z, X, 0.048)
        spots = {s: [skin_at(v, "turret", x0 + x, zt + z, s) for x, z in ((0.44, 0.66), (-0.16, 0.66), (-0.98, 0.52), (-1.64, 0.52), (-0.62, 0.62))] for s in (LEFT, RIGHT)}
        for s in (LEFT, RIGHT):
            (a, na), (b, nb), (c, nc), (d, nd), (p, np) = spots[s]
            v.handle(a, b, (na + nb).normalized(), 0.012, 0.075)
            v.port(p, np, 0.080)
            way = (d - c).normalized()
            o = (nc + nd).normalized()
            o = (o - way * o.dot(way)).normalized()
            across = o.cross(way)
            v.spare_links(c + o * 0.030, d + o * 0.030, 3, 0.21, 0.44, o, thick=0.032, style={"kind": "plate", "grouser": 0.018, "cleats": True, "bar": 0.24}, bar=False)
            for e in (-1.0, 1.0):
                q0, q1 = c + across * (e * 0.232) - way * 0.02, c + across * (e * 0.232) + way * 0.64
                v.box(((q1 - q0).length, 0.030, 0.020), (q0 + q1) / 2 + o * 0.070, "upper", 0.004, turn=turn_to(way, o))
                for q in (q0, q1):
                    v.rod(q + o * 0.070, q - o * 0.06, 0.012, "upper", 6)
        # the rack behind the tail: the net and the tarpaulin
        xr = x0 - 1.93
        for z in (0.24, 0.52):
            v.tube([(xr + 0.14, 0.58, zt + z), (xr - 0.30, 0.56, zt + z), (xr - 0.30, -0.56, zt + z), (xr + 0.14, -0.58, zt + z)], 0.012, "upper", 6)
        for y in (-0.54, -0.18, 0.18, 0.54):
            v.tube([(xr + 0.02, y, zt + 0.24), (xr - 0.30, y, zt + 0.24), (xr - 0.30, y, zt + 0.52)], 0.010, "upper", 5)
        v.roll((xr - 0.15, -0.50, zt + 0.375), (xr - 0.15, 0.50, zt + 0.375), 0.125, "canvas", straps=3)
    v.aerial("aerial", "turret", (x0 - 1.58, -0.36, roof - 0.004), 2.2)
    for s in (LEFT, RIGHT):
        at, n = skin_at(v, "turret", x0 + 0.22, zt + 0.44, s)
        v.mark("FRA" if tag == "_" else tag, at + n * 0.002, n, 0.17, part="turret")

    # ---- the gun: the navy's 90 mm in a deep rounded shield --------------------------------------------------------------------------------------------
    tx, tz = x0 + 1.02, zt + 0.50
    v.part("gun", "turret", (tx, 0.0, tz), axis=(0, -1, 0), limits=[-10.0, 20.0], kind="turn", note="lifts at the trunnions: + muzzle up; the game lays it")
    v.lathe((tx, 0, tz), Y, [(0.60, 0.0), (0.60, 0.20), (0.58, 0.30), (0.52, 0.365), (0.42, 0.385), (-0.42, 0.385), (-0.52, 0.365), (-0.58, 0.30), (-0.60, 0.20), (-0.60, 0.0)], "upper", v.n(44, 14))
    v.lathe((tx + 0.24, 0, tz), X, [(0.62, 0.0), (0.62, 0.118), (0.58, 0.132), (0.34, 0.165), (0.20, 0.225), (0.08, 0.31), (0.0, 0.34), (0.0, 0.0)], "upper", v.n(36, 10))
    v.mg((tx + 0.30, -0.40, tz + 0.04), X, 0.22)
    v.socket("coax", (tx + 0.54, -0.40, tz + 0.04), X)
    if fine:
        v.lathe((tx + 0.375, 0.42, tz + 0.05), X, [(0.022, 0.0), (0.022, 0.045), (0.0, 0.055), (0.0, 0.0)], "upper", 16)
        v.lathe((tx + 0.398, 0.42, tz + 0.05), X, [(0.0, 0.0), (0.0, 0.028)][::-1], "black", 12)
        for y in (-0.30, 0.30):
            v.lift_eye((tx + 0.02, y, tz + 0.385), Z, Y, 0.045)
    v.part("barrel", "gun", (tx + 0.80, 0.0, tz), slide=(-1, 0, 0), slide_limits=[0.0, 0.34], axis=(0, -1, 0), kind="slide", note="runs back along its own length when she fires (metres)")
    v.barrel((tx + 0.80, 0, tz), 4.86, 0.090, r0=0.115, r1=0.072, brake="double", steps=((0.40, 0.095),))
    v.socket("muzzle", (tx + 0.80 + 4.88, 0, tz), X)
    v.m.info["bore"] = 0.090

    # ---- sockets for what happens to her ------------------------------------------------------------------------------------
    v.socket("engine", d_at(1.22, 0.0) + dn * 0.05, Z, part="hull", note="engine deck: smoke and the first fire")
    v.socket("fire.1", d_at(1.22, 0.54) + dn * 0.05, Z, part="hull")
    v.socket("fire.2", (cup.x, cup.y, cup.z + 0.1), Z, part="turret", note="out of the commander's hatch")
    v.socket("fire.3", (2.12, 0.56, zr + 0.05), Z, part="hull", note="out of the driver's hatch")
    v.socket("ring", (x0, 0.0, zt), Z, part="hull", note="the turret ring: where the blast comes from when her ammunition goes")
    v.socket("hit.front", g_at(0.60, 0.0), gn, part="hull")
    v.socket("hit.left", (0.2, yo, 0.90), Y, part="hull")
    v.socket("hit.right", (0.2, -yo, 0.90), -Y, part="hull")
    v.socket("hit.rear", t_at(0.1, 0.30), -X, part="hull")
    v.socket("hit.turret", (x0, 1.10, zt + 0.46), Y, part="turret")
    v.socket("case", (x0 - 0.62, -1.04, zt + 0.62), -Y, part="turret", note="where the empty case is thrown out: the port in the right of the turret")
    v.tank_clips(recoil=0.32, kick=0.8, gun_low=-10.0, hatches=["hatch_commander", "hatch_loader", "hatch_driver", "hatch_radio"],
                 traverse=18.0, idle_cue="tank_idle_loop", drive_cue="tank_loop", gun_cue="tank_gun_02", blow=(-1.2, 3.0, 0.46, 166.0))
    v.name_place((1.30, 1.70), long=0.8, high=0.13, lines=1)                                         # her name (b477): every French heavy tank had one
    return v
