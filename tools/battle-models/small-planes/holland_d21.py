"""The Fokker D.XXI, the small fixed-gear fighter of Finland, the Netherlands and Denmark in 1939 and 1940. She takes the plain
`Fighter`'s place for them.

Her lines are measured from a public three-view drawing (below) and checked against her published measures (span 11.0 m,
length 8.2 m, height 2.95 m, a Bristol Mercury of 1.31 m across): measured, not traced, and nothing of the drawing is used
but its measures. The numbers are in the game's form (game/plane_numbers.py: stations of the fuselage as (x, z of its middle,
half its width, half its height), sections of a flying surface as (how far out, leading edge, trailing edge, height,
thickness)), x ahead, z up, in metres, with the airscrew's axis at z = 0.

What planes.py reads from here: NAME and NUMBERS; SEATS, SEAT_DROP; coat(); TAIL_CUT; finish() (her legs, spats and wheels,
her four guns, her gunsight, her air intake, the braces of her tail: outside.py). planes.land takes all of these in.
"""
import math

from mathutils import Vector, noise

import outside
from fighters import hood_of

NAME = "D21"


# ---- the D.XXI -------------------------------------------------------------------------------------------------------
# Measured from the drawing "Fokker D.XXI" (Wikimedia Commons; its measures only are used) at 314.8 pixels to the metre, her
# span the real 11.0 m; the side view, the plan and the head-on view stand at one scale. x = 2.10 at her airscrew. The
# head-on view draws her wing three centimetres higher than the side view: she stands between them.
#
# Her shape: a round cowl, a little broader than the body behind it; a body of steel tube, its front in metal panels, its
# sides behind the cockpit in cloth over stringers, its back a metal turtledeck with a sharp shoulder; a tall greenhouse of
# many flat panes from ahead of her pilot to well behind him; a low wing in one piece, very thick at its root and thin at its
# round tips, with a long fillet behind; single cantilever legs, each a broad blade in a sleeve down to a big teardrop spat; a
# strut-braced tailplane high on her tail, a round-topped fin and rudder; a small tailwheel.
_HULL = [(2.360, 0.0, 0.010, 0.010), (2.348, 0.0, 0.050, 0.050), (2.315, 0.0, 0.088, 0.088), (2.260, 0.0, 0.110, 0.110),
         (2.190, 0.0, 0.120, 0.120), (2.092, 0.0, 0.122, 0.122), (2.088, 0.0, 0.150, 0.150), (2.030, 0.0, 0.150, 0.150),
         (2.026, 0.0, 0.080, 0.080), (1.952, 0.0, 0.080, 0.080),
         (1.936, 0.0, 0.468, 0.468), (1.930, 0.0, 0.508, 0.508), (1.912, 0.0, 0.543, 0.543), (1.870, 0.0, 0.578, 0.578),
         (1.800, 0.0, 0.610, 0.610), (1.720, 0.0, 0.632, 0.632), (1.600, 0.0, 0.645, 0.645), (1.400, 0.0, 0.647, 0.647), (1.200, 0.0, 0.647, 0.647), (1.020, 0.0, 0.643, 0.643),
         (1.012, 0.015, 0.598, 0.590), (0.830, -0.002, 0.606, 0.615), (0.560, -0.016, 0.612, 0.638), (0.200, -0.018, 0.616, 0.666),
         (-0.200, -0.004, 0.611, 0.678), (-0.450, 0.006, 0.600, 0.678), (-0.710, -0.004, 0.583, 0.664), (-1.000, 0.000, 0.560, 0.657),
         (-1.320, 0.007, 0.525, 0.649), (-1.480, 0.030, 0.509, 0.656), (-1.640, 0.074, 0.492, 0.690), (-1.800, 0.130, 0.476, 0.737), (-1.930, 0.177, 0.464, 0.774),
         (-2.250, 0.152, 0.435, 0.724), (-2.550, 0.132, 0.405, 0.667), (-3.000, 0.108, 0.358, 0.582), (-3.410, 0.086, 0.318, 0.504),
         (-3.800, 0.092, 0.280, 0.455), (-4.200, 0.103, 0.232, 0.414), (-4.600, 0.095, 0.168, 0.350), (-4.900, 0.085, 0.108, 0.292), (-5.010, 0.078, 0.060, 0.262), (-5.028, 0.076, 0.020, 0.245)]
