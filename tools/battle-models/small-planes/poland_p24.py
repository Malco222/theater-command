"""The PZL P.24, the gull-winged fighter Poland built for others: Greece's fighter in October 1940 (the P.24F and G), and
Turkey's, Romania's and Bulgaria's. She takes the plain `Fighter`'s place for them.

Her lines are measured from a public three-view drawing of her sister, the P.11c, whose wing, tail, rear fuselage and
undercarriage she shares; her engine, her cowling, her canopy and her spats are laid out to her own published measures
(span 10.72 m, length 7.55 m, a Gnome-Rhone 14N of 1.30 m across). Measured, not traced, and nothing of the drawing is
used but its measures. The numbers are in the game's form (game/plane_numbers.py: stations of the fuselage as (x, z of
its middle, half its width, half its height), sections of a flying surface as (how far out, leading edge, trailing edge,
height, thickness)), x ahead, z up, in metres, with the airscrew's axis at z = 0.

What planes.py reads from here: NAME and NUMBERS; SEATS, SEAT_DROP; TAIL_CUT; finish() (her struts, her legs and spats, her
cannons' fairings, her tail skid: outside.py). planes.land takes all of these in.
"""
import math

from mathutils import Vector

import outside
from fighters import hood_of

NAME = "P24"


# ---- the P.24F and G, as Greece flew them in the autumn of 1940 -------------------------------------------------------
# Measured from "PZL 11c.svg" by Kaboldy (Wikimedia Commons, CC BY-SA 3.0: its measures only are used) at 325.7 pixels to
# the metre, her span the real 10.72 m; the side view, the plan and the head-on view stand at one scale. Her wing's leading
# edge at her struts is at x = 1.15; the P.11c's nose ended at x = 2.44, hers, with the longer two-row engine in its
# cowling, at x = 2.68; her rudder ends at x = -4.83.
#
# Her shape: the Pulawski wing, thin where it dips to her back just ahead of her cockpit, so that her pilot sees over it,
# climbing steeply to 1.2 m out and gently to 2 m, where it is thickest and her pair of struts a side meet it, and from
# there falling a little to its rounded tips; the round NACA cowling, broader than the body behind it; a deep oval
# fuselage; the framed canopy over her cockpit behind the wing, faired into a turtledeck that falls to her fin; her tall
# round-topped fin and rudder; a tailplane on her back, braced from below; fixed legs in a V with a teardrop spat on each
# wheel; a skid under her tail. Two 20 mm cannons in long fairings under her wing at the heads of her struts, a machine gun
# in the wing outside each.
_HULL = [(2.680, 0.0, 0.010, 0.010), (2.668, 0.0, 0.050, 0.050), (2.635, 0.0, 0.088, 0.088), (2.580, 0.0, 0.110, 0.110),
         (2.510, 0.0, 0.120, 0.120), (2.412, 0.0, 0.122, 0.122), (2.408, 0.0, 0.150, 0.150), (2.350, 0.0, 0.150, 0.150),
         (2.346, 0.0, 0.080, 0.080), (2.272, 0.0, 0.080, 0.080),
         (2.270, 0.0, 0.485, 0.485), (2.264, 0.0, 0.530, 0.530), (2.244, 0.0, 0.567, 0.567), (2.200, 0.0, 0.603, 0.603),
         (2.120, 0.0, 0.637, 0.637), (2.000, 0.0, 0.666, 0.666), (1.850, 0.0, 0.684, 0.684), (1.650, 0.0, 0.692, 0.692),
         (1.450, 0.0, 0.688, 0.688), (1.270, 0.0, 0.676, 0.676),
         (1.262, 0.018, 0.590, 0.612), (1.000, 0.026, 0.577, 0.620), (0.600, 0.036, 0.558, 0.618), (0.200, 0.045, 0.533, 0.610),
         (-0.160, 0.060, 0.508, 0.595), (-0.350, 0.071, 0.495, 0.586), (-0.600, 0.090, 0.478, 0.576), (-0.900, 0.125, 0.458, 0.577),
         (-1.190, 0.195, 0.437, 0.610), (-1.400, 0.273, 0.418, 0.662), (-1.500, 0.292, 0.410, 0.668), (-1.700, 0.285, 0.388, 0.632),
         (-2.000, 0.277, 0.353, 0.577), (-2.415, 0.265, 0.301, 0.506), (-2.800, 0.250, 0.253, 0.441), (-3.200, 0.240, 0.205, 0.368),
         (-3.610, 0.229, 0.145, 0.301), (-3.900, 0.236, 0.092, 0.265), (-4.080, 0.244, 0.048, 0.245), (-4.108, 0.250, 0.018, 0.220)]
