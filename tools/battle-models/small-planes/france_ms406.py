"""The Morane-Saulnier M.S.406, the fighter France had most of in 1939 and 1940 and sold or lent to Switzerland, Turkey and
Finland. She takes the plain `Fighter`'s place for them. The D.520 (france_d520.py) is her near neighbour in form.

Her lines are measured from a public three-view drawing (below) and checked against her published measures (span 10.62 m,
length 8.17 m): measured, not traced, and nothing of the drawing is used but its measures. The numbers are in the game's
form (game/plane_numbers.py: stations of the fuselage as (x, z of its middle, half its width, half its height), sections of
a flying surface as (how far out, leading edge, trailing edge, height, thickness)), x ahead, z up, in metres, with the
airscrew's axis at z = 0.

What planes.py reads from here: NAME and NUMBERS; SEATS, SEAT_DROP; coat(); TAIL_CUT; finish() (her wing guns in their
fairings, her chin intake, the scoops on her cowling, her gunsight, the braces of her tail, her skid: outside.py).
planes.land takes all of these in.
"""
import math

from mathutils import Vector, noise

import outside
from fighters import hood_of

NAME = "MS406"


# ---- the M.S.406 -----------------------------------------------------------------------------------------------------
# Measured from the drawing "MS.406" (Wikimedia Commons; its measures only are used) at 313.2 pixels to the metre, her span
# the real 10.62 m; the side view, the plan and the head-on view stand at one scale. x = 2.25 at her airscrew.
#
# Her shape: a small spinner with the cannon's muzzle in its tip, low on a deep nose whose chin is an open air intake; a
# deck that climbs in a straight line to her windscreen; a deep body, slab-sided amidships, metal ahead of her cockpit's
# back and cloth over stringers behind; the radiator let down in its bath under her belly, a deep fairing behind it; a
# framed canopy that runs down into her turtledeck, with glass behind the hood; a low wing, thick at its root, tapering
# more sharply inside her guns than outside them, rising six degrees; a machine gun in a round fairing in each wing's nose; a
# low tailplane braced from above; a tall fin with a swept leading edge; a tail skid.
_HULL = [(2.628, 0.0, 0.022, 0.022), (2.618, 0.0, 0.056, 0.056), (2.592, 0.0, 0.088, 0.088), (2.550, 0.0, 0.120, 0.120), (2.495, 0.0, 0.149, 0.149),
         (2.410, 0.0, 0.181, 0.181), (2.310, 0.0, 0.208, 0.208), (2.215, 0.0, 0.226, 0.226), (2.146, 0.0, 0.234, 0.234),
         (2.138, -0.004, 0.240, 0.244), (2.128, -0.045, 0.300, 0.295), (2.100, -0.083, 0.338, 0.338), (2.050, -0.129, 0.376, 0.391),
         (1.980, -0.169, 0.406, 0.441), (1.880, -0.214, 0.432, 0.501), (1.780, -0.245, 0.449, 0.545), (1.600, -0.271, 0.472, 0.594), (1.410, -0.284, 0.488, 0.629),
         (1.200, -0.267, 0.500, 0.639), (0.800, -0.223, 0.510, 0.643), (0.500, -0.196, 0.509, 0.646), (0.220, -0.200, 0.505, 0.680), (0.000, -0.257, 0.500, 0.744),
         (-0.300, -0.274, 0.495, 0.777), (-0.620, -0.265, 0.490, 0.785), (-0.950, -0.248, 0.483, 0.800), (-1.300, -0.240, 0.475, 0.805), (-1.600, -0.228, 0.468, 0.783), (-1.850, -0.213, 0.462, 0.763),
         (-2.030, -0.199, 0.457, 0.767), (-2.150, -0.171, 0.453, 0.777), (-2.240, -0.134, 0.450, 0.792), (-2.300, -0.093, 0.449, 0.815), (-2.600, -0.096, 0.437, 0.766), (-3.000, -0.100, 0.395, 0.695), (-3.500, -0.110, 0.335, 0.605),
         (-4.050, -0.124, 0.258, 0.511), (-4.500, -0.113, 0.185, 0.432), (-4.800, -0.113, 0.125, 0.372), (-4.980, -0.114, 0.075, 0.334), (-5.022, -0.116, 0.030, 0.318)]