_HUB = 7                                                    # (the first stations are her airscrew's hub and its cap, which turn)
# (her section is an oval; behind her cockpit it is drawn in to her turtledeck, narrower than her body)
_TAPER = (0.66, -0.15, [(1.0, 0.0), (-1.40, 0.0), (-1.93, 1.0), (-3.4, 1.0), (-4.3, 0.6), (-5.0, 0.2)])

# Her greenhouse: a flat front pane, a triangle each side of it, the hood over her pilot in two rows of panes with a flat roof,
# and as much glass again behind him, down into her turtledeck.
_FOOT = (-0.445, 0.185, 0.690)
_HEAD = (-0.765, 0.170, 0.985)
_HOOD = [(-0.790, 0.545, (0.205, 0.945), 1.008), (-1.070, 0.540, (0.208, 0.955), 1.032), (-1.350, 0.535, (0.208, 0.955), 1.034), (-1.410, 0.535, (0.208, 0.953), 1.032),
         (-1.640, 0.540, (0.205, 0.925), 1.010), (-1.880, 0.550, (0.196, 0.872), 0.966)]
_TUCK = (-1.960, 0.560, (0.150, 0.800), 0.925)


def _canopy(hull):
    out = lambda x, z: hull.side_at(x, z - 0.035) - 0.012
    sills = [(x, out(x, z), z) for x, z in ((-0.60, 0.585), (-0.765, 0.545), (-0.775, 0.545))]
    screen = outside.windscreen(hull, _FOOT, _HEAD, sills, (-0.775, (0.203, 0.942), 1.005))
    rows = [(x, sl, out(x, sl), sh, top) for x, sl, sh, top in _HOOD]
    x, sl, sh, top = _TUCK
    return [screen, outside.hood(hull, rows, tuck=(x, sl, max(out(x, sl) - 0.03, sh[0] + 0.01), sh, top))]


# Her wing (metres out; both edges straight to 5 m, its tips round; behind its root the fillet runs on along her body), and how
# it is set on her: its underside nearly level, its nose up, rising 3.5 degrees to its tips.
_WING = [(0.0, 0.780, -2.300, -0.45, 0.360), (0.200, 0.772, -2.220, -0.45, 0.360), (0.340, 0.765, -1.930, -0.45, 0.360), (0.500, 0.757, -1.610, -0.45, 0.360), (0.620, 0.750, -1.420, -0.45, 0.358), (0.750, 0.743, -1.300, -0.445, 0.354), (0.900, 0.735, -1.215, -0.44, 0.348),
         (1.040, 0.727, -1.165, -0.433, 0.340), (1.500, 0.701, -1.097, -0.41, 0.316), (2.000, 0.673, -1.023, -0.385, 0.288), (3.000, 0.617, -0.876, -0.335, 0.231), (4.000, 0.561, -0.728, -0.285, 0.174),
         (5.000, 0.505, -0.585, -0.235, 0.118), (5.150, 0.470, -0.535, -0.23, 0.104), (5.280, 0.400, -0.455, -0.225, 0.086), (5.380, 0.305, -0.355, -0.22, 0.066), (5.450, 0.200, -0.250, -0.218, 0.045),
         (5.490, 0.080, -0.130, -0.216, 0.022), (5.500, 0.000, -0.050, -0.215, 0.008)]
_SET = [(0.0, -0.500, -0.525, 0.030), (0.200, -0.492, -0.527, 0.030), (0.340, -0.486, -0.540, 0.033), (0.500, -0.480, -0.562, 0.037), (0.620, -0.475, -0.590, 0.042), (0.750, -0.468, -0.622, 0.046), (0.900, -0.460, -0.637, 0.048), (1.040, -0.453, -0.642, 0.050),
        (1.500, -0.429, -0.598, 0.047), (2.000, -0.403, -0.550, 0.044), (3.000, -0.350, -0.455, 0.039), (4.000, -0.298, -0.359, 0.033), (5.000, -0.245, -0.264, 0.028), (5.150, -0.238, -0.255, 0.024),
        (5.280, -0.232, -0.246, 0.018), (5.380, -0.226, -0.238, 0.012), (5.450, -0.222, -0.231, 0.006), (5.500, -0.218, -0.221, 0.0)]