_HUB = 7                                                    # (the first stations are her airscrew's hub and its cap, which turn)
# (her section is an oval, drawn in toward her spine behind her wing, where her turtledeck is narrower than her back)
_TAPER = (0.42, 0.10, [(2.68, 0.0), (0.2, 0.0), (-0.35, 0.25), (-0.9, 0.55), (-1.45, 0.70), (-2.4, 1.0), (-3.2, 0.8), (-4.1, 0.3)])

# Her canopy: the windscreen's flat front pane from its foot on her deck, behind the dip of her wing, to its head; a quarter
# pane each side; the hood that slides back, a frame at each end and one between; and behind it the glass tucked into the
# turtledeck, whose spine runs on from it.
_FOOT = (-0.30, 0.15, 0.655)
_HEAD = (-0.605, 0.150, 0.965)
_SILLS = [(-0.45, 0.316, 0.505), (-0.605, 0.306, 0.505), (-0.70, 0.303, 0.505)]
_BACK = (-0.70, (0.225, 0.865), 0.995)
_HOOD = [(-0.72, 0.505, 0.304, (0.228, 0.865), 1.000), (-1.06, 0.510, 0.312, (0.230, 0.868), 1.004), (-1.40, 0.535, 0.349, (0.224, 0.855), 0.984)]
_TUCK = (-1.52, 0.560, 0.322, (0.180, 0.805), 0.945)


def _canopy(hull):
    return [outside.windscreen(hull, _FOOT, _HEAD, _SILLS, _BACK), outside.hood(hull, _HOOD, tuck=_TUCK)]


# Her wing (metres out; its leading edge straight, its trailing edge cut away to her fuselage inside 1.2 m, straight and
# drawn in beyond 1.5 m, its tip rounded), and how it is set on her (outside the dip its leading edge stands 13 cm over its
# trailing edge; its underside is nearly flat): the head-on view's upper and lower lines, the side view's outer section.
_WING = [(0.0, 1.225, -0.100, 0.56, 0.060), (0.220, 1.215, -0.098, 0.58, 0.072), (0.453, 1.205, -0.095, 0.64, 0.090),
         (0.700, 1.196, -0.375, 0.70, 0.140), (0.952, 1.187, -0.660, 0.76, 0.180), (1.080, 1.182, -0.760, 0.79, 0.192),
         (1.194, 1.178, -0.828, 0.82, 0.200), (1.506, 1.167, -0.828, 0.84, 0.224), (1.850, 1.155, -0.780, 0.86, 0.246),
         (1.966, 1.151, -0.761, 0.86, 0.250), (2.080, 1.146, -0.750, 0.86, 0.247),
         (2.754, 1.120, -0.665, 0.88, 0.216), (3.500, 1.092, -0.560, 0.89, 0.183), (4.290, 1.062, -0.441, 0.90, 0.150),
         (4.640, 1.048, -0.355, 0.90, 0.134), (4.860, 1.040, -0.254, 0.90, 0.110), (5.050, 1.030, -0.122, 0.90, 0.084),
         (5.160, 0.985, -0.005, 0.90, 0.064), (5.240, 0.915, 0.090, 0.90, 0.048), (5.306, 0.815, 0.235, 0.90, 0.033),
         (5.342, 0.715, 0.360, 0.90, 0.020), (5.360, 0.610, 0.480, 0.90, 0.008)]