_SPINNER = 9                                                # (the first nine stations are her spinner, which turns)
# (her section is nearly a box above her middle, drawn in to the ridge of her turtledeck; an oval below it)
_TAPER = (0.74, 0.05, [(2.7, 0.0), (-1.2, 0.0), (-2.3, 1.0), (-4.2, 1.0), (-5.0, 0.4)])
_BELLY = [(2.2, 1.0), (1.2, 1.0), (0.3, 0.75), (-1.5, 0.75), (-3.0, 0.9), (-5.0, 1.0)]
_NOSE = [(2.7, 1.0), (2.140, 1.0), (2.05, 0.4), (1.7, 0.0), (-5.1, 0.0)]    # (her spinner round, whatever the body behind it is)

# Her canopy: a narrow flat front pane, a broad triangle each side; one hood with a single tall pane each side; and the
# glass behind it, falling with her back.
_FOOT = (-0.640, 0.150, 0.520)
_HEAD = (-0.950, 0.140, 0.820)
_HOOD = [(-1.000, 0.420, (0.200, 0.738), 0.834), (-1.360, 0.420, (0.200, 0.722), 0.816), (-1.715, 0.420, (0.198, 0.704), 0.797), (-1.765, 0.420, (0.197, 0.700), 0.792),
         (-2.030, 0.422, (0.198, 0.682), 0.766), (-2.285, 0.425, (0.226, 0.664), 0.746)]
_TUCK = (-2.360, 0.440, (0.130, 0.600), 0.690)


def _canopy(hull):
    out = lambda x, z: hull.side_at(x, z - 0.035) - 0.008
    sills = [(x, out(x, z), z) for x, z in ((-0.800, 0.440), (-0.950, 0.420), (-0.980, 0.420))]
    screen = outside.windscreen(hull, _FOOT, _HEAD, sills, (-0.980, (0.200, 0.736), 0.832))
    rows = [(x, sl, out(x, sl), sh, top) for x, sl, sh, top in _HOOD]
    x, sl, sh, top = _TUCK
    return [screen, outside.hood(hull, rows, tuck=(x, sl, max(out(x, sl) - 0.03, sh[0] + 0.01), sh, top), hoops=[0, 2, 3, 5])]


# Her wing (metres out; a break in its leading edge at her guns; its trailing edge runs on in a long fillet along her body; its
# tips round), and how it is set on her: her underside climbing ten degrees, her upper side six.
_WING = [(0.0, 1.100, -2.600, -0.66, 0.375), (0.300, 1.085, -2.460, -0.655, 0.375), (0.380, 1.075, -2.390, -0.652, 0.375), (0.450, 1.060, -2.330, -0.65, 0.375), (0.520, 1.040, -2.215, -0.645, 0.375), (0.600, 1.020, -2.050, -0.64, 0.374), (0.700, 0.997, -1.830, -0.63, 0.369), (0.800, 0.975, -1.635, -0.62, 0.362),
         (0.900, 0.952, -1.475, -0.605, 0.356), (1.000, 0.930, -1.350, -0.59, 0.350), (1.100, 0.909, -1.260, -0.573, 0.344), (1.200, 0.888, -1.205, -0.556, 0.338), (1.500, 0.822, -1.163, -0.514, 0.319), (1.900, 0.738, -1.107, -0.456, 0.294), (2.500, 0.692, -1.022, -0.372, 0.255),
         (3.300, 0.625, -0.910, -0.260, 0.204), (4.000, 0.566, -0.812, -0.161, 0.159), (4.800, 0.500, -0.700, -0.048, 0.108), (4.950, 0.462, -0.662, -0.027, 0.096), (5.080, 0.392, -0.594, -0.008, 0.080),
         (5.190, 0.280, -0.482, 0.008, 0.060), (5.260, 0.150, -0.350, 0.018, 0.040), (5.300, 0.010, -0.210, 0.024, 0.018), (5.310, -0.060, -0.140, 0.026, 0.008)]
