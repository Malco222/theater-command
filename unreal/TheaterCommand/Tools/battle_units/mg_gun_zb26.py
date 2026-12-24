"""The Chinese section's light machine gun, the ZB vz. 26 (7.92 mm, bought from Brno and made at home from 1927 on):
our own drawing to period proportions, built from mg_guns.py's simple solids at the three levels of a soldier file, in
the weapon bone's frame (metres, x along the bore toward the muzzle, y to the gunner's right, z up, the origin where the
rifleman's right fist closes on his rifle's wrist).

What makes it this gun and no other: the STRAIGHT 20-round box magazine standing upright on TOP of the receiver (the
British gun that came of it has a curved one), the barrel ribbed with cooling fins along nearly all its length, and the
long gas cylinder under it that runs on almost to the flash hider. The rest: the wooden butt with its shoulder strap, the
wooden pistol grip, the sights set off to the left of the magazine, the carrying handle on the barrel's back end, the
bipod on the gas cylinder's front. It feeds from the top, so nothing hangs under it but the grip and the guard.

    python3 mg_gun_zb26.py      the gun's size at each level
"""
import math

import numpy as np

import mg_guns as mg
from mg_gun_bren import block

# ---- the gun's measures along it (1.16 m from the butt plate to the flash hider's mouth)
HEEL = -0.345                # (the butt plate's back)
MUZZLE = 0.816               # (the flash hider's mouth)
BODY0, BODY1 = -0.100, 0.236  # (the receiver)
BODY_A = 0.0235              # (half across)
BODY_TOP, BODY_LOW = 0.027, -0.046   # (its top and its underside over the bore)
MAG_X = 0.122                # (the magazine's middle along the gun)
MAG_W, MAG_HY, MAG_TOP = 0.083, 0.0140, 0.178   # (fore and aft, half across, its top over the bore)
FIN0, FIN1 = 0.262, 0.668    # (the barrel's finned length)
FIN_R0, FIN_R1 = 0.0195, 0.0165   # (the fins' rim from the bore at either end)
GAS_Z, GAS_R = -0.034, 0.0110
GAS_END = 0.690              # (the gas block: 13 cm behind the mouth, the front sight on the same band of the barrel)
HINGE_X = 0.625              # (the bipod's sleeve on the gas cylinder)
HIDER0 = 0.742               # (where the flash hider's cone begins)
SIGHT_Y, SIGHT_Z = -0.029, 0.058   # (the sights' line, off to the left of the magazine)


def groove(b, x, wide=0.0095, flats=5, lift=0.0008):
    """The dark gap between two cooling fins: a band over the top five flats of the finned barrel's eight-sided rim (the
    gas cylinder and the folded legs hide the rest from below)."""
    pc = mg.Piece("steel", dark=True)
    rows = []
    for at in (x, x + wide):
        r = FIN_R0 + (FIN_R1 - FIN_R0) * (at - FIN0) / (FIN1 - FIN0) + lift
        turns = [math.pi / 8 + math.pi / 4 * (k - 1) for k in range(flats + 1)]
        rows.append([pc.pt((at, r * math.cos(a), b + r * math.sin(a))) for a in turns])
    for k in range(flats):
        pc.quad(rows[0][k], rows[1][k], rows[1][k + 1], rows[0][k + 1])
    return mg.orient(pc, axis="x")