_SET = [(0.0, 0.560, 0.450, 0.004), (0.220, 0.578, 0.465, 0.005), (0.453, 0.640, 0.630, 0.008), (0.700, 0.705, 0.690, 0.010),
        (0.952, 0.785, 0.748, 0.014), (1.080, 0.825, 0.772, 0.017), (1.194, 0.858, 0.786, 0.020), (1.506, 0.893, 0.793, 0.025),
        (1.850, 0.926, 0.796, 0.028), (1.966, 0.934, 0.797, 0.029), (2.080, 0.936, 0.799, 0.029), (2.754, 0.937, 0.812, 0.029),
        (3.500, 0.937, 0.830, 0.028), (4.290, 0.936, 0.850, 0.026), (4.640, 0.934, 0.860, 0.024), (5.050, 0.927, 0.875, 0.018),
        (5.240, 0.921, 0.892, 0.010), (5.360, 0.917, 0.914, 0.0)]

# Where her pale blue begins: along her sides on a line of her own, a fixed share of her depth, so that it runs from low on
# her behind the cowl to her tail without a wave; under her wings and her tailplane, on what looks down. Her cowling, her
# fin and her rudder are khaki all round.
def _under(p, n):
    if p.x > 1.265 or (p.x < -3.0 and abs(p.y) < 0.085 and p.z > 0.25):
        return False
    for (xa, za, wa, ha), (xb, zb, wb, hb) in zip(_HULL, _HULL[1:]):
        if xb <= p.x <= xa:
            t = (xa - p.x) / max(xa - xb, 1e-9)
            zc, w, h = za + (zb - za) * t, wa + (wb - wa) * t, ha + (hb - ha) * t
            if abs(p.y) < w + 0.03 and abs(p.z - zc) < 0.8 * h + 0.02 or abs(p.y) < 0.8 * w:
                return p.z < zc - 0.547 * h
    return False if p.x < -4.05 and abs(p.y) < 0.085 else n.z < -0.3


