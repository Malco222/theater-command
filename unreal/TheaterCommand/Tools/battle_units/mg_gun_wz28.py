"""The Polish section's light machine gun, the Browning wz. 1928 (7.92 mm, 1930 on): our own drawing to period
proportions, built from mg_guns.py's simple solids at the three levels of a soldier file, in the weapon bone's frame
(metres, x along the bore toward the muzzle, y to the gunner's right, z up, the origin where the rifleman's right fist
closes on his rifle's wrist).

What makes it this gun and no other: the straight 20-round box magazine hanging UNDER the receiver just ahead of the
trigger guard, the wooden pistol grip behind the guard (the American rifle it comes from has none), the barrel ribbed
with cooling fins ahead of a short wooden fore-end, and the bipod on the gas cylinder's front. The rest: the wooden butt
with its shoulder strap, the deep slab-sided receiver, the sights on the gun's own middle line, the plain flash hider.

The Poles' body also stands in for armies without soldiers of their own (armies.json); Belgium's and
Sweden's section guns were of the same pattern.

    python3 mg_gun_wz28.py      the gun's size at each level
"""
import math

import numpy as np

import mg_guns as mg
from mg_gun_bren import block

# ---- the gun's measures along it (1.11 m from the butt plate to the flash hider's mouth)
HEEL = -0.345                # (the butt plate's back)
MUZZLE = 0.765               # (the flash hider's mouth)
BODY0, BODY1 = -0.092, 0.226  # (the receiver)
BODY_A = 0.0205              # (half across: a slab-sided gun)
BODY_TOP, BODY_LOW = 0.029, -0.046   # (its top and its underside over the bore)
MAG_X = 0.116                # (the magazine's middle along the gun)
MAG_W, MAG_HY, MAG_LOW = 0.078, 0.0140, -0.158   # (fore and aft, half across, its floor under the bore)
FORE1 = 0.408                # (the wooden fore-end, from the receiver to here)
FIN1 = 0.560                 # (the barrel's fins, from the fore-end to here)
FIN_R = 0.0170               # (their rim from the bore)
GAS_Z, GAS_R = -0.031, 0.0110
GAS_END = 0.628              # (the gas block, the front sight on the barrel over it)
HINGE_X = 0.585              # (the bipod's sleeve on the gas cylinder)
HIDER0 = 0.706               # (where the flash hider begins)
SIGHT_Z = 0.062              # (the sights' line over the bore)


def groove(b, x, wide=0.0085, flats=5, lift=0.0008):
    """The dark gap between two cooling fins: a band over the top five flats of the finned barrel's eight-sided rim (the
    gas cylinder and the folded legs hide the rest from below)."""
    pc = mg.Piece("steel", dark=True)
    r = FIN_R + lift
    turns = [math.pi / 8 + math.pi / 4 * (k - 1) for k in range(flats + 1)]
    rows = [[pc.pt((at, r * math.cos(a), b + r * math.sin(a))) for a in turns] for at in (x, x + wide)]
    for k in range(flats):
        pc.quad(rows[0][k], rows[1][k], rows[1][k + 1], rows[0][k + 1])
    return mg.orient(pc, axis="x")


