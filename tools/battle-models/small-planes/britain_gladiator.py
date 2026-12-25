"""The Gloster Gladiator Mk II, the biplane a dozen small countries still flew in 1939 and 1940: Norway, Sweden, Finland,
Latvia, Lithuania, Belgium, Ireland, Portugal, Iraq, Egypt and China. She takes the plain `Fighter`'s place for them.

Her lines are measured from a public three-view drawing (below) and checked against her published measures (span 9.83 m,
length 8.36 m, height 3.53 m, a Bristol Mercury of 1.31 m across): measured, not traced, and nothing of the drawing is
used but its measures. The numbers are in the game's form (game/plane_numbers.py: stations of the fuselage as (x, z of
its middle, half its width, half its height), sections of a flying surface as (how far out, leading edge, trailing edge,
height, thickness)), x ahead, z up, in metres, with the airscrew's axis at z = 0.

What planes.py reads from here: NAME and NUMBERS; SEATS, SEAT_DROP; coat(); TAIL_CUT; finish() (her lower wing, all her
struts, her legs, her guns, her collector ring and pipes: outside.py). planes.land takes all of these in.
"""
import math

from mathutils import Vector, noise

import outside
from fighters import hood_of

NAME = "Gladiator"

# ---- the Gladiator Mk II ----------------------------------------------------------------------------------------------
# Measured from "Gloster Gladiator 3-view.svg" (Wikimedia Commons, CC BY-SA: its measures only are used) at 216.3 pixels
# to the metre by its own scale bar: her span 9.80 m on it against the real 9.83 m. Its side view stands on her tail, 13.4
# degrees nose up: it was turned level about her airscrew's axis first. x = 2.45 at her airscrew. The drawing is a Mk I
# with a two-bladed wooden airscrew; she is the Mk II most of these countries bought last, with the three-bladed metal
# one and its small pointed spinner.
#
# Her shape: two wings of one chord, the upper 0.75 m ahead of the lower and joined to it by one pair of struts a side,
# rounded at their tips; the upper held over her nose by its cabane, cut away in front of her pilot; a short round cowl,
# its front the ring that gathers her exhaust, nine blisters over her valve gear; an oval body, metal in front and cloth
# over stringers behind; her cockpit's framed glass standing up into a high turtledeck that runs down to a point; a tall
# oval fin and rudder; single cantilever legs, each a broad blade with a bare wheel; a small tailwheel.
_HULL = [(2.740, 0.0, 0.008, 0.008), (2.728, 0.0, 0.045, 0.045), (2.690, 0.0, 0.085, 0.085), (2.630, 0.0, 0.120, 0.120),
         (2.550, 0.0, 0.148, 0.148), (2.460, 0.0, 0.165, 0.165), (2.392, 0.0, 0.170, 0.170), (2.386, 0.0, 0.120, 0.120),
         (2.300, 0.0, 0.120, 0.120), (2.296, 0.0, 0.080, 0.080), (2.248, 0.0, 0.080, 0.080),
         (2.246, 0.0, 0.540, 0.540), (2.240, 0.0, 0.566, 0.566), (2.222, 0.0, 0.592, 0.592), (2.180, 0.0, 0.619, 0.619),
         (2.100, 0.0, 0.640, 0.640), (2.000, 0.0, 0.652, 0.652), (1.850, 0.0, 0.657, 0.657), (1.700, 0.0, 0.653, 0.653), (1.560, 0.0, 0.640, 0.640),
         (1.552, 0.050, 0.440, 0.440), (1.460, 0.060, 0.458, 0.480), (1.300, 0.068, 0.480, 0.545), (1.100, 0.055, 0.498, 0.600), (0.850, 0.030, 0.514, 0.660),
         (0.500, 0.028, 0.530, 0.692), (0.000, 0.048, 0.544, 0.717), (-0.400, 0.056, 0.547, 0.716), (-0.700, 0.066, 0.545, 0.720), (-1.000, 0.095, 0.538, 0.745),
         (-1.250, 0.140, 0.529, 0.780), (-1.420, 0.172, 0.520, 0.803), (-1.700, 0.155, 0.503, 0.770), (-2.000, 0.122, 0.482, 0.718), (-2.400, 0.075, 0.447, 0.635),
         (-2.750, 0.042, 0.412, 0.548), (-3.000, 0.043, 0.382, 0.517), (-3.500, 0.050, 0.290, 0.450), (-4.000, 0.040, 0.190, 0.372), (-4.400, 0.030, 0.108, 0.318),
         (-4.700, 0.020, 0.052, 0.285), (-4.790, 0.018, 0.020, 0.270)]