NUMBERS = {
    "title": "PZL P.24 (our own model)",
    "hull": _HULL, "square": 2.15, "taper": _TAPER,
    "screw": 1.48, "blades": 3, "blade_rows": True, "spinner": _HUB, "engine": "radial", "lip": 2.285, "nose_back": 1.47, "gill_proud": 0.012, "cowl_whole": True, "under_at": _under,
    "hoods": hood_of([(_FOOT[0], _FOOT[2], _FOOT[1], 0.01), (_HEAD[0], 0.505, 0.318, _HEAD[2] - 0.505), (_BACK[0], 0.505, 0.318, _BACK[2] - 0.505)]
                     + [(x, sl, ys, top - sl) for x, sl, ys, sh, top in _HOOD]),
    "canopy": _canopy,
    "opening": (-0.62, -1.32, 45.0), "elbows_in": True,                        # (her cockpit, open under the glass from her instrument panel to behind her seat)
    "frames_paint": "upper",
    # (the small window each side of her turtledeck, behind her hood)
    "skin_windows": [(-1.62, -1.96, 0.70, 0.80)],
    "wing": _WING, "wing_set": _SET,
    # (her long ailerons, which the P.11 family drooped as flaps too; the short fixed piece of trailing edge inside them is
    #  the sculptor's flap)
    "aileron": (0.367, 0.935, 0.80), "flap": (0.225, 0.367, 0.80),
    # (her tailplane on her back, its leading edge swept, its tips round, its root cut away behind for her rudder)
    "tail": [(0.0, -3.36, -4.06, 0.514, 0.10), (0.095, -3.395, -4.13, 0.514, 0.105), (0.170, -3.420, -4.49, 0.514, 0.108),
             (0.257, -3.448, -4.537, 0.514, 0.108), (0.700, -3.580, -4.475, 0.514, 0.098), (1.150, -3.705, -4.413, 0.514, 0.085),
             (1.326, -3.755, -4.389, 0.514, 0.078), (1.440, -3.790, -4.350, 0.514, 0.068), (1.530, -3.840, -4.295, 0.514, 0.055),
             (1.590, -3.905, -4.235, 0.514, 0.038), (1.622, -3.985, -4.165, 0.514, 0.020), (1.631, -4.050, -4.100, 0.514, 0.008)],
    "elevator": (0.115, 0.93, 0.60),
    # (her fin and rudder: the rudder hinged straight up and down at her tail post, its foot curving forward under her to the
    #  post; the fin's leading edge running down into a small fillet on her spine; the round top is the fin's own)
    "fin": [(0, -4.030, -4.135, 0.00, 0.045), (0, -4.030, -4.300, 0.050, 0.060), (0, -4.030, -4.460, 0.100, 0.066), (0, -4.030, -4.585, 0.147, 0.070), (0, -4.030, -4.712, 0.25, 0.074),
            (0, -4.000, -4.783, 0.36, 0.080), (0, -3.700, -4.828, 0.470, 0.095), (0, -3.300, -4.826, 0.575, 0.105), (0, -3.335, -4.822, 0.640, 0.105),
            (0, -3.400, -4.800, 0.742, 0.104), (0, -3.480, -4.700, 1.00, 0.098), (0, -3.540, -4.625, 1.20, 0.090), (0, -3.602, -4.548, 1.40, 0.080),
            (0, -3.645, -4.460, 1.52, 0.070), (0, -3.710, -4.365, 1.605, 0.058), (0, -3.790, -4.275, 1.672, 0.045), (0, -3.900, -4.180, 1.728, 0.030),
            (0, -3.990, -4.100, 1.755, 0.012)],
    "rudder": (0.0, 0.875, 0.48),
    "rudder_line": ([(0.0, -4.115), (1.755, -4.115)], ((0.0, -4.115), (1.755, -4.115))),
    # (dark khaki olive over pale blue, matt; the frames of her glass and her cowling in it too)
    "patch": 0.0, "colours": {"upper": "4A4B34", "upper2": "4A4B34", "under": "93A4AC", "nose": "4A4B34", "boss": "3A3B36"},
    "nation_paint": True,
    "grain": {"hull": 0.175, "wing": 0.25, "tail": 0.19, "fin": 0.17}, "plain_extras": (8, 0.5, 6),
    "lines": (0.6, 0.45),
    # (the fourteen heads of her 14N, two rows of seven, in the open mouth of her cowl)
    "heads": (7, 2, 0.385, 0.082, 0.045), "mouth": 0.485,
    # (her exhaust each side, low on her behind the cowl)
    "exhaust": (1.285, -63.0, 0.30, 0.045, 0.045),
    # (the machine gun in each wing, outside her airscrew's disc; her cannons are in finish())
    "guns": [(2.62, 0.10, 0.10, 0.016)], "pitot": 0.80,
    "hull_lines": [0.82, -0.16, -1.52, -2.42, -3.40],
    "scoops": [
        # (her oil cooler's bath under her belly, behind the cowl)
        ([(1.16, -0.58, 0.10, 0.04), (1.12, -0.615, 0.15, 0.085), (0.98, -0.625, 0.165, 0.10), (0.70, -0.61, 0.155, 0.085), (0.42, -0.585, 0.12, 0.05),
          (0.24, -0.57, 0.05, 0.02)], 0.0, 2.6)],
    "extras": [
        # (the engine's nose case in the open mouth of her cowl, back inside her heads)
        ("rod", ((1.98, 0.0, 0.0), (2.262, 0.0, 0.0), 0.27, 0.205, "engine", "fine")),
        ("rod", ((2.262, 0.0, 0.0), (2.350, 0.0, 0.0), 0.125, 0.10, "boss", "fine")),
        # (the backplate of her airscrew's hub, dark as the hub is)
        ("rod", ((2.344, 0.0, 0.0), (2.414, 0.0, 0.0), 0.158, 0.158, "boss", "fine"))],
    # (her owner's marking on each side behind her cockpit and on each wing, top and bottom, as the plain machines wear it)
    "side_marks": [(-2.25, 0.27, "*")], "wing_marks": [(3.95, 0.33, 0.48, "*", "*", True, True)], "code": (-2.95, 0.22),
}