# Her coat: dark olive green and brown-black in broad wandering patches, over a pale blue-grey, the line between them low on her
# sides.
_PATCH = 1.60
_EDGE = 0.38                                                # (how sharp the patches' edges are: wide enough for her points to carry a smooth line, which the painted sheet then draws crisp)


def coat():
    """Her camouflage field: the game's own noise at her patches' size, on her cowling as on the rest of her."""
    def field(p):
        return _EDGE * (noise.noise(Vector(((p.x + 25.9) / _PATCH, (p.y * 1.15 + 23.1) / _PATCH, 0.0))) - 0.03)
    return field


def _under(p, n):
    if p.x < -4.1 and abs(p.y) < 0.11 and p.z > 0.25 or p.x < -4.72 and abs(p.y) < 0.13:      # (her fin, and the foot of her tail post)
        return False
    if n.z > 0.35 and p.z < -0.15:                          # (the top of her wing and its fillet, where they meet her body)
        return False
    if abs(p.y) > 1.2 and p.z < -1.2:                       # (her spats, in the colours of her upper side all round)
        return False
    for (xa, za, wa, ha), (xb, zb, wb, hb) in zip(_HULL[10:], _HULL[11:]):
        if xb <= p.x <= xa:
            t = (xa - p.x) / max(xa - xb, 1e-9)
            zc, w, h = za + (zb - za) * t, wa + (wb - wa) * t, ha + (hb - ha) * t
            if p.x < -1.05 and p.z < -0.45 and abs(p.y) < 1.15 and abs(p.y) > 0.012 + w * max(0.0, 1.0 - abs((p.z - zc) / h) ** 2.1) ** 0.476:
                return n.z < -0.7                           # (the sharp back edge of her wing's fillet, outside her body)
            if abs(p.y) < w + 0.02 and abs(p.z - zc) < 0.72 * h or abs(p.y) < 0.62 * w and zc < p.z < zc + h + 0.05:
                return p.z < zc - 0.547 * h
    return n.z < -0.3


def _cloth(p):
    """No rivets: her wing (one piece, skinned in smooth sheets of ply) and her tail; the cloth sides of her body behind her cockpit."""
    return p.x < -3.7 or p.x < -1.33 and (p.z < 0.36 or p.x > -1.96) or abs(p.y) > 0.66