def zb26():
    """The ZB vz. 26 as a section's gunner carries it on its bipod: 1.16 m."""
    g = mg.Gun("zb26", "ZB vz. 26")
    b = mg.BORE
    s2 = 1.0 / math.sqrt(2.0)                               # (a four-sided loft's sides stand this far in of its corners)
    g.paints = {}                                           # (steel and the rifle's wood only: no cartridge shows)
    g.muzzle = np.array((MUZZLE, 0.0, b))
    under = GAS_Z - GAS_R                                   # (the gas cylinder's underside over the bore)
    g.hinge = mg.hinge_of(b, under, HINGE_X)
    le = mg.leg_end(g.hinge)
    A = BODY_A
    upright = [(MAG_X - MAG_W / 2, b + BODY_TOP + 0.006), (MAG_X + MAG_W / 2, b + BODY_TOP + 0.006),
               (MAG_X + MAG_W / 2 + 0.004, b + MAG_TOP), (MAG_X - MAG_W / 2 + 0.004, b + MAG_TOP)]

    # ------------------------------------------------------------------------------------------ near (LOD0) ----
    # --- the butt, its steel plate, and the shoulder strap folded forward on its comb
    g.add("near", mg.loft_x([(HEEL + 0.005, 0.0, b - 0.038, 0.0205, 0.062), (-0.265, 0.0, b - 0.031, 0.0215, 0.054),
                             (-0.175, 0.0, b - 0.0215, 0.0200, 0.0435), (BODY0 + 0.010, 0.0, b - 0.012, 0.0180, 0.032)],
                            10, "wood", e=2.8, cap0=False, cap1=False))
    g.add("near", mg.loft_x([(HEEL, 0.0, b - 0.038, 0.0200, 0.062), (HEEL + 0.006, 0.0, b - 0.038, 0.0215, 0.0635)], 8,
                            "steel", e=2.8, cap1=False))
    g.add("near", mg.box((HEEL + 0.002, -0.011, b + 0.0205), (-0.262, 0.011, b + 0.0260), "steel"))
    # --- the receiver, the trigger housing under its rear, the magazine's rim, the catch behind it
    g.add("near", mg.loft_x([(BODY0, 0.0, b - 0.011, 0.0205, 0.032), (-0.030, 0.0, b - 0.0095, A, 0.0365),
                             (BODY1, 0.0, b - 0.0095, A, 0.0365)], 8, "steel", e=10.0))
    g.add("near", mg.box((-0.048, -0.0170, b - 0.052), (0.092, 0.0170, b - 0.045), "steel"))
    g.add("near", mg.box((MAG_X - 0.049, -0.0195, b + BODY_TOP - 0.001), (MAG_X + 0.049, 0.0195, b + BODY_TOP + 0.007),
                         "steel"))
    g.add("near", mg.box((MAG_X - 0.063, -0.008, b + BODY_TOP - 0.001), (MAG_X - 0.049, 0.008, b + BODY_TOP + 0.020),
                         "steel"))
    # (the cocking handle and its slot on the right, the change lever on the left)
    g.add("near", mg.box((0.186, A, b - 0.031), (0.212, A + 0.022, b - 0.020), "steel"))
    g.add("near", mg.slot((0.122, A, b - 0.026), (0, 1, 0), (1, 0, 0), 0.060, 0.0032, n_end=1))
    g.add("near", block((0.010, -A - 0.006, b - 0.038), (0.042, -A, b - 0.030), "steel"))
    # --- the magazine: a straight flat-sided box, a pressed rib down each side, its floor plate a lip round its top
    g.add("near", mg.slab_y(upright, MAG_HY, "steel", ch=0.0025))
    for side in (-1.0, 1.0):
        g.add("near", mg.slot((MAG_X + 0.002, side * MAG_HY, b + 0.108), (0, side, 0), (0.03, 0, 1.0), 0.052, 0.0032,
                              n_end=1))
    g.add("near", block((MAG_X - MAG_W / 2 + 0.001, -MAG_HY - 0.0015, b + MAG_TOP - 0.001),
                        (MAG_X + MAG_W / 2 + 0.007, MAG_HY + 0.0015, b + MAG_TOP + 0.006), "steel"))
    # --- the rear sight on its bracket on the receiver's left
    g.add("near", mg.box((-0.078, -A - 0.012, b + 0.004), (-0.034, -A, b + BODY_TOP + 0.002), "steel"))
    g.add("near", block((-0.064, SIGHT_Y - 0.008, b + BODY_TOP + 0.002), (-0.058, SIGHT_Y + 0.008, b + SIGHT_Z + 0.009),
                        "steel"))
    # --- the pistol grip, the trigger guard, the trigger
    gt = np.array((-0.016, 0.0, b - 0.047))
    ga = np.array((-0.36, 0.0, -0.933))
    ga /= np.linalg.norm(ga)
    g.add("near", mg.loft_path([gt, gt + ga * 0.054, gt + ga * 0.104], [(1, 0, 0.40)] * 3,
                               [(0.0140, 0.0180), (0.0152, 0.0195), (0.0142, 0.0185)], 8, "wood", e=2.6, cap0=False))
    g.add("near", mg.loft_path([np.array((0.084, 0.0, b - 0.050)), np.array((0.066, 0.0, b - 0.089)),
                                np.array((0.027, 0.0, b - 0.089)), np.array((0.001, 0.0, b - 0.073))], [(0, 1, 0)] * 4,
                               [(0.0035, 0.006)] * 4, 3, "steel", cap0=False, cap1=False))
    g.add("near", mg.loft_path([np.array((0.046, 0.0, b - 0.051)), np.array((0.039, 0.0, b - 0.075))], [(0, 1, 0)] * 2,
                               [(0.003, 0.0045)] * 2, 3, "steel", cap0=False, cap1=False))
    g.grips["pistol"] = {"at": gt + ga * 0.052, "axis": ga}
    # --- the barrel: its nut, the fins' rim with the dark gaps between them, then plain to the flash hider
    g.add("near", mg.loft_x([(BODY1, 0.0, b, 0.0215, 0.0215), (FIN0, 0.0, b, 0.0215, 0.0215)], 8, "steel", cap0=False,
                            cap1=False))
    g.add("near", mg.loft_x([(FIN0, 0.0, b, FIN_R0, FIN_R0), (FIN1, 0.0, b, FIN_R1, FIN_R1)], 8, "steel", cap0=False))
    for k in range(16):
        g.add("near", groove(b, 0.302 + 0.0225 * k))
    g.add("near", mg.loft_x([(FIN1, 0.0, b, 0.0125, 0.0125), (HIDER0, 0.0, b, 0.0115, 0.0115)], 6, "steel", cap0=False,
                            cap1=False))
    # (the carrying handle: an arm up and out to the left from the barrel's nut, the wooden grip running forward)
    h0, h1 = np.array((0.284, -0.042, b + 0.034)), np.array((0.392, -0.054, b + 0.046))
    g.add("near", mg.loft_path([np.array((0.258, -0.012, b + 0.012)), h0], [(0, 0, 1)] * 2, [(0.005, 0.005)] * 2, 3,
                               "steel", cap0=False, cap1=False))
    g.add("near", mg.loft_path([h0, 0.5 * (h0 + h1), h1], [(0, 0, 1)] * 3,
                               [(0.0120, 0.0120), (0.0138, 0.0138), (0.0120, 0.0120)], 6, "wood"))
    # --- the long gas cylinder, the gas block, the bipod's sleeve
    g.add("near", mg.loft_x([(BODY1, 0.0, b + GAS_Z, GAS_R, GAS_R), (GAS_END, 0.0, b + GAS_Z, GAS_R, GAS_R)], 6, "steel",
                            cap0=False, cap1=False))
    g.add("near", mg.box((GAS_END - 0.014, -0.0125, b + under - 0.001), (GAS_END + 0.012, 0.0125, b + 0.006), "steel"))
    g.add("near", mg.loft_x([(HINGE_X - 0.017, 0.0, b + GAS_Z, GAS_R + 0.0035, GAS_R + 0.0035),
                             (HINGE_X + 0.017, 0.0, b + GAS_Z, GAS_R + 0.0035, GAS_R + 0.0035)], 6, "steel", cap0=False,
                            cap1=False))
    # --- the front sight on its arm over the gas block, the blade between its guards
    f0, f1 = GAS_END - 0.012, GAS_END + 0.008
    fm = 0.5 * (f0 + f1)
    g.add("near", mg.loft_path([np.array((fm, -0.006, b + 0.008)), np.array((fm, SIGHT_Y, b + 0.040))], [(1, 0, 0)] * 2,
                               [(0.0045 / s2, 0.010 / s2)] * 2, 4, "steel", cap0=False, cap1=False))
    for y in (-0.0072, 0.0072):
        g.add("near", block((f0, SIGHT_Y + y - 0.0013, b + 0.038), (f1, SIGHT_Y + y + 0.0013, b + SIGHT_Z + 0.005), "steel"))
    # --- the flash hider: a collar, then a cone flaring to its mouth, the mouth dark
    g.add("near", mg.loft_x([(HIDER0 - 0.008, 0.0, b, 0.0145, 0.0145), (HIDER0 + 0.006, 0.0, b, 0.0145, 0.0145),
                             (HIDER0 + 0.010, 0.0, b, 0.0125, 0.0125), (MUZZLE, 0.0, b, 0.0205, 0.0205)], 8, "steel",
                            cap0=False, cap1=True, dark_caps=(False, True)))
    mg.folded_bipod(g, "near", b, under)
    # --- where hands go: along the folded legs; the gun's underside from the butt's toe to the flash hider; the butt's
    # underside
    g.grips["legs"] = [(np.array((le, 0.0, b + under - 0.012)), np.array((HINGE_X - 0.020, 0.0, b + under - 0.008)))]
    line = [(HEEL + 0.015, b - 0.098), (-0.230, b - 0.073), (BODY0, b - 0.044), (-0.048, b - 0.052), (0.092, b - 0.052),
            (0.102, b + BODY_LOW), (BODY1, b + BODY_LOW), (le, b + under - 0.012), (HINGE_X - 0.020, b + under - 0.008),
            (HINGE_X + 0.012, b + under - 0.008), (GAS_END + 0.012, b + under), (GAS_END + 0.016, b - 0.0135),
            (HIDER0, b - 0.0125), (MUZZLE, b - 0.0205)]
    g.grips["under"] = [(np.array((x0, 0.0, z0)), np.array((x1, 0.0, z1))) for (x0, z0), (x1, z1) in zip(line, line[1:])]
    g.grips["butt"] = [(np.array((HEEL + 0.015, 0.0, b - 0.098)), np.array((BODY0, 0.0, b - 0.044)))]
    g.grips["keep_out"] = None                 # (fed from the top: nothing hangs under it or on its left)
    g.grips["hip_l_at"] = 0.30                 # (from the hip: his left fist under the gas cylinder, short of the legs)
    g.grips["kneel_l_at"] = 0.19               # (kneeling: his left fist under the receiver's front)
    g.grips["park"] = (0.060, 0.0, b - 0.012)  # (the middle of the receiver's solid)

    # ------------------------------------------------------------------------------------------- mid (LOD1) ----
    g.add("mid", mg.loft_x([(HEEL, 0.0, b - 0.038, 0.0205 / s2, 0.062 / s2), (-0.230, 0.0, b - 0.0265, 0.0205 / s2, 0.0485 / s2),
                            (BODY0, 0.0, b - 0.012, 0.0180 / s2, 0.032 / s2)], 4, "wood", cap1=False, phase=math.pi / 4))
    g.add("mid", mg.loft_x([(BODY0, 0.0, b - 0.0095, A / s2, 0.0365 / s2), (BODY1, 0.0, b - 0.0095, A / s2, 0.0365 / s2)], 4,
                           "steel", phase=math.pi / 4))
    g.add("mid", mg.slab_y([(x, max(z, b + BODY_TOP + 0.001)) for x, z in upright], MAG_HY, "steel"))
    g.add("mid", mg.loft_path([gt - ga * 0.010, gt + ga * 0.104], [(1, 0, 0.40)] * 2, [(0.0148, 0.019)] * 2, 4, "wood",
                              cap0=False))
    g.add("mid", mg.loft_x([(BODY1, 0.0, b, 0.0190, 0.0190), (FIN1, 0.0, b, 0.0160, 0.0160)], 6, "steel", cap0=False,
                           cap1=False))
    g.add("mid", mg.loft_x([(FIN1, 0.0, b, 0.0125, 0.0125), (HIDER0, 0.0, b, 0.0120, 0.0120), (MUZZLE, 0.0, b, 0.0205, 0.0205)],
                           4, "steel", cap0=False, cap1=True, dark_caps=(False, True)))
    g.add("mid", mg.loft_x([(BODY1, 0.0, b + GAS_Z, GAS_R, GAS_R), (GAS_END, 0.0, b + GAS_Z + 0.005, GAS_R, 0.016)], 3, "steel",
                           cap0=False, phase=math.pi / 2))
    g.add("mid", mg.loft_path([np.array((0.262, -0.014, b + 0.014)), h0, h1], [(0, 0, 1)] * 3,
                              [(0.005, 0.005), (0.013, 0.013), (0.013, 0.013)], 3, "wood", cap0=False))
    mg.folded_bipod(g, "mid", b, under)

    # ------------------------------------------------------------------------------------------- far (LOD2) ----
    # (boxes, as the British gun's: the butt three-sided, the magazine's top closed, for the game looks down on him)
    c3 = math.cos(math.pi / 6)
    g.add("far", mg.loft_x([(HEEL, 0.0, b - 0.038 + 0.062 / 3, 0.0205 / c3, 0.062 * 4 / 3),
                            (BODY0 + 0.015, 0.0, b - 0.011 + 0.032 / 3, 0.0180 / c3, 0.032 * 4 / 3)], 3, "wood", cap0=False,
                           cap1=False, phase=math.pi / 6))
    g.add("far", mg.loft_x([(BODY0, 0.0, b - 0.0095, A / s2, 0.0365 / s2), (BODY1, 0.0, b - 0.0095, A / s2, 0.0365 / s2)], 4,
                           "steel", cap0=False, cap1=False, phase=math.pi / 4))
    top = np.array((MAG_X + 0.004, 0.0, b + MAG_TOP))
    g.add("far", mg.loft_path([np.array((MAG_X, 0.0, b + BODY_TOP - 0.004)), top], [(1, 0, 0)] * 2,
                              [(MAG_HY / s2, MAG_W / 2 / s2)] * 2, 4, "steel", cap0=False, cap1=False))
    lid = mg.Piece("steel")
    lid.quad(*[lid.pt(top + np.array((u * MAG_W / 2, v * MAG_HY, 0.0))) for (u, v) in ((-1, -1), (1, -1), (1, 1), (-1, 1))])
    g.add("far", mg.orient(lid, normal=(0.0, 0.0, 1.0)))
    g.add("far", mg.loft_x([(BODY1, 0.0, b - 0.012, 0.018, 0.032), (MUZZLE, 0.0, b - 0.002, 0.015, 0.019)], 3, "steel",
                           cap0=False, cap1=False, phase=math.pi / 2))
    for side in (-1.0, 1.0):
        gp = mg.Piece("wood")
        dx = np.array((0.018, 0.0, 0.0))
        gp.quad(*[gp.pt(p) for p in (gt - ga * 0.010 + dx, gt + ga * 0.102 + dx, gt + ga * 0.102 - dx, gt - ga * 0.010 - dx)])
        g.add("far", mg.orient(gp, normal=(0.0, side, 0.0)))
    mg.folded_bipod(g, "far", b, under)
    return g


def report():
    g = zb26()
    for L in ("near", "mid", "far"):
        P, N, paint, bone, dark, T = g.mesh(L)
        print(f"zb26 {L}: {len(P)} points, {len(T)} triangles, {int(dark.sum())} dark points, "
              f"x {P[:, 0].min():.3f} to {P[:, 0].max():.3f}, y {P[:, 1].min():.3f} to {P[:, 1].max():.3f}, "
              f"z {P[:, 2].min():.3f} to {P[:, 2].max():.3f}")


if __name__ == "__main__":
    report()