_HUB = 7                                                    # (the first stations are her spinner, which turns)
# (her section is an oval with its sides a little flat; behind her cockpit it is drawn in to the ridge of her turtledeck,
#  which is gone by the time it reaches her tailplane)
_TAPER = (0.34, 0.16, [(1.55, 0.0), (0.4, 0.15), (-0.2, 0.45), (-0.9, 0.75), (-1.45, 1.0), (-2.4, 1.0), (-2.9, 0.8), (-3.6, 0.55), (-4.8, 0.3)])


# Her canopy: the narrow flat front pane, a broad pane each side swept back to the hoop; the hood that slides back, with
# two frames close together at its back edge; and the fixed glass behind it that runs into her turtledeck.
_FOOT = (-0.05, 0.085, 0.760)
_HEAD = (-0.420, 0.110, 1.035)
_HOOD = [(-0.470, 0.625, (0.205, 0.925), 1.050), (-0.670, 0.625, (0.212, 0.930), 1.056), (-0.950, 0.632, (0.212, 0.930), 1.052), (-1.400, 0.690, (0.200, 0.880), 1.000)]
_TUCK = (-1.480, 0.690, (0.170, 0.850), 0.960)


def _canopy(hull):
    out = lambda x, z: hull.side_at(x, z) + 0.012
    sills = [(x, out(x, z), z) for x, z in ((-0.20, 0.655), (-0.42, 0.628), (-0.455, 0.625))]
    screen = outside.windscreen(hull, _FOOT, _HEAD, sills, (-0.455, (0.203, 0.922), 1.048))
    rows = [(x, sl, out(x, sl), sh, top) for x, sl, sh, top in _HOOD]
    x, sl, sh, top = _TUCK
    return [screen, outside.hood(hull, rows, tuck=(x, sl, max(out(x, sl) - 0.02, sh[0] + 0.01), sh, top))]


# Her upper wing (metres out; 1.72 m of chord to its rounded tips; its trailing edge cut away over her cockpit's front), and
# how it is set on her: level over her body, then rising three degrees to its tips, its nose 2.5 degrees up; its underside
# nearly flat.
_WING = [(0.0, 1.315, -0.040, 1.055, 0.150), (0.30, 1.325, -0.075, 1.053, 0.155), (0.60, 1.355, -0.170, 1.050, 0.160), (0.85, 1.385, -0.255, 1.047, 0.166),
         (1.05, 1.402, -0.318, 1.046, 0.168), (1.80, 1.405, -0.318, 1.074, 0.168), (2.60, 1.405, -0.316, 1.103, 0.168), (3.70, 1.402, -0.313, 1.143, 0.164),
         (4.00, 1.375, -0.270, 1.154, 0.156), (4.25, 1.310, -0.165, 1.163, 0.142), (4.50, 1.170, 0.000, 1.172, 0.118), (4.70, 1.005, 0.195, 1.179, 0.088),
         (4.82, 0.865, 0.350, 1.183, 0.060), (4.885, 0.750, 0.480, 1.186, 0.036), (4.915, 0.630, 0.600, 1.187, 0.008)]
_TILT = 0.0436                                              # (her wings' nose-up setting, as a slope)