NUMBERS = {
    "title": "Fokker D.XXI (our own model)",
    "hull": _HULL, "square": 2.1, "taper": _TAPER,
    "screw": 1.42, "blades": 3, "blade_rows": True, "spinner": _HUB, "engine": "radial", "lip": 1.951, "nose_back": 1.21, "no_gills": True, "under_at": _under, "cloth": _cloth, "no_side_line": True,
    "hoods": hood_of([(_FOOT[0], _FOOT[2], _FOOT[1], 0.01), (-0.765, 0.545, 0.340, 0.440), (-0.775, 0.545, 0.340, 0.460)]
                     + [(x, sl, 0.340, top - sl) for x, sl, sh, top in _HOOD]),
    "canopy": _canopy,
    "opening": (-0.80, -1.40, 55.0), "elbows_in": True,     # (her cockpit, open under the glass from her instrument panel to behind her seat)
    "frames_paint": "upper",
    "wing": _WING, "wing_set": _SET,
    "aileron": (0.445, 0.909, 0.84), "flap": (0.196, 0.440, 0.84),
    # (her tailplane high on her tail, its leading edge swept, its tips round)
    "tail": [(0.0, -3.690, -4.840, 0.355, 0.085), (0.10, -3.710, -4.845, 0.355, 0.085), (0.20, -3.737, -4.850, 0.355, 0.085), (0.25, -3.750, -4.850, 0.355, 0.085),
             (0.70, -3.876, -4.850, 0.355, 0.080), (1.10, -3.990, -4.850, 0.355, 0.074), (1.35, -4.060, -4.848, 0.355, 0.066), (1.49, -4.100, -4.820, 0.355, 0.058),
             (1.60, -4.165, -4.755, 0.355, 0.047), (1.68, -4.245, -4.680, 0.355, 0.033), (1.725, -4.340, -4.585, 0.355, 0.019), (1.742, -4.420, -4.500, 0.355, 0.007)],
    "elevator": (0.115, 0.86, 0.565),
    # (her fin and rudder: a straight sloping leading edge out of a small curve on her spine, a round top; the rudder hinged straight
    #  up and down at her tail post)
    "fin": [(0, -5.000, -5.120, -0.190, 0.030), (0, -4.990, -5.320, -0.155, 0.050), (0, -4.970, -5.520, -0.115, 0.062), (0, -4.950, -5.620, -0.055, 0.072), (0, -4.900, -5.672, 0.040, 0.082),
            (0, -4.700, -5.636, 0.200, 0.092), (0, -4.450, -5.603, 0.360, 0.100), (0, -4.080, -5.575, 0.500, 0.104), (0, -4.275, -5.562, 0.560, 0.104), (0, -4.425, -5.535, 0.700, 0.101),
            (0, -4.605, -5.497, 0.900, 0.094), (0, -4.765, -5.452, 1.080, 0.084), (0, -4.848, -5.408, 1.170, 0.074), (0, -4.922, -5.345, 1.230, 0.060), (0, -4.985, -5.262, 1.268, 0.042),
            (0, -5.010, -5.212, 1.286, 0.028), (0, -5.025, -5.150, 1.297, 0.010)],
    "rudder": (0.0, 1.0, 0.48),
    "rudder_line": ([(-0.190, -5.032), (1.297, -5.032)], ((-0.190, -5.032), (1.297, -5.032))),
    "patch": 1.0, "colours": {"upper": "454A37", "upper2": "2D2A24", "under": "97A3A8", "nose": "454A37", "boss": "2C2D2C"},
    "nation_paint": True,
    "grain": {"hull": 0.16, "wing": 0.26, "tail": 0.20, "fin": 0.18}, "plain_extras": (8, 0.5, 5),
    "lines": (0.6, 0.45),
    # (the nine heads of her Mercury in the open mouth of her cowl)
    "heads": (9, 1, 0.350, 0.090, 0.046), "mouth": 0.468,
    # (her exhaust each side, low on her behind the cowl)
    "exhaust": (1.030, -52.0, 0.30, 0.048, 0.048),
    "hull_lines": [0.83, 0.56, -0.50, -1.32, -1.95, -2.55, -3.41],
    "scoops": [
        # (the air intake under her cowl)
        ([(1.500, -0.712, 0.120, 0.052), (1.470, -0.712, 0.138, 0.066), (1.350, -0.700, 0.150, 0.080), (1.150, -0.665, 0.145, 0.090), (0.950, -0.630, 0.115, 0.065), (0.700, -0.625, 0.050, 0.025)], 0.0, 3.0)],
    "extras": [
        # (the engine's nose case in the open mouth of her cowl, back inside her heads)
        ("rod", ((1.660, 0.0, 0.0), (1.935, 0.0, 0.0), 0.26, 0.195, "engine", "fine")),
        ("rod", ((1.935, 0.0, 0.0), (2.030, 0.0, 0.0), 0.125, 0.10, "boss", "fine")),
        # (the backplate of her airscrew's hub, dark as the hub is)
        ("rod", ((2.024, 0.0, 0.0), (2.094, 0.0, 0.0), 0.158, 0.158, "boss", "fine"))],
    # (her owner's marking on each side behind her cockpit and on each wing, top and bottom)
    "side_marks": [(-2.48, 0.27, "*")], "wing_marks": [(3.90, -0.03, 0.44, "*", "*", True, True)], "code": (-3.20, 0.22),
}

SEATS = [(0, -1.12, 0.0, 0.0)]                              # (her pilot, under the middle of her hood)
SEAT_DROP = 0.03
TAIL_CUT = -2.95                                            # (where her tail comes away: behind her marking)

_WHEEL = (0.700, 1.360, -1.870, 0.315, 0.175)               # (x, how far out, height of its middle, its radius, its breadth)