_SET = [(0.0, -0.665, -0.660, 0.018), (0.300, -0.662, -0.665, 0.018), (0.450, -0.657, -0.670, 0.018), (0.600, -0.650, -0.678, 0.018), (0.800, -0.626, -0.672, 0.020), (1.000, -0.602, -0.640, 0.022),
        (1.200, -0.575, -0.592, 0.022), (1.500, -0.533, -0.550, 0.022), (1.900, -0.474, -0.491, 0.022), (2.500, -0.390, -0.403, 0.021), (3.300, -0.276, -0.286, 0.020), (4.000, -0.175, -0.183, 0.019),
        (4.800, -0.060, -0.066, 0.017), (4.950, -0.037, -0.043, 0.015), (5.080, -0.016, -0.022, 0.012), (5.190, 0.003, -0.003, 0.008), (5.260, 0.015, 0.011, 0.004), (5.310, 0.026, 0.026, 0.0)]

# Her coat: khaki green and a dark blue-grey, two of the three colours France painted her in, in large patches, over a light
# blue-grey; the line between them low on her sides, a fixed share of her depth.
_PATCH = 1.90
_EDGE = 0.38                                                # (how sharp the patches' edges are: wide enough for her points to carry a smooth line, which the painted sheet then draws crisp)


def coat():
    """Her camouflage field: the game's own noise at her patches' size, on her cowling as on the rest of her."""
    def field(p):
        return _EDGE * (noise.noise(Vector(((p.x + 9.1) / _PATCH, (p.y * 1.15 + 38.9) / _PATCH, 0.0))) - 0.02)
    return field


def _under(p, n):
    if p.x < -4.0 and abs(p.y) < 0.12 and p.z > 0.15 or p.x < -4.86 and abs(p.y) < 0.13:      # (her fin, and the foot of her tail post)
        return False
    if n.z > 0.35 and p.z < -0.30:                          # (the top of her wing and its fillet, where they meet her body)
        return False
    if 0.2 < p.x < 1.12 and p.z < -0.45 and n.x > 0.25:     # (the nose of her wing at its root)
        return n.z < -0.3
    if p.x > 1.88 and abs(p.y) < 0.62:                      # (the front of her cowling: the line runs on level round her chin)
        return p.z < -0.428
    for (xa, za, wa, ha), (xb, zb, wb, hb) in zip(_HULL[9:], _HULL[10:]):
        if xb <= p.x <= xa:
            t = (xa - p.x) / max(xa - xb, 1e-9)
            zc, w, h = za + (zb - za) * t, wa + (wb - wa) * t, ha + (hb - ha) * t
            if p.x < -1.15 and -0.80 < p.z < -0.55 and abs(p.y) < 1.30 and abs(p.y) > 0.015 + w * max(0.0, 1.0 - abs((p.z - zc) / h) ** 3.0) ** 0.3333:
                return n.z < -0.7                           # (the sharp back edge of her wing's fillet, outside her body)
            if abs(p.y) < w + 0.02 and abs(p.z - zc) < 0.72 * h or abs(p.y) < 0.62 * w and zc < p.z < zc + h + 0.05:
                return p.z < zc - 0.430 * h
    return n.z < -0.3


def _cloth(p):
    """Doped cloth: the sides of her body behind her cockpit's glass, and her tail. The rest of her is smooth sheet, ply with a skin of metal."""
    return p.x < -2.33 or abs(p.y) > 0.62 or p.x < -0.95 and p.z > 0.24      # (nor on the lip under her hood's rail)