def _setting(rows, bow):
    """Each section's leading and trailing edge turned nose up about its middle, and how much it is bowed."""
    out = []
    for u, lead, trail, z, thick in rows:
        half = 0.5 * (lead - trail) * _TILT
        out.append((u, z + half, z - half, bow * min(1.0, thick / 0.12)))
    return out


_SET = _setting(_WING, 0.030)
# (her lower wing: the same wing 0.745 m further aft, its trailing edge cut away from her body out to 1.5 m)
_BACK = 0.745
_LOWER = [(0.0, 0.640, -0.860, -0.590, 0.168), (0.60, 0.650, -0.862, -0.585, 0.168), (1.02, 0.657, -0.868, -0.575, 0.168), (1.24, 0.660, -0.975, -0.567, 0.168), (1.47, 0.660, -1.075, -0.559, 0.168)]
_LOWER += [(u, a - _BACK, b - _BACK, z - 1.613, t) for u, a, b, z, t in _WING if u > 1.5]
_LSET = _setting(_LOWER, 0.030)

# Her coat: dark green and dark earth in broad wandering patches, over a pale grey, the line between them low on her sides.
_PATCH = 1.75
_EDGE = 0.38                                                # (how sharp their edges are: wide enough for her points to carry a smooth line, which the painted sheet then draws crisp)


def coat():
    """Her camouflage field: the game's own noise at her patches' size, on her cowling as on the rest of her; her lower wing's
    patches are not her upper wing's."""
    def field(p):
        low = 7.7 if p.z < -0.30 and abs(p.y) > 0.56 else 0.0
        return _EDGE * (noise.noise(Vector(((p.x + 11.9 + low) / _PATCH, (p.y * 1.2 + 4.1) / _PATCH, 0.0))) - 0.02)
    return field


def _under(p, n):
    if n.z > 0.35 and p.z < -0.3 and p.x < 0.70:              # (the top of her lower wing, where it meets her body)
        return False
    if p.x < -3.8 and abs(p.y) < 0.09 and p.z > 0.2 or p.x < -4.46 and abs(p.y) < 0.12:      # (her fin, and the foot of her tail post)
        return False
    for (xa, za, wa, ha), (xb, zb, wb, hb) in zip(_HULL[11:], _HULL[12:]):
        if xb <= p.x <= xa:
            t = (xa - p.x) / max(xa - xb, 1e-9)
            zc, w, h = za + (zb - za) * t, wa + (wb - wa) * t, ha + (hb - ha) * t
            if abs(p.y) < w + 0.02 and abs(p.z - zc) < 0.72 * h or abs(p.y) < 0.62 * w and zc < p.z < zc + h + 0.05:
                return p.z < zc - 0.547 * h
    return n.z < -0.3


def _cloth(p):
    """Doped cloth over ribs and stringers: her wings, her tail, and her body behind her cockpit. Her skin is metal ahead of it."""
    return p.x < -1.47 or abs(p.y) > 0.62 or p.z > 0.95 and p.x > -0.36