def finish(m, fine):
    """Her legs, spats, wheels, guns, gunsight, intake and tail (m: y to port)."""
    import planes
    G = planes.game()
    s = NUMBERS
    coat_of = G["coat_of"](s)
    hull = __import__("fitout").hull_body(G["Body"], s, fine)
    W = planes.set_wing(G["battle_wing_base"], s, G["curve"])(s["wing"])

    def place(y, x, top):
        """The height of her wing's skin over a place."""
        lead, trail = W.lead(y), W.trail(y)
        return W.at(y, (lead - x) / (lead - trail), top).z
    wx, wy, wz, wr, wide = _WHEEL
    n_gun = 0
    for hand, nm in ((1.0, "port"), (-1.0, "starboard")):
        wing = f"wing.{nm}"
        both = lambda v: outside.both(v, hand)
        # her leg: a broad blade out of a fairing under her wing, a sleeve over its upper half, down into the head of the spat
        head = Vector((0.560, wy, place(wy, 0.56, False) + 0.05))
        knee = Vector((0.594, wy, -1.140))
        outside.strut(m, wing, both(head), both(knee), 0.340, 0.130, "upper", flare=(0.75, 0.0), flare_long=0.34, steps=2)
        outside.strut(m, wing, both(knee + Vector((0.006, 0.0, 0.03))), both((0.640, wy, -1.560)), 0.285, 0.098, "upper", flare=(0.0, 1.0), flare_long=0.26, steps=1)
        # her wheel, and the big teardrop spat over it
        outside.wheel(m, wing, both((wx, wy, wz)), wr, wide, hub=0.54, sides=32)
        rows = [(1.163, -1.680, -1.745, 0.012), (1.153, -1.620, -1.800, 0.046), (1.120, -1.560, -1.855, 0.076), (1.050, -1.500, -1.898, 0.103), (0.950, -1.460, -1.900, 0.122),
                (0.820, -1.440, -1.900, 0.131), (0.680, -1.436, -1.900, 0.133), (0.520, -1.448, -1.900, 0.131), (0.370, -1.476, -1.898, 0.121), (0.220, -1.527, -1.873, 0.103),
                (0.080, -1.590, -1.828, 0.076), (-0.030, -1.650, -1.778, 0.045), (-0.074, -1.683, -1.744, 0.020), (-0.087, -1.700, -1.718, 0.006)]
        outside.spat(m, wing, rows, wy * hand, coat_of, open_at=(wx + 0.310, wx - 0.310, 0.100))
        # the two guns in each wing outside her airscrew's disc: each in its jacket out of her wing's nose
        for y in (1.725, 2.190):
            n_gun += 1
            x0 = W.lead(y)
            z = W.at(y, 0.0, True).z
            m.use(wing)
            m.rod(both((x0 - 0.10, y, z)), both((x0 + 0.185, y, z)), 0.027, "gunmetal", 0.024, sides=12 if fine else 5)
            m.rod(both((x0 + 0.185, y, z)), both((x0 + 0.250, y, z)), 0.013, "gunmetal", 0.013, sides=8 if fine else 4)
            m.socket(f"gun.{n_gun}", both((x0 + 0.26, y, z)), (1, 0, 0), part=wing, note="a gun's muzzle in her wing's nose")
        if fine:
            # the joints of the sheets on her wing: along both her spars, and at the ends of her gun bays and her tip
            m.use(wing)
            Wh = planes.set_wing(G["battle_wing_base"], s, G["curve"])(s["wing"], -hand)
            share = lambda y, x: (Wh.lead(y) - x) / (Wh.lead(y) - Wh.trail(y))
            for upper in (True, False):
                for x in (0.225, -0.320):
                    outside.scribed(m, Wh, [(y, share(y, x)) for y in (0.80 + 0.35 * k for k in range(13))], 0.0030, "seam" if upper else "seam_under", upper)
                for y in (1.09, 1.66, 2.33, 3.20, 4.10, 5.00):
                    outside.scribed(m, Wh, [(y, 0.02 + (0.80 - 0.02) * k / 6.0) for k in range(7)], 0.0030, "seam" if upper else "seam_under", upper)
            # the slot of the cooling air's outlet behind her cowl
            m.use("plane")
            on = [outside.on_side(hull, 0.690, z, hand) for z in (0.065, 0.02, -0.03, -0.08, -0.13)]
            m.strip([q for q, _ in on], [o for _, o in on], 0.024, "engine", lift=0.004)
            # the stringers under the cloth of her sides behind her cockpit
            for z0, z1 in ((0.355, 0.345), (0.182, 0.190), (0.008, 0.025), (-0.175, -0.160)):
                xs = [-1.36 - 0.24 * k for k in range(12)]
                on = [outside.on_side(hull, x, z0 + (z1 - z0) * (x + 1.36) / -2.64, hand) for x in xs]
                m.strip([q for q, _ in on], [o for _, o in on], 0.004, "seam", lift=0.0015)
        # the strut that braces her tailplane from below
        T = G["Wing"](s["tail"])
        foot, _ = outside.on_side(hull, -4.440, -0.215, 1.0, -0.02)
        outside.strut(m, "tail", both(foot), both((-4.420, 1.400, T.at(1.40, 0.40, False).z + 0.006)), 0.075, 0.030, "upper", flare=(0.4, 0.5), flare_long=0.08)
    m.use("plane")
    # the mouth of the intake under her cowl
    n = 16 if fine else 6
    wide_ = [(abs(math.cos(2.0 * math.pi * k / n)) ** 3.0 + abs(math.sin(2.0 * math.pi * k / n)) ** 3.0) ** (-1.0 / 3.0) for k in range(n)]
    m.skin([[Vector((x, g * 0.104 * wide_[k] * math.cos(2.0 * math.pi * k / n), -0.712 + g * 0.040 * wide_[k] * math.sin(2.0 * math.pi * k / n))) for k in range(n)] for x, g in ((1.496, 1.0), (1.5045, 0.98))], "engine", (False, True))
    if fine:
        # the low fairing over her engine's mounting, on top of her behind the cowl
        rows = [(1.030, 0.606, 0.030, 0.030), (0.960, 0.612, 0.044, 0.044), (0.880, 0.614, 0.046, 0.046), (0.700, 0.616, 0.045, 0.044), (0.560, 0.619, 0.038, 0.034), (0.460, 0.626, 0.020, 0.016), (0.415, 0.632, 0.005, 0.004)]
        outside.coated(m, "plane", [[Vector((x, math.cos(2.0 * math.pi * k / 10.0) * w, z + math.sin(2.0 * math.pi * k / 10.0) * h)) for k in range(10)] for x, z, w, h in rows], coat_of, (True, True))
        # her gunsight: a long tube on two posts ahead of her windscreen, its ring near her pilot's end
        m.use("plane")
        m.rod((0.340, 0.0, 0.790), (-0.500, 0.0, 0.790), 0.011, "gunmetal", 0.011, sides=8)
        m.rod((0.520, 0.0, 0.790), (0.335, 0.0, 0.790), 0.018, "gunmetal", 0.018, sides=10)
        for x in (0.405, -0.428):
            m.rod((x, 0.0, 0.600), (x, 0.0, 0.785), 0.010, "gunmetal", 0.008, sides=8)
    # her pitot head, out of her starboard wing's nose
    y = 2.62
    z = W.at(y, 0.0, True).z
    m.use("wing.starboard")
    m.rod((W.lead(y) - 0.05, -y, z), (W.lead(y) + 0.42, -y, z), 0.013, "steel", 0.010, sides=8 if fine else 4)
    m.rod((W.lead(y) + 0.42, -y, z), (W.lead(y) + 0.68, -y, z), 0.007, "steel", 0.006, sides=6 if fine else 3)
    # her tailwheel on its leg
    keel = hull.at(-4.40, -math.pi / 2.0).z
    m.use("tail")
    m.rod((-4.400, 0.0, keel + 0.06), (-4.400, 0.0, -0.475), 0.040, "leg", 0.036, sides=12 if fine else 5)
    for side in (1.0, -1.0) if fine else (0.0,):
        outside.strut(m, "tail", (-4.395, 0.046 * side, -0.455), (-4.565, 0.046 * side, -0.655), 0.040, 0.016, "leg")
    outside.wheel(m, "tail", (-4.560, 0.0, -0.650), 0.108, 0.070, sides=16, far=(6, 4))