NUMBERS = {
    "title": "M.S.406 (our own model)",
    "hull": _HULL, "square": 3.2, "taper": _TAPER, "round_below": _BELLY, "round_above": _NOSE,
    "screw": 1.40, "blades": 3, "blade_rows": True, "spinner": _SPINNER, "nose_back": 0.30, "under_at": _under, "cloth": _cloth, "no_side_line": True,
    "stubs": (1.760, 0.860, 30.0), "stub_size": (0.085, 0.034, 0.042),                        # (her Hispano's six exhaust stubs each side, high along her cowling)
    "hub_gun": 0.085,                                       # (her cannon's muzzle, standing this far out of her spinner's tip)
    "hoods": hood_of([(_FOOT[0], _FOOT[2], _FOOT[1], 0.01), (-0.950, 0.420, 0.360, 0.400), (-0.980, 0.420, 0.360, 0.412)]
                     + [(x, sl, 0.360, top - sl) for x, sl, sh, top in _HOOD]),
    "canopy": _canopy,
    "opening": (-1.060, -1.720, 56.0), "elbows_in": True,   # (her cockpit, open under the glass from her instrument panel to behind her seat)
    "frames_paint": "upper",
    "wing": _WING, "wing_set": _SET,
    "aileron": (0.552, 0.904, 0.82), "flap": (0.245, 0.546, 0.82),
    # (her tailplane low on her tail, its leading edge swept, its tips round, cut away at its root for her rudder)
    "tail": [(0.0, -4.200, -5.030, -0.235, 0.100), (0.10, -4.225, -5.050, -0.235, 0.100), (0.17, -4.242, -5.198, -0.235, 0.100), (0.25, -4.260, -5.197, -0.235, 0.099), (0.70, -4.360, -5.190, -0.232, 0.091),
             (1.10, -4.450, -5.182, -0.229, 0.080), (1.42, -4.521, -5.172, -0.227, 0.067), (1.56, -4.570, -5.135, -0.226, 0.056), (1.67, -4.640, -5.070, -0.225, 0.042), (1.75, -4.730, -4.980, -0.224, 0.026),
             (1.795, -4.820, -4.885, -0.224, 0.008)],
    "elevator": (0.100, 0.80, 0.560),
    # (her fin and rudder: the rudder hinged straight up and down at her tail post)
    "fin": [(0, -5.010, -5.070, -0.425, 0.020), (0, -5.000, -5.210, -0.390, 0.040), (0, -4.990, -5.400, -0.330, 0.056), (0, -4.980, -5.590, -0.255, 0.070), (0, -4.950, -5.672, -0.150, 0.082), (0, -4.900, -5.692, -0.020, 0.092),
            (0, -4.700, -5.627, 0.200, 0.104), (0, -4.320, -5.584, 0.330, 0.112), (0, -4.130, -5.568, 0.380, 0.114), (0, -4.262, -5.556, 0.420, 0.114), (0, -4.350, -5.530, 0.500, 0.112), (0, -4.420, -5.498, 0.600, 0.110),
            (0, -4.573, -5.400, 0.900, 0.102), (0, -4.700, -5.318, 1.150, 0.092), (0, -4.777, -5.268, 1.300, 0.078), (0, -4.830, -5.225, 1.380, 0.064), (0, -4.890, -5.165, 1.440, 0.047), (0, -4.952, -5.105, 1.474, 0.030),
            (0, -5.000, -5.060, 1.490, 0.010)],
    "rudder": (0.0, 1.0, 0.48),
    "rudder_line": ([(-0.425, -5.030), (1.490, -5.030)], ((-0.425, -5.030), (1.490, -5.030))),
    "patch": 1.0, "colours": {"upper": "484B36", "upper2": "3A4146", "under": "98A4A9", "nose": "484B36", "boss": "33352F"},
    "nation_paint": True,
    "grain": {"hull": 0.16, "wing": 0.26, "tail": 0.20, "fin": 0.18}, "plain_extras": (8, 0.5, 5),
    "lines": (0.6, 0.45),
    "well": (0.78, 0.42, 0.33), "mast": (-2.430, 0.680, 1.370, 0.0),
    "hull_lines": [1.86, 1.00, 0.22, -0.50, -0.90, -2.32, -3.00, -4.05],
    "scoops": [
        # (her radiator's bath, let down under her belly, faired into the deep belly behind it)
        ([(0.765, -0.945, 0.290, 0.085), (0.745, -0.945, 0.318, 0.112), (0.690, -0.945, 0.326, 0.124), (0.400, -0.945, 0.328, 0.127), (0.150, -0.945, 0.322, 0.122), (-0.100, -0.930, 0.290, 0.100), (-0.350, -0.900, 0.200, 0.060)], 0.0, 2.8)],
    "extras": [
        # (the dark mouth of her radiator's bath)
        ("body", ([(0.775, -0.945, 0.004, 0.070), (0.770, -0.945, 0.262, 0.074), (0.762, -0.945, 0.262, 0.074), (0.755, -0.945, 0.004, 0.070)], 0.0, 2.8, "engine", "fine"))],
    # (her owner's marking on each side behind her cockpit and on each wing, top and bottom)
    "side_marks": [(-2.98, 0.27, "*")], "wing_marks": [(3.75, -0.03, 0.46, "*", "*", True, True)], "code": (-3.65, 0.22),
}