NUMBERS = {
    "title": "Gladiator (our own model)",
    "hull": _HULL, "square": 2.2, "taper": _TAPER,
    "screw": 1.60, "blades": 3, "blade_rows": True, "spinner": _HUB, "engine": "radial", "lip": 2.261, "nose_back": 1.90, "no_gills": True, "under_at": _under, "cloth": _cloth,
    "hoods": hood_of([(_FOOT[0], _FOOT[2], _FOOT[1], 0.01), (-0.42, 0.628, 0.300, 0.407), (-0.455, 0.625, 0.300, 0.423)]
                     + [(x, sl, 0.300, top - sl) for x, sl, sh, top in _HOOD]),
    "canopy": _canopy,
    "opening": (-0.40, -1.20, 54.0), "elbows_in": True,     # (her cockpit, open under the glass from her instrument panel to behind her seat)
    "frames_paint": "upper",
    "wing": _WING, "wing_set": _SET,
    # (an aileron on each of her four wings; the split flap inboard of it)
    "aileron": (0.520, 0.925, 0.77), "flap": (0.225, 0.505, 0.80),
    # (her tailplane low on her tail, oval, its root cut away for her rudder)
    "tail": [(0.0, -3.900, -4.660, -0.030, 0.110), (0.10, -3.900, -4.700, -0.030, 0.110), (0.20, -3.900, -4.980, -0.030, 0.110), (0.30, -3.900, -5.160, -0.030, 0.110),
             (0.45, -3.902, -5.270, -0.030, 0.108), (0.80, -3.930, -5.200, -0.030, 0.100), (1.20, -4.020, -5.020, -0.030, 0.086), (1.45, -4.130, -4.870, -0.030, 0.070),
             (1.60, -4.235, -4.750, -0.030, 0.052), (1.70, -4.335, -4.655, -0.030, 0.034), (1.755, -4.430, -4.570, -0.030, 0.018), (1.775, -4.490, -4.520, -0.030, 0.006)],
    "elevator": (0.115, 0.90, 0.48),
    # (her fin and rudder, one tall oval: below her spine the fin is inside her tail; the rudder hinged at her tail post)
    "fin": [(0, -4.740, -4.840, -0.250, 0.030), (0, -4.700, -5.060, -0.215, 0.050), (0, -4.640, -5.250, -0.160, 0.060), (0, -4.500, -5.440, -0.060, 0.070), (0, -4.350, -5.570, 0.080, 0.080),
            (0, -4.150, -5.640, 0.250, 0.092), (0, -3.930, -5.668, 0.410, 0.100), (0, -3.990, -5.665, 0.560, 0.100), (0, -4.070, -5.630, 0.750, 0.096), (0, -4.160, -5.580, 0.920, 0.090),
            (0, -4.260, -5.505, 1.070, 0.082), (0, -4.365, -5.420, 1.190, 0.074), (0, -4.460, -5.330, 1.280, 0.066), (0, -4.570, -5.215, 1.355, 0.056), (0, -4.700, -5.080, 1.415, 0.042),
            (0, -4.800, -5.000, 1.445, 0.028), (0, -4.880, -4.950, 1.460, 0.010)],
    "rudder": (0.0, 1.0, 0.48),
    "rudder_line": ([(-0.250, -4.790), (1.460, -4.885)], ((-0.250, -4.790), (1.460, -4.885))),
    "patch": 1.0, "colours": {"upper": "424935", "upper2": "65573F", "under": "A3AAA6", "nose": "424935", "boss": "2C2D2C"},
    "nation_paint": True,
    "grain": {"hull": 0.15, "wing": 0.24, "tail": 0.22, "fin": 0.20}, "plain_extras": (8, 0.5, 5),
    "lines": (0.6, 0.45),
    # (the nine heads of her Mercury in the open mouth of her cowl)
    "heads": (9, 1, 0.405, 0.098, 0.050), "mouth": 0.540,
    "exhaust": False, "pitot": 0.80,
    "hull_lines": [1.10, 0.18, -1.47, -2.03, -3.42],
    "extras": [
        # (the engine's nose case in the open mouth of her cowl, back inside her heads; the backplate of her airscrew's hub)
        ("rod", ((1.98, 0.0, 0.0), (2.238, 0.0, 0.0), 0.29, 0.20, "engine", "fine")),
        ("rod", ((2.238, 0.0, 0.0), (2.302, 0.0, 0.0), 0.130, 0.105, "boss", "fine")),
        ("rod", ((2.296, 0.0, 0.0), (2.389, 0.0, 0.0), 0.128, 0.128, "boss", "fine"))],
    # (her owner's marking on each side behind her cockpit, on her upper wing above and her lower wing beneath: see finish)
    "side_marks": [(-2.38, 0.29, "*")], "wing_marks": [(3.55, 0.56, 0.56, "*", "*", True, True)], "code": (-3.30, 0.22),
}