def wz28():
    """The Browning wz. 1928 as a section's gunner carries it on its bipod: 1.11 m."""
    g = mg.Gun("wz28", "Browning wz. 1928")
    b = mg.BORE
    s2 = 1.0 / math.sqrt(2.0)                               # (a four-sided loft's sides stand this far in of its corners)
    g.paints = {}                                           # (steel and the rifle's wood only: no cartridge shows)
    g.muzzle = np.array((MUZZLE, 0.0, b))
    under = GAS_Z - GAS_R                                   # (the gas cylinder's underside over the bore)
    g.hinge = mg.hinge_of(b, under, HINGE_X)
    le = mg.leg_end(g.hinge)
    A = BODY_A
    box_mag = [(MAG_X - MAG_W / 2, b + BODY_LOW - 0.004), (MAG_X + MAG_W / 2, b + BODY_LOW - 0.004),
               (MAG_X + MAG_W / 2 + 0.006, b + MAG_LOW), (MAG_X - MAG_W / 2 + 0.006, b + MAG_LOW)]

    # ------------------------------------------------------------------------------------------ near (LOD0) ----
    # --- the butt, its steel plate, and the shoulder strap folded forward on its comb
    g.add("near", mg.loft_x([(HEEL + 0.005, 0.0, b - 0.040, 0.0200, 0.062), (-0.265, 0.0, b - 0.033, 0.0210, 0.053),
                             (-0.170, 0.0, b - 0.0215, 0.0195, 0.0415), (BODY0 + 0.010, 0.0, b - 0.012, 0.0175, 0.032)],
                            10, "wood", e=2.8, cap0=False, cap1=False))
    g.add("near", mg.loft_x([(HEEL, 0.0, b - 0.040, 0.0195, 0.062), (HEEL + 0.006, 0.0, b - 0.040, 0.0210, 0.0635)], 8,
                            "steel", e=2.8, cap1=False))
    g.add("near", mg.box((HEEL + 0.002, -0.011, b + 0.0185), (-0.268, 0.011, b + 0.0240), "steel"))
    # --- the receiver, the trigger housing under its rear, the magazine's well ahead of it
    g.add("near", mg.loft_x([(BODY0, 0.0, b - 0.0105, 0.0185, 0.033), (-0.060, 0.0, b - 0.0085, A, 0.0375),
                             (BODY1, 0.0, b - 0.0085, A, 0.0375)], 8, "steel", e=10.0))
    g.add("near", mg.box((-0.046, -0.0160, b - 0.053), (0.070, 0.0160, b - 0.045), "steel"))
    g.add("near", mg.box((MAG_X - 0.046, -0.0185, b + BODY_LOW - 0.009), (MAG_X + 0.046, 0.0185, b + BODY_LOW + 0.001),
                         "steel"))
    # (the empty cases' port on the right over the magazine, the cocking handle and its slot on the left, the change lever)
    g.add("near", mg.slot((0.118, A, b + 0.006), (0, 1, 0), (1, 0, 0), 0.034, 0.0080, n_end=2))
    g.add("near", mg.box((0.176, -A - 0.022, b + 0.000), (0.198, -A, b + 0.011), "steel"))
    g.add("near", mg.slot((0.110, -A, b + 0.005), (0, -1, 0), (1, 0, 0), 0.060, 0.0030, n_end=2))
    g.add("near", block((-0.008, -A - 0.006, b - 0.036), (0.022, -A, b - 0.028), "steel"))
    # --- the magazine: a straight flat-sided box, a pressed rib down each side, its floor a lip
    g.add("near", mg.slab_y([(x, min(z, b + BODY_LOW - 0.009)) for x, z in box_mag], MAG_HY, "steel", ch=0.0025))
    for side in (-1.0, 1.0):
        g.add("near", mg.slot((MAG_X + 0.004, side * MAG_HY, b - 0.106), (0, side, 0), (-0.05, 0, 1.0), 0.034, 0.0030,
                              n_end=2))
    g.add("near", block((MAG_X - MAG_W / 2 + 0.004, -MAG_HY - 0.0012, b + MAG_LOW - 0.004),
                        (MAG_X + MAG_W / 2 + 0.008, MAG_HY + 0.0012, b + MAG_LOW + 0.001), "steel"))
    # --- the rear sight on the receiver's top: its base, the leaf with its aperture, the ears either side
    g.add("near", mg.box((-0.062, -0.0125, b + BODY_TOP - 0.001), (-0.004, 0.0125, b + BODY_TOP + 0.008), "steel"))
    g.add("near", mg.box((-0.048, -0.0085, b + BODY_TOP + 0.008), (-0.043, 0.0085, b + SIGHT_Z + 0.007), "steel"))
    g.add("near", mg.hole((-0.048, 0.0, b + SIGHT_Z), (-1, 0, 0), (0, 1, 0), 0.0030, 0.0030, n=6))
    for y in (-0.0115, 0.0115):
        g.add("near", block((-0.056, y - 0.0012, b + BODY_TOP + 0.006), (-0.032, y + 0.0012, b + SIGHT_Z), "steel"))
    # --- the pistol grip, the trigger guard, the trigger
    gt = np.array((-0.022, 0.0, b - 0.048))
    ga = np.array((-0.34, 0.0, -0.940))
    ga /= np.linalg.norm(ga)
    g.add("near", mg.loft_path([gt, gt + ga * 0.054, gt + ga * 0.103], [(1, 0, 0.36)] * 3,
                               [(0.0138, 0.0180), (0.0150, 0.0195), (0.0142, 0.0188)], 8, "wood", e=2.6, cap0=False))
    g.add("near", mg.loft_path([np.array((0.068, 0.0, b - 0.051)), np.array((0.058, 0.0, b - 0.086)),
                                np.array((0.020, 0.0, b - 0.088)), np.array((-0.006, 0.0, b - 0.072))], [(0, 1, 0)] * 4,
                               [(0.0035, 0.006)] * 4, 3, "steel", cap0=False, cap1=False))
    g.add("near", mg.loft_path([np.array((0.037, 0.0, b - 0.052)), np.array((0.030, 0.0, b - 0.076))], [(0, 1, 0)] * 2,
                               [(0.003, 0.0045)] * 2, 3, "steel", cap0=False, cap1=False))
    g.grips["pistol"] = {"at": gt + ga * 0.052, "axis": ga}
    # --- the short wooden fore-end round the barrel's rear part and the gas cylinder, a dark groove down either side
    g.add("near", mg.loft_x([(BODY1, 0.0, b - 0.012, 0.0205, 0.0330), (BODY1 + 0.030, 0.0, b - 0.013, 0.0225, 0.0345),
                             (FORE1 - 0.012, 0.0, b - 0.012, 0.0205, 0.0320), (FORE1, 0.0, b - 0.012, 0.0180, 0.0290)], 10,
                            "wood", e=2.8, cap0=False))
    for side in (-1.0, 1.0):
        g.add("near", mg.slot((0.322, side * 0.0216, b - 0.008), (0, side, 0), (1, 0, 0), 0.058, 0.0022, n_end=1))
    # --- the barrel: the fins' rim with the dark gaps between them, then plain to the flash hider
    g.add("near", mg.loft_x([(FORE1, 0.0, b, FIN_R, FIN_R), (FIN1, 0.0, b, FIN_R, FIN_R)], 8, "steel", cap0=False))
    for k in range(7):
        g.add("near", groove(b, FORE1 + 0.010 + 0.0205 * k))
    g.add("near", mg.loft_x([(FIN1, 0.0, b, 0.0120, 0.0120), (HIDER0, 0.0, b, 0.0110, 0.0110)], 6, "steel", cap0=False,
                            cap1=False))
    # --- the gas cylinder, the gas block and its regulator, the bipod's sleeve
    g.add("near", mg.loft_x([(FORE1, 0.0, b + GAS_Z, GAS_R, GAS_R), (GAS_END, 0.0, b + GAS_Z, GAS_R, GAS_R)], 6, "steel",
                            cap0=False, cap1=False))
    g.add("near", mg.box((GAS_END - 0.016, -0.0125, b + under - 0.001), (GAS_END + 0.010, 0.0125, b + 0.006), "steel"))
    g.add("near", mg.loft_x([(GAS_END + 0.010, 0.0, b + GAS_Z + 0.003, 0.0080, 0.0080),
                             (GAS_END + 0.024, 0.0, b + GAS_Z + 0.003, 0.0080, 0.0080)], 5, "steel", cap0=False))
    g.add("near", mg.loft_x([(HINGE_X - 0.017, 0.0, b + GAS_Z, GAS_R + 0.0035, GAS_R + 0.0035),
                             (HINGE_X + 0.017, 0.0, b + GAS_Z, GAS_R + 0.0035, GAS_R + 0.0035)], 6, "steel", cap0=False,
                            cap1=False))
    # --- the front sight on its ramp over the gas block, the blade between its two ears
    f0, f1 = GAS_END - 0.014, GAS_END + 0.008
    g.add("near", block((f0, -0.0085, b + 0.006), (f1, 0.0085, b + 0.042), "steel"))
    for y in (-0.0072, 0.0072):
        g.add("near", block((f0 + 0.002, y - 0.0013, b + 0.040), (f1 - 0.002, y + 0.0013, b + SIGHT_Z + 0.005), "steel"))
    g.add("near", block((f0 + 0.007, -0.0013, b + 0.040), (f1 - 0.007, 0.0013, b + SIGHT_Z), "steel"))
    # --- the flash hider: a plain tube on a collar, its mouth dark
    g.add("near", mg.loft_x([(HIDER0 - 0.008, 0.0, b, 0.0140, 0.0140), (HIDER0 + 0.004, 0.0, b, 0.0140, 0.0140),
                             (HIDER0 + 0.006, 0.0, b, 0.0122, 0.0122), (MUZZLE, 0.0, b, 0.0130, 0.0130)], 8, "steel",
                            cap0=False, cap1=True, dark_caps=(False, True)))
    mg.folded_bipod(g, "near", b, under)
    # --- where hands go: along the folded legs; the gun's underside from the butt's toe to the flash hider (the
    # magazine left out: no hand holds it); the butt's underside
    g.grips["legs"] = [(np.array((le, 0.0, b + under - 0.012)), np.array((HINGE_X - 0.020, 0.0, b + under - 0.008)))]
    line = [(HEEL + 0.015, b - 0.100), (-0.230, b - 0.073), (BODY0, b - 0.044), (-0.046, b - 0.053), (0.070, b - 0.053),
            (BODY1, b - 0.053), (BODY1 + 0.030, b - 0.0475), (le, b + under - 0.012), (HINGE_X - 0.020, b + under - 0.008),
            (HINGE_X + 0.012, b + under - 0.008), (GAS_END + 0.010, b + under), (GAS_END + 0.026, b - 0.0135),
            (HIDER0, b - 0.0125), (MUZZLE, b - 0.0130)]
    g.grips["under"] = [(np.array((x0, 0.0, z0)), np.array((x1, 0.0, z1))) for (x0, z0), (x1, z1) in zip(line, line[1:])]
    g.grips["butt"] = [(np.array((HEEL + 0.015, 0.0, b - 0.100)), np.array((BODY0, 0.0, b - 0.044)))]
    g.grips["keep_out"] = (MAG_X - MAG_W / 2 - 0.006, MAG_X + MAG_W / 2 + 0.014)    # (the magazine hangs here)
    g.grips["hip_l_at"] = 0.300                # (from the hip: his left fist round the fore-end)
    g.grips["kneel_l_at"] = 0.260              # (kneeling: the fore-end's back end)
    g.grips["park"] = (0.060, 0.0, b - 0.010)  # (the middle of the receiver's solid)

    # ------------------------------------------------------------------------------------------- mid (LOD1) ----
    g.add("mid", mg.loft_x([(HEEL, 0.0, b - 0.040, 0.0200 / s2, 0.062 / s2), (-0.225, 0.0, b - 0.0275, 0.0200 / s2, 0.0475 / s2),
                            (BODY0, 0.0, b - 0.012, 0.0175 / s2, 0.032 / s2)], 4, "wood", cap1=False, phase=math.pi / 4))
    g.add("mid", mg.loft_x([(BODY0, 0.0, b - 0.0085, A / s2, 0.0375 / s2), (BODY1, 0.0, b - 0.0085, A / s2, 0.0375 / s2)], 4,
                           "steel", cap1=False, phase=math.pi / 4))
    g.add("mid", mg.slab_y([(x, min(z, b + BODY_LOW - 0.001)) for x, z in box_mag], MAG_HY, "steel"))
    g.add("mid", mg.loft_path([gt - ga * 0.010, gt + ga * 0.103], [(1, 0, 0.36)] * 2, [(0.0146, 0.019)] * 2, 4, "wood",
                              cap0=False))
    g.add("mid", mg.loft_x([(BODY1, 0.0, b - 0.012, 0.0215 / s2, 0.0335 / s2), (FORE1, 0.0, b - 0.012, 0.0195 / s2, 0.0305 / s2)],
                           4, "wood", cap0=False, phase=math.pi / 4))
    g.add("mid", mg.loft_x([(FORE1, 0.0, b, 0.0165, 0.0165), (FIN1, 0.0, b, 0.0150, 0.0150), (MUZZLE, 0.0, b, 0.0130, 0.0130)], 5,
                           "steel", cap0=False, cap1=True, dark_caps=(False, True)))
    g.add("mid", mg.loft_x([(FORE1, 0.0, b + GAS_Z, GAS_R, GAS_R), (GAS_END, 0.0, b + GAS_Z + 0.005, GAS_R, 0.016)], 3, "steel",
                           cap0=False, phase=math.pi / 2))
    g.add("mid", block((-0.060, -0.010, b + BODY_TOP - 0.001), (-0.034, 0.010, b + SIGHT_Z), "steel"))
    g.add("mid", block((f0, -0.007, b + 0.006), (f1, 0.007, b + SIGHT_Z), "steel"))
    mg.folded_bipod(g, "mid", b, under)

    # ------------------------------------------------------------------------------------------- far (LOD2) ----
    # (boxes: the butt three-sided, the receiver with its top closed by its own corners, the magazine hanging under it,
    # the fore-end, barrel and gas cylinder as one)
    c3 = math.cos(math.pi / 6)
    g.add("far", mg.loft_x([(HEEL, 0.0, b - 0.040 + 0.062 / 3, 0.0200 / c3, 0.062 * 4 / 3),
                            (BODY0 + 0.015, 0.0, b - 0.011 + 0.032 / 3, 0.0175 / c3, 0.032 * 4 / 3)], 3, "wood", cap0=False,
                           cap1=False, phase=math.pi / 6))
    g.add("far", mg.loft_x([(BODY0, 0.0, b - 0.0085, A / s2, 0.0375 / s2), (BODY1, 0.0, b - 0.0085, A / s2, 0.0375 / s2)], 4,
                           "steel", cap0=False, cap1=False, phase=math.pi / 4))
    g.add("far", mg.loft_path([np.array((MAG_X, 0.0, b + BODY_LOW + 0.004)), np.array((MAG_X + 0.006, 0.0, b + MAG_LOW))],
                              [(1, 0, 0)] * 2, [(MAG_HY / s2, MAG_W / 2 / s2)] * 2, 4, "steel", cap0=False, cap1=False))
    g.add("far", mg.loft_x([(BODY1, 0.0, b - 0.012, 0.019, 0.034), (MUZZLE, 0.0, b - 0.002, 0.014, 0.018)], 3, "steel",
                           cap0=False, cap1=False, phase=math.pi / 2))
    for side in (-1.0, 1.0):
        gp = mg.Piece("wood")
        dx = np.array((0.018, 0.0, 0.0))
        gp.quad(*[gp.pt(p) for p in (gt - ga * 0.010 + dx, gt + ga * 0.102 + dx, gt + ga * 0.102 - dx, gt - ga * 0.010 - dx)])
        g.add("far", mg.orient(gp, normal=(0.0, side, 0.0)))
    mg.folded_bipod(g, "far", b, under)
    return g


def report():
    g = wz28()
    for L in ("near", "mid", "far"):
        P, N, paint, bone, dark, T = g.mesh(L)
        print(f"wz28 {L}: {len(P)} points, {len(T)} triangles, {int(dark.sum())} dark points, "
              f"x {P[:, 0].min():.3f} to {P[:, 0].max():.3f}, y {P[:, 1].min():.3f} to {P[:, 1].max():.3f}, "
              f"z {P[:, 2].min():.3f} to {P[:, 2].max():.3f}")


if __name__ == "__main__":
    report()