SEATS = [(0, -1.42, 0.0, 0.0)]                              # (her pilot, under the middle of her hood)
SEAT_DROP = 0.03
TAIL_CUT = -3.45                                            # (where her tail comes away: behind her marking)

_GUN = 1.975                                                # (how far out her wing guns lie)


def finish(m, fine):
    """Her guns, intakes, scoops, gunsight, tail braces and skid (m: y to port)."""
    import planes
    G = planes.game()
    s = NUMBERS
    coat_of = G["coat_of"](s)
    hull = __import__("fitout").hull_body(G["Body"], s, fine)
    W = planes.set_wing(G["battle_wing_base"], s, G["curve"])(s["wing"])
    for hand, nm in ((1.0, "port"), (-1.0, "starboard")):
        wing = f"wing.{nm}"
        both = lambda v: outside.both(v, hand)
        # the machine gun in each wing, in a round fairing over the nose of it
        rows = [(0.806, 0.020, 0.022), (0.796, 0.062, 0.070), (0.765, 0.100, 0.115), (0.700, 0.126, 0.146), (0.600, 0.135, 0.158), (0.480, 0.132, 0.154), (0.390, 0.112, 0.138), (0.320, 0.076, 0.112), (0.270, 0.020, 0.070)]
        rows = [(x, -0.442, w, h) for x, w, h in (rows if fine else rows[::2])]
        body = G["Body"](rows, 2.0)
        n = 18 if fine else 7
        rings = [[both((x, body.at(x, 2.0 * math.pi * k / n).y + _GUN, body.at(x, 2.0 * math.pi * k / n).z)) for k in range(n)] for x in body.xs(0.09 if fine else 0.5)]
        outside.coated(m, wing, rings, coat_of, (True, True))
        m.use(wing)
        m.rod(both((0.770, _GUN, -0.490)), both((1.110, _GUN, -0.490)), 0.018, "gunmetal", 0.015, sides=10 if fine else 5)
        m.socket(f"gun.{1 if hand > 0.0 else 2}", both((1.120, _GUN, -0.490)), (1, 0, 0), part=wing, note="a gun's muzzle in her wing's nose")
        # the small scoop on each cheek of her cowling
        m.use("plane")
        rows = [(2.012, 0.060, 0.062), (1.980, 0.074, 0.070), (1.880, 0.078, 0.068), (1.760, 0.070, 0.062), (1.640, 0.050, 0.046), (1.540, 0.020, 0.022), (1.505, 0.005, 0.006)]
        rows = rows if fine else rows[::2]
        n = 14 if fine else 6
        ys = [outside.on_side(hull, x, -0.215, 1.0)[0].y for x, w, h in rows]
        rings = [[both((x, y - 0.012 + math.cos(2.0 * math.pi * k / n) * w, -0.215 + math.sin(2.0 * math.pi * k / n) * h)) for k in range(n)] for (x, w, h), y in zip(rows, ys)]
        outside.coated(m, "plane", rings, coat_of, (True, True))
        m.use("plane")
        m.skin([[both((x, ys[0] - 0.012 + g * math.cos(2.0 * math.pi * k / n) * 0.052, -0.215 + g * math.sin(2.0 * math.pi * k / n) * 0.054)) for k in range(n)] for x, g in ((2.008, 1.0), (2.0155, 0.98))], "engine", (False, True))
        # the strut that braces her tailplane from above
        T = G["Wing"](s["tail"])
        root, _ = outside.on_side(hull, -4.700, 0.120, 1.0, -0.02)
        outside.strut(m, "tail", both(root), both((-4.735, 0.870, T.at(0.87, 0.45, True).z - 0.006)), 0.062, 0.028, "upper", flare=(0.5, 0.8), flare_long=0.07)
        if fine:
            Wh = planes.set_wing(G["battle_wing_base"], s, G["curve"])(s["wing"], -hand)
            m.use(wing)
            # the joints of the sheets on her wing: its nose strip, and one at each of its ribs, in pairs as she shows them
            for upper in (True, False):
                outside.scribed(m, Wh, [(y, 0.045) for y in (1.20 + 0.30 * k for k in range(13))], 0.0030, "seam" if upper else "seam_under", upper)
                for y in (1.32, 2.18, 2.77, 3.52, 4.17, 4.74):
                    for off in (0.0, 0.05):
                        outside.scribed(m, Wh, [(y + off, 0.045 + (0.80 - 0.045) * k / 5.0) for k in range(6)], 0.0022, "seam" if upper else "seam_under", upper)
            m.use("plane")
            # the long joint along her side from her cowl to her tail post, and the lower edge of her engine's panels
            for paint, pts in (("line", [(2.09 - 0.187 * k, 0.142 + 0.0068 * k) for k in range(11)]), ("line", [(0.20 - 0.21 * k, 0.210) for k in range(13)]),
                               ("seam", [(2.05 - 0.13 * k, -0.345) for k in range(6)]), ("seam", [(1.40 - 0.12 * k, -0.306) for k in range(6)])):
                on = [outside.on_side(hull, x, z, hand) for x, z in pts]
                m.strip([q for q, _ in on], [o for _, o in on], 0.005 if paint == "line" else 0.003, paint, lift=0.0015)
            # the stringers under the cloth of her sides behind her cockpit
            for z0, z1 in ((0.200, 0.190), (0.045, 0.062), (-0.140, -0.080), (-0.300, -0.215), (-0.480, -0.355), (-0.610, -0.460)):
                on = [outside.on_side(hull, -2.38 - 0.21 * k, z0 + (z1 - z0) * k / 8.0, hand) for k in range(9)]
                m.strip([q for q, _ in on], [o for _, o in on], 0.004, "seam_under" if z0 < -0.44 else "seam", lift=0.0015)
    if fine:
        # the slanting bar across the glass behind her hood, each side
        a, b, c = _HOOD[3], _HOOD[4], _HOOD[5]

        def pane(row, z):
            x, sl, (ys, zs), _ = row
            ya = hull.side_at(x, sl - 0.035) - 0.008
            return Vector((x, ya + (ys - ya) * (z - sl) / (zs - sl), z))
        for hand in (1.0, -1.0):
            on = [outside.both(pane(row, z), hand) for row, z in ((a, 0.672), (b, 0.555), (c, 0.442))]
            m.strip(on, [Vector((0.0, hand * 0.8, 0.6))] * 3, 0.024, "upper", lift=0.004)
    # the open intake in the chin of her cowling, under her spinner: a dark mouth lying on her skin, broad above, narrow below
    m.use("plane")

    def chin(x, y):
        """The place on her skin under her nose, y off her middle line."""
        lo, hi = -0.5 * math.pi, 0.0
        for _ in range(30):
            mid = 0.5 * (lo + hi)
            if abs(hull.at(x, mid).y) < y:
                lo = mid
            else:
                hi = mid
        q = hull.at(x, lo)
        return Vector((q.x, y, q.z)), hull.out(x, lo)
    rows = [(2.112, 0.150), (2.095, 0.168), (2.060, 0.170), (2.010, 0.166), (1.950, 0.140), (1.895, 0.100), (1.865, 0.066), (1.850, 0.030)]
    rows = rows if fine else rows[::3] + rows[-1:]
    k = 8 if fine else 3
    verts, faces = [], []
    for x, w in rows:
        for j in range(k + 1):
            y = w * (2.0 * j / k - 1.0)
            q, o = chin(x, abs(y))
            o = Vector((o.x, math.copysign(o.y, y) if y else 0.0, o.z)).normalized()
            verts.append(Vector((q.x, y, q.z)) + o * (0.005 if fine else 0.028))    # (clear of the far model's flat faces)
    for i in range(len(rows) - 1):
        for j in range(k):
            a = i * (k + 1) + j
            faces.append((a, a + 1, a + k + 2, a + k + 1))
    m.add(verts, faces, "engine", True, lambda mid: Vector((0.5, 0.0, -1.0)))
    if fine:
        # her gunsight's rail along the deck ahead of her windscreen, on two feet
        m.rod((-0.030, -0.085, 0.545), (-0.620, -0.085, 0.545), 0.006, "gunmetal", 0.006, sides=6)
        for x in (-0.220, -0.530):
            m.rod((x, -0.085, 0.470), (x, -0.085, 0.545), 0.007, "gunmetal", 0.006, sides=6)
        m.rod((-0.030, -0.085, 0.540), (-0.030, -0.085, 0.630), 0.005, "gunmetal", 0.004, sides=6)
    # her pitot head, far out of her starboard wing's nose
    y = 2.430
    z = W.at(y, 0.0, True).z
    m.use("wing.starboard")
    m.rod((W.lead(y) - 0.05, -y, z), (W.lead(y) + 0.42, -y, z), 0.016, "steel", 0.014, sides=8 if fine else 4)
    m.rod((W.lead(y) + 0.42, -y, z), (W.lead(y) + 1.00, -y, z), 0.010, "steel", 0.007, sides=6 if fine else 3)
    # her tail skid: a sprung leg under her tail, its foot trailing to a steel shoe
    m.use("tail")
    keel = hull.at(-4.61, -math.pi / 2.0).z
    outside.strut(m, "tail", (-4.590, 0.0, keel + 0.06), (-4.628, 0.0, -0.690), 0.055, 0.045, "leg", flare=(0.8, 0.0), flare_long=0.09)
    path = [(-4.625, 0.0, -0.680, 0.024), (-4.660, 0.0, -0.722, 0.024), (-4.720, 0.0, -0.735, 0.021), (-4.780, 0.0, -0.765, 0.019), (-4.830, 0.0, -0.800, 0.018)]
    outside.tube(m, "tail", path, 0.02, "leg", sides=10)
    m.use("tail")
    m.rod((-4.845, -0.030, -0.808), (-4.845, 0.030, -0.808), 0.030, "steel", sides=12 if fine else 5)