SEATS = [(0, -0.86, 0.0, 0.0)]                              # (her pilot, under the back of her sliding hood)
SEAT_DROP = 0.075
TAIL_CUT = -2.90                                            # (where her tail comes away: behind her marking)

_WHEEL = (1.000, 1.100, -1.645, 0.395, 0.185)               # (x, how far out, height of its middle, its radius, its breadth)
_OUT = 3.53                                                 # (how far out her interplane struts stand)


def finish(m, fine):
    """Her lower wing, struts, legs, guns, collector ring and pipes (m: y to port)."""
    import planes
    G = planes.game()
    s = NUMBERS
    coat_of = G["coat_of"](s)
    hull = __import__("fitout").hull_body(G["Body"], s, fine)
    U = planes.set_wing(G["battle_wing_base"], s, G["curve"])(s["wing"])
    lower = outside.second_wing(m, G, _LOWER, _LSET, coat_of, 0.22, step=0.30, hinge=(2.56, 4.55, 0.77),
                                ribs=[0.95 + 0.33 * k for k in range(11)], 
                                far=(0.22, 1.02, 1.47, 3.70, 4.25, 4.60, 4.82, 4.915))[1]

    if fine:                                               # (the ribs under the cloth of her upper wing: her ailerons and flaps are parts of their own)
        for hand, part in ((-1.0, "wing.port"), (1.0, "wing.starboard")):
            m.use(part)
            outside.ribbed(m, planes.set_wing(G["battle_wing_base"], s, G["curve"])(s["wing"], hand), [1.20 + 0.33 * k for k in range(11)], 0.75)
            m.use("tail")
            outside.ribbed(m, G["Wing"](s["tail"], hand), (0.45, 0.72, 0.99, 1.26, 1.50), 0.46)
        outside.ribbed(m, G["Wing"](s["fin"], 1.0, True, 0.0), (0.50, 0.74, 0.98, 1.20), 0.46)

    def place(W, y, x, top):
        """The height of a wing's skin over a place."""
        lead, trail = W.lead(y), W.trail(y)
        return W.at(y, (lead - x) / (lead - trail), top).z
    # her owner's marking under her wings lies under the lower ones, not under the upper ones they hide
    for mk in m.marks or []:
        if mk.get("place") == "wing" and mk["facing"][2] < 0.0:
            x, y = mk["at"][0] - _BACK, abs(mk["at"][1])
            lead, trail = lower.lead(y), lower.trail(y)
            c = (lead - x) / (lead - trail)
            q, o = lower.at(y, c, False), lower.out(y, c, False)
            hand = 1.0 if mk["at"][1] > 0.0 else -1.0
            mk["at"] = [round(q.x, 3), round(y * hand, 3), round(q.z, 3)]
            mk["facing"] = [round(o.x, 3), round(o.y * (1.0 if q.y * hand > 0.0 else -1.0), 3), round(o.z, 3)]
    # the ring round the front of her cowl that gathers her exhaust, and a pipe from it down each side of her
    m.use("plane")
    prof = [(2.130, 0.630), (2.134, 0.646), (2.180, 0.636), (2.222, 0.610), (2.247, 0.580), (2.258, 0.553), (2.252, 0.534), (2.236, 0.526), (2.200, 0.524)]
    n, q = (48, 2.2) if fine else (12, 2.2)                 # (as square in section as her cowl)
    wide = [(abs(math.cos(2.0 * math.pi * k / n)) ** q + abs(math.sin(2.0 * math.pi * k / n)) ** q) ** (-1.0 / q) for k in range(n)]
    r1 = 0.0 if fine else 0.022
    m.skin([[Vector((x, (r + r1) * wide[k] * math.cos(2.0 * math.pi * k / n), (r + r1) * wide[k] * math.sin(2.0 * math.pi * k / n))) for k in range(n)]
            for x, r in (prof if fine else prof[1::2])], "exhaust", (False, False))
    if not fine:                                           # (the backplate of her airscrew's hub, as in `extras`)
        m.lathe((0.0, 0.0, 0.0), (1, 0, 0), [(2.300, 0.140), (2.389, 0.140)], "boss", 10, (False, False))
    for hand, nm in ((1.0, "port"), (-1.0, "starboard")):
        wing = f"wing.{nm}"
        both = lambda v: outside.both(v, hand)
        pipe = [(2.215, 0.405, -0.430, 0.046), (2.10, 0.438, -0.478, 0.058), (1.96, 0.452, -0.510, 0.066), (1.75, 0.455, -0.520, 0.062), (1.52, 0.440, -0.510, 0.056), (1.40, 0.430, -0.530, 0.052), (1.26, 0.405, -0.610, 0.050),
                (1.10, 0.375, -0.690, 0.050), (0.94, 0.355, -0.735, 0.050), (0.78, 0.350, -0.755, 0.050), (0.62, 0.350, -0.800, 0.050)]
        outside.tube(m, "plane", [tuple(both(p)) + (p[3],) for p in outside.smoothed(pipe, 25 if fine else 8)], 0.05, "exhaust", sides=12, mouth="engine")
        # her interplane struts, one before the other, and the four of her cabane
        for xu, xl, chord, thick in ((1.115, 0.395, 0.115, 0.040), (0.270, -0.450, 0.100, 0.036)):
            head = Vector((xu, _OUT, place(U, _OUT, xu, False) + 0.012))
            foot = Vector((xl, _OUT, place(lower, _OUT, xl, True) - 0.012))
            outside.strut(m, wing, both(foot), both(head), chord, thick, "upper", flare=(0.35, 0.35), flare_long=0.12)
        for xu, xl, zl, chord, thick in ((1.130, 0.960, 0.330, 0.088, 0.036), (0.260, 0.070, 0.350, 0.080, 0.034)):
            q, _ = outside.on_side(hull, xl, zl, 1.0, -0.02)
            outside.strut(m, "plane", both(q), both((xu, 0.985, place(U, 0.985, xu, False) + 0.012)), chord, thick, "upper", flare=(0.5, 0.35), flare_long=0.10)
        # her leg: one broad blade from the root of her lower wing down and out to the axle, a collar at its head, an elbow at its foot
        top = Vector((0.970, 0.262, -0.380))
        foot = Vector((0.985, 0.905, -1.560))
        outside.strut(m, "plane", both(top), both(foot), 0.225, 0.105, "upper", flare=(0.45, -0.12), flare_long=0.42, steps=3)
        outside.tube(m, "plane", [both(p) for p in ((0.985, 0.880, -1.500), (0.988, 0.915, -1.580), (0.994, 0.955, -1.630), (1.000, 1.010, -1.645), (1.000, 1.070, -1.645))], 0.048, "upper", sides=12)
        outside.wheel(m, "plane", both((_WHEEL[0], _WHEEL[1], _WHEEL[2])), _WHEEL[3], _WHEEL[4], hub=0.66, sides=32, far=(10, 6))
        # the gun in its fairing under each lower wing: the fairing, the barrel out of its nose
        y = 1.91
        zf = place(lower, y, 0.1, False)
        rows = [(0.600, 0.022, 0.030), (0.560, 0.045, 0.052), (0.440, 0.078, 0.085), (0.250, 0.100, 0.115), (0.000, 0.108, 0.128), (-0.250, 0.098, 0.112), (-0.480, 0.070, 0.078), (-0.660, 0.036, 0.038), (-0.780, 0.008, 0.008)]
        rows = [(x, place(lower, y, min(x, 0.60), False) - 0.38 * h, w, 0.62 * h) for x, w, h in (rows if fine else rows[::2])]
        body = G["Body"](rows, 2.1)
        n = 12 if fine else 6
        rings = [[both((x, body.at(x, 2.0 * math.pi * k / n).y + y, body.at(x, 2.0 * math.pi * k / n).z)) for k in range(n)] for x in body.xs(0.16 if fine else 0.9)]
        outside.coated(m, wing, rings, coat_of, (True, True), under=lambda p, q: "under")
        z0 = rows[0][1] - 0.012
        m.use(wing)
        m.rod(both((0.52, y, z0)), both((0.86, y, z0)), 0.017, "gunmetal", 0.014, sides=10 if fine else 5)
        m.socket(f"gun.{3 if hand > 0.0 else 4}", both((0.87, y, z0)), (1, 0, 0), part=wing, note="a gun's muzzle under her lower wing")
        # the gun in each side of her nose: its long trough in her skin, and the barrel lying in it
        m.use("plane")
        xs = [1.545 - 0.98 * k / 8.0 for k in range(9)]
        on = [outside.on_side(hull, x, -0.055, hand) for x in xs]
        m.strip([q for q, _ in on], [o for _, o in on], 0.026, "engine", lift=0.004)
        a, b = on[-1][0] + on[-1][1] * 0.002, on[2][0] + on[2][1] * 0.002
        m.rod(a, b, 0.018, "gunmetal", 0.014, sides=8 if fine else 5)
        m.socket(f"gun.{1 if hand > 0.0 else 2}", both((1.56, on[0][0].y * hand, -0.055)), (1, 0, 0), part="plane", note="a gun's muzzle in the side of her nose")
        # the stringers under the cloth of her rear fuselage
        if fine:
            for a0 in (-38.0, -20.0, -3.0, 13.0, 29.0, 46.0):
                xs = [-2.06 - 0.2 * k for k in range(11)]
                pts = [hull.at(x, math.radians(a0)) for x in xs]
                out = [hull.out(x, math.radians(a0)) for x in xs]
                m.strip([Vector((q.x, q.y * hand, q.z)) for q in pts], [Vector((o.x, o.y * hand, o.z)) for o in out], 0.004, "seam_under" if a0 < -33.0 else "seam", lift=0.0015)
    if fine:
        # the nine blisters round her cowl, one over each cylinder's valve gear
        for k in range(9):
            a = 0.5 * math.pi + 2.0 * math.pi * k / 9.0
            rows = [(1.935, 0.004, 0.004), (1.915, 0.034, 0.020), (1.870, 0.052, 0.036), (1.810, 0.050, 0.036), (1.745, 0.030, 0.022), (1.690, 0.004, 0.004)]
            up, side = Vector((0.0, math.cos(a), math.sin(a))), Vector((0.0, -math.sin(a), math.cos(a)))
            rings = [[Vector((x, 0.0, 0.0)) + up * (0.650 + math.sin(2.0 * math.pi * j / 8.0) * h) + side * (math.cos(2.0 * math.pi * j / 8.0) * w) for j in range(8)] for x, w, h in rows]
            outside.coated(m, "plane", rings, coat_of, (True, True))
    # her tailwheel on its raked leg
    keel = hull.at(-4.12, -math.pi / 2.0).z
    outside.strut(m, "tail", (-4.120, 0.0, keel + 0.05), (-4.285, 0.0, -0.560), 0.060, 0.045, "leg")
    for side in (1.0, -1.0) if fine else ():
        outside.strut(m, "tail", (-4.240, 0.058 * side, -0.440), (-4.300, 0.058 * side, -0.610), 0.040, 0.014, "leg")
    m.use("tail")
    m.rod((-4.245, -0.058, -0.448), (-4.245, 0.058, -0.448), 0.020, "leg", sides=8)
    outside.wheel(m, "tail", (-4.300, 0.0, -0.605), 0.145, 0.085, sides=16, far=(6, 4))