SEATS = [(0, -1.02, 0.0, 0.0)]                              # (her pilot, under the middle of her hood)
SEAT_DROP = 0.02
TAIL_CUT = -2.75                                            # (where her tail comes away: behind her marking)

_STRUT_OUT = 1.95                                           # (where on her wing her struts stand: at its thickest)
_WHEEL = (0.940, 1.213, -1.413, 0.350, 0.170)               # (x, how far out, height of its middle, its radius, its breadth)


def finish(m, fine):
    """Her struts, legs, spats, cannons and skid (m: y to port)."""
    import planes
    G = planes.game()
    s = NUMBERS
    coat = G["coat_of"](s)
    hull = __import__("fitout").hull_body(G["Body"], s, fine)
    W = G["Wing"](s["wing"])

    def under_wing(y, x):
        lead, trail = W.lead(y), W.trail(y)
        return W.at(y, (lead - x) / (lead - trail), False).z

    def side(x, z, sink=0.03):
        """A place on her side at this height, a little inside her skin."""
        return Vector((x, hull.side_at(x, z) - sink, z))
    wx, wy, wz, wr, wide = _WHEEL
    for hand, nm in ((1.0, "port"), (-1.0, "starboard")):
        wing = f"wing.{nm}"
        both = lambda v: outside.both(v, hand)
        # the pair of struts from her lower longeron up to her wing, the rear one a little slimmer; a fairing at each foot and head
        for x, chord, thick in ((0.915, 0.118, 0.042), (0.200, 0.112, 0.038)):
            foot = side(x, -0.36)
            head = Vector((x, _STRUT_OUT, under_wing(_STRUT_OUT, x) + 0.012))
            outside.strut(m, wing, both(foot), both(head), chord, thick, "upper", flare=(0.55, 1.1), flare_long=0.17)
        # her cannon in its fairing under the wing between the struts' heads: the fairing, the barrel out of its nose, the bore
        zf = under_wing(_STRUT_OUT, 0.9)
        rows = [(1.34, zf - 0.010, 0.022, 0.022), (1.33, zf - 0.010, 0.036, 0.036), (1.25, zf - 0.008, 0.062, 0.060), (1.10, zf - 0.004, 0.084, 0.080),
                (0.80, zf + 0.002, 0.098, 0.094), (0.40, zf + 0.004, 0.096, 0.090), (0.05, zf + 0.002, 0.078, 0.070), (-0.20, zf + 0.004, 0.045, 0.040), (-0.38, zf + 0.010, 0.010, 0.008)]
        n = 16 if fine else 8
        rows = rows if fine else rows[::2]
        body = G["Body"](rows, 2.1)
        rings = [[both((x, body.at(x, 2.0 * math.pi * k / n).y + _STRUT_OUT, body.at(x, 2.0 * math.pi * k / n).z)) for k in range(n)] for x in body.xs(0.13 if fine else 0.6)]
        outside.coated(m, wing, rings, coat, (True, True))
        m.use(wing)
        barrel, muzzle = both((1.30, _STRUT_OUT, zf - 0.010)), both((1.80, _STRUT_OUT, zf - 0.010))
        m.rod(barrel, muzzle, 0.021, "gunmetal", 0.018, sides=12 if fine else 6)
        if fine:
            m.rod(muzzle - Vector((0.055, 0, 0)), muzzle + Vector((0.004, 0, 0)), 0.026, "gunmetal", sides=12)
            m.disc(muzzle + Vector((0.006, 0, 0)), (1, 0, 0), 0.012, "engine", 10)
        m.socket(f"gun.{3 if hand > 0.0 else 4}", muzzle + Vector((0.01, 0, 0)), (1, 0, 0), part=wing, note="a cannon's muzzle under her wing")
        # her fixed legs, a V each side from her lower longeron to the wheel, and the slim brace from under her belly
        hub = Vector((wx, wy - 0.135, wz + 0.07))
        outside.strut(m, "plane", both(side(0.930, -0.40)), both(hub), 0.150, 0.056, "upper", flare=(0.45, 0.15), flare_long=0.16)
        outside.strut(m, "plane", both(side(0.230, -0.41)), both(hub + Vector((-0.14, 0.0, 0.05))), 0.115, 0.042, "upper", flare=(0.45, 0.0), flare_long=0.15)
        outside.strut(m, "plane", both((0.930, 0.10, hull.at(0.93, -math.pi / 2.0).z + 0.03)), both(hub + Vector((0.0, 0.01, -0.06))), 0.060, 0.026, "upper")
        # her wheel, and the teardrop spat over it
        outside.wheel(m, "plane", both((wx, wy, wz)), wr, wide)
        t, b = wz + wr + 0.045, wz - 0.13
        rows = [(wx + 0.475, wz + 0.02, wz - 0.06, 0.012), (wx + 0.465, wz + 0.075, wz - 0.095, 0.040), (wx + 0.435, wz + 0.14, wz - 0.115, 0.066), (wx + 0.37, wz + 0.225, b, 0.093),
                (wx + 0.27, wz + 0.310, b, 0.112), (wx + 0.13, wz + 0.378, b, 0.124), (wx - 0.02, t, b, 0.128), (wx - 0.18, wz + 0.375, b, 0.126),
                (wx - 0.36, wz + 0.300, b + 0.006, 0.114), (wx - 0.54, wz + 0.210, b + 0.024, 0.092), (wx - 0.72, wz + 0.120, b + 0.052, 0.062),
                (wx - 0.86, wz + 0.050, b + 0.080, 0.032), (wx - 0.93, wz + 0.010, b + 0.104, 0.008)]
        outside.spat(m, "plane", rows, wy * hand, coat, open_at=(wx + 0.325, wx - 0.325, 0.094))
        # the brace under her tailplane
        T = G["Wing"](s["tail"])
        outside.strut(m, "tail", both((-4.060, 0.030, 0.150)), both((-3.980, 1.087, T.at(1.087, 0.45, False).z + 0.006)), 0.060, 0.024, "upper", flare=(0.0, 0.5), flare_long=0.07)
    # her tail skid: its leg raked back out of a fairing under her tail to a steel shoe
    m.use("tail")
    keel = hull.at(-3.72, -math.pi / 2.0).z
    outside.strut(m, "tail", (-3.66, 0.0, keel + 0.07), (-3.90, 0.0, -0.215), 0.085, 0.045, "upper", flare=(0.9, 0.0), flare_long=0.16)
    outside.strut(m, "tail", (-4.01, 0.0, 0.055), (-3.955, 0.0, -0.225), 0.050, 0.028, "leg")
    m.use("tail")
    shoe = [(-3.85, -0.232, 0.012, 0.012), (-3.88, -0.238, 0.030, 0.022), (-3.94, -0.245, 0.036, 0.030), (-4.02, -0.238, 0.034, 0.024), (-4.075, -0.222, 0.012, 0.010)]
    n = 12 if fine else 6
    m.skin([[Vector((x, math.cos(2 * math.pi * k / n) * w, z + math.sin(2 * math.pi * k / n) * h)) for k in range(n)] for x, z, w, h in shoe], "steel", (True, True))
