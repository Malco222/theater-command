"""The Curtiss Hawk 75 (the P-36 at home), sold to France, China, Finland's friends, Norway, the Netherlands and half a
dozen more by 1940, and the machine the P-40 was made from by giving her another engine (the game drew her as an invented
stand-in until now).

Her lines behind the engine are measured from a public three-view drawing of the P-40E at a known scale: measured, not
traced, and nothing of the drawing is used but its measures. The numbers are in the game's form (game/plane_numbers.py:
stations of the fuselage as (x, z of its middle, half its width, half its height), sections of a flying surface as
(how far out, leading edge, trailing edge, height, thickness)), x ahead, z up, in metres, with the airscrew's axis at
z = 0; her glazing is the fighters' `canopy` (fighters.py).

What planes.py reads from here: NAME and NUMBERS (her numbers, as EXTRA_PLANES[NAME]); SEATS (her pilot under her glass:
fitout.SEATS[NAME]) and SEAT_DROP; coat() (one olive over one grey: NUMBERS["graded"]); TAIL_CUT (where her tail comes
away); finish() (her wing's fillets, the wheels lying flat in her wing). planes.land takes all of these in.
"""
import math

import fitout
import radials
from fighters import SKIRT, hood_of

NAME = "Hawk75"


# ---- the Hawk 75A of 1938 to 1940 ---------------------------------------------------------------------------------------
# From the firewall aft she is the P-40: Curtiss changed the engine and kept the wing, the fuselage, the cockpit's glass
# and the tail. Those are measured from "Curtiss P-40E 3-view.svg" by MLWatts (Wikimedia Commons, CC0), its 3840 px
# picture: her side view along her at 203.5 pixels to the metre, her plan across her at 199.7, from the real span of
# 11.37 m (the plan is drawn a degree askew: both sides are read and halved). Her rudder ends at x = -5.34, and her nose
# is where the real length of 8.69 m puts it, x = 3.35. The radial's thrust line lies 0.22 m below the drawing's: at the
# middle of her fuselage's depth, as photographs of the P-36 have it.
#
# Ahead of the firewall there is no free drawing: the known measures of the Twin Wasp (1.22 m across, two rows of seven)
# in its NACA cowling 1.31 m across, and photographs for the rest: a small blunt spinner on the Curtiss electric
# airscrew's hub; the open mouth with the heads in it; the cowling wider than the fuselage behind it, so that her sides
# step in at the cowl's flaps; two guns in the top of the cowling, each in a long low blister with its muzzle at the lip;
# the carburettor's scoop between them; a small oil cooler's scoop under the lip; one exhaust each side, low, at the
# cowl's after edge.
#
# Behind it: the deep fuselage; the windscreen with its flat front pane; the framed sliding hood; three windows let into
# each side of her spine behind it; the low wing with its big root fillets, the pods in its leading edge that her
# undercarriage's legs turn and fold back into, and the wheels lying flat in its underside with no doors; the tall round
# rudder.
_HULL = [(3.350, 0.0, 0.015, 0.015), (3.336, 0.0, 0.052, 0.052), (3.300, 0.0, 0.090, 0.090), (3.220, 0.0, 0.130, 0.130), (3.120, 0.0, 0.158, 0.158),
         (3.010, 0.0, 0.173, 0.173), (2.930, 0.0, 0.177, 0.177),
         (2.926, 0.0, 0.105, 0.105), (2.800, 0.0, 0.105, 0.105),
         (2.798, 0.0, 0.440, 0.440), (2.794, 0.0, 0.472, 0.472), (2.776, 0.0, 0.503, 0.503), (2.730, 0.0, 0.543, 0.543), (2.650, 0.0, 0.584, 0.584),
         (2.520, 0.0, 0.622, 0.622), (2.360, 0.0, 0.645, 0.645), (2.160, 0.0, 0.656, 0.656), (1.960, 0.0, 0.656, 0.656), 
         (1.640, 0.0, 0.642, 0.642), (1.628, 0.0, 0.590, 0.626), (1.500, 0.004, 0.555, 0.652), (1.350, 0.007, 0.522, 0.671), 
         (1.000, 0.006, 0.485, 0.706), (0.600, -0.001, 0.4735, 0.717), (0.200, 0.001, 0.466, 0.714),
         (-0.200, 0.010, 0.4575, 0.705), (-0.560, 0.022, 0.4465, 0.693),
         (-0.610, 0.194, 0.444, 0.856), (-0.800, 0.197, 0.4375, 0.840), (-1.000, 0.203, 0.428, 0.819), (-1.400, 0.219, 0.406, 0.766),
         (-1.600, 0.233, 0.3955, 0.733), (-1.800, 0.242, 0.383, 0.706), (-2.000, 0.2505, 0.3645, 0.6795), (-2.600, 0.2595, 0.3115, 0.6115),
         (-3.200, 0.2575, 0.248, 0.5585), (-3.800, 0.258, 0.168, 0.500), (-4.100, 0.250, 0.132, 0.462),
         (-4.400, 0.236, 0.092, 0.420), (-4.600, 0.224, 0.055, 0.390), (-4.625, 0.220, 0.02, 0.36)]
_SPINNER = 7
# (round at her cowling; behind it she draws in toward her spine, a little at her cockpit, where her sides stand upright
#  to the hood's rails, and more along her turtledeck, whose sides lean in to a narrow back as the hood's do)
_TAPER = (0.68, 0.05, [(3.35, 0.0), (1.63, 0.0), (1.20, 0.10), (0.60, 0.05), (-0.56, 0.05), (-0.61, 1.0), (-2.6, 1.0), (-4.6, 0.6)])
_SQUARES = [(3.35, 2.0), (1.63, 2.0), (1.10, 2.6), (0.60, 3.1), (-0.56, 3.1), (-0.90, 2.5), (-2.5, 2.25)]

# Her windscreen: the flat front pane's foot on her deck, its head, the feet of its side panes, its rear frame; her
# sliding hood at its front bow, its middle frame and its rear bow, and the glass tucked down behind it into her
# turtledeck (x, the height of its sill, how far out it is there, the rail along its side (out, up), its shoulder (out, up),
# its top).
_FOOT, _HEAD = (0.965, 0.135), (0.290, 0.165, 1.040)
_SILLS = [(0.965, 0.135, 0.705), (0.800, 0.275, 0.640), (0.680, 0.323, 0.600), (0.560, 0.365, 0.555), (0.420, 0.398, 0.520), (0.290, 0.425, 0.500), (0.240, 0.432, 0.495)]
_BACK = (0.240, (0.212, 1.012), 1.080)
_HOOD = [(0.215, 0.490, 0.438, (0.252, 0.905), (0.212, 1.012), 1.083), (-0.190, 0.490, 0.436, (0.252, 0.900), (0.212, 1.004), 1.072),
         (-0.560, 0.490, 0.430, (0.248, 0.890), (0.208, 0.992), 1.060)]
_TUCK = (-0.640, 0.485, 0.385, (0.215, 0.865), (0.17, 0.955), 1.01)


def _hood_section(hull, x, sill, ys, rail, shoulder, top):
    """Half a section of her sliding hood: its metal foot from her side up to the sill, a flat side pane leaning in to the
    rail along it, a narrow pane above that to the shoulder, and its roof."""
    yb = ys + 0.004
    zb = min(sill - 0.07, radials.top_of(hull, x, yb) - 0.006)
    pts = [(yb - 0.03, zb - 0.06), (yb, zb), (ys, sill), rail, shoulder]
    y1, z1 = shoulder
    for k in range(1, 4):
        a = math.radians(30.0 * k)
        pts.append((0.0 if k == 3 else y1 * math.cos(a), z1 + (top - z1) * math.sin(a)))
    return pts


def _canopy(hull):
    sills = [(x, y, max(z, radials.top_of(hull, x, y) + 0.018)) for x, y, z in _SILLS]       # (the glass's foot clear of her deck)
    screen = radials.screen(hull, _FOOT, _HEAD, sills, _BACK, bar=0.02)
    slide = {"sections": [(r[0], _hood_section(hull, *r)) for r in _HOOD + [_TUCK]], "skirt": SKIRT, "hoops": [0, 1, 2], "rails": [SKIRT, 3], "bar": 0.019,
             "bare": (len(_HOOD),)}
    return [screen, slide]


def _wing():
    """Her wing's sections, from (how far out, leading edge, trailing edge, the height of its underside, how thick it is) as
    the drawing's plan and head-on view have them: both edges straight, the leading one hardly swept and the trailing one
    drawn forward, broad round tips; six degrees of dihedral on its underside."""
    read = [(0.0, 1.505, -1.20, -0.49, 0.405), (0.50, 1.505, -1.22, -0.478, 0.400), (0.76, 1.505, -1.17, -0.432, 0.345), (0.90, 1.499, -1.087, -0.410, 0.325), (1.50, 1.4785, -0.927, -0.348, 0.308),
            (2.50, 1.4585, -0.667, -0.223, 0.260), (3.50, 1.4365, -0.407, -0.100, 0.220), (4.50, 1.4145, -0.148, 0.025, 0.172), (4.90, 1.4045, -0.028, 0.074, 0.154),
            (5.20, 1.398, 0.117, 0.113, 0.138), (5.40, 1.370, 0.279, 0.152, 0.112), (5.50, 1.321, 0.392, 0.180, 0.092), (5.60, 1.223, 0.540, 0.217, 0.060), (5.66, 1.10, 0.680, 0.247, 0.030),
            (5.685, 0.93, 0.83, 0.262, 0.008)]
    return [(y, a, b, round(low + 0.36 * t / 0.86, 4), round(t / 0.86, 4)) for y, a, b, low, t in read]


# The fillets at her wing's root (radials.fillet): broad over the wing, and run out behind it along her lower side.
_FILLET = [(1.46, 0.560, None, -0.09, None), (1.35, 0.620, None, 0.00, None), (1.10, 0.690, None, 0.055, None), (0.80, 0.720, None, 0.070, None), (0.40, 0.735, None, 0.055, None), (0.00, 0.740, None, 0.020, None),
           (-0.40, 0.740, None, -0.03, None), (-0.75, 0.740, None, -0.075, None), (-1.05, 0.740, None, -0.10, -0.50), (-1.17, 0.735, -0.300, -0.105, -0.495), (-1.26, 0.695, -0.300, -0.105, -0.485), (-1.41, 0.600, -0.290, -0.10, -0.465),
           (-1.60, 0.505, -0.262, -0.09, -0.42), (-1.80, 0.425, -0.210, -0.06, -0.34), (-1.95, 0.372, -0.150, -0.03, -0.25), (-2.06, 0.342, -0.095, 0.00, -0.16)]

# The pod in each wing's leading edge that the leg turns in, and the fairing over the leg behind it.
_POD = [(1.640, -0.352, 0.02, 0.03), (1.625, -0.352, 0.062, 0.085), (1.570, -0.356, 0.100, 0.130), (1.470, -0.364, 0.122, 0.158), (1.300, -0.374, 0.127, 0.166), (1.000, -0.384, 0.126, 0.158),
        (0.760, -0.386, 0.115, 0.138), (0.560, -0.378, 0.092, 0.104), (0.400, -0.366, 0.060, 0.066), (0.300, -0.355, 0.02, 0.03)]


# The three windows let into each side of her spine behind the hood, the last rounded off behind (radials.panes).
_WINDOWS = [(-0.665, -0.895, 0.555, 0.885, 0.02, 0.02), (-0.955, -1.265, 0.560, 0.868, 0.02, 0.02), (-1.325, -1.640, 0.575, 0.845, 0.02, 0.13)]


def _blister():
    """The long low blister over each gun in the top of her cowling, its muzzle at the front."""
    return [(2.575, 0.584, 0.004, 0.004), (2.560, 0.586, 0.032, 0.030), (2.450, 0.585, 0.044, 0.050), (2.250, 0.600, 0.052, 0.056), (2.000, 0.604, 0.052, 0.054), (1.800, 0.600, 0.044, 0.044),
            (1.660, 0.590, 0.02, 0.02)]


OLIVE, GREY = "494C35", "7C8184"                            # (olive drab, dark, over neutral grey)

NUMBERS = {
    "title": "Hawk 75 (our own model)", "year": 1938,
    "hull": _HULL, "square": 2.0, "taper": _TAPER, "taper_squares": _SQUARES,
    "screw": 1.52, "blades": 3, "spinner": _SPINNER, "engine": "radial", "lip": 2.800, "nose_back": 1.76, "gill_proud": 0.012,
    "heads": (7, 2, 0.35, 0.078, 0.06), "mouth": 0.45,
    "hoods": hood_of([(_FOOT[0], 0.70, _FOOT[1], 0.01), (_HEAD[0], 0.50, 0.425, 0.55), (_BACK[0], 0.495, 0.432, 0.585)] + [(r[0], r[1], r[2], r[5] - r[1]) for r in _HOOD]),
    "canopy": _canopy,
    "opening": (0.34, -0.52, 56.0),                         # (her cockpit, open under the glass from her instrument panel to behind his seat)
    "frames_paint": "upper",
    "wing": _wing(), "wing_cut": 0.755,
    "aileron": (0.54, 0.935, 0.74), "flap": (0.14, 0.54, 0.76),
    "tail": [(0.0, -3.60, -4.63, 0.53, 0.115), (0.12, -3.615, -4.690, 0.53, 0.114), (0.32, -3.664, -5.045, 0.53, 0.110), (0.42, -3.690, -5.190, 0.53, 0.107), (0.50, -3.7135, -5.2195, 0.53, 0.104),
             (0.60, -3.748, -5.2295, 0.53, 0.101), (1.00, -3.8855, -5.1385, 0.53, 0.088), (1.40, -4.020, -5.033, 0.53, 0.070), (1.60, -4.109, -4.964, 0.53, 0.056), (1.75, -4.215, -4.862, 0.53, 0.040),
             (1.86, -4.34, -4.74, 0.53, 0.022), (1.925, -4.50, -4.58, 0.53, 0.006)],
    "elevator": (0.065, 0.94, 0.54),
    # (her fin and rudder from the foot of her rudder up: her rudder runs down to her keel behind her tail cone; her fin's
    #  leading edge runs up from her spine, its top and her rudder's one round curve)
    "fin": [(0, -4.55, -4.86, -0.165, 0.03), (0, -4.50, -4.965, -0.10, 0.07), (0, -4.42, -5.17, 0.05, 0.11), (0, -4.30, -5.27, 0.20, 0.125), (0, -4.05, -5.320, 0.40, 0.13),
            (0, -3.72, -5.330, 0.60, 0.13), (0, -3.655, -5.325, 0.70, 0.128), (0, -3.821, -5.291, 0.90, 0.115), (0, -3.976, -5.227, 1.10, 0.100), (0, -4.134, -5.138, 1.30, 0.083), (0, -4.212, -5.082, 1.40, 0.073),
            (0, -4.296, -5.003, 1.50, 0.060), (0, -4.380, -4.905, 1.60, 0.044), (0, -4.470, -4.805, 1.665, 0.025), (0, -4.60, -4.66, 1.706, 0.006)],
    "rudder": (0.0, 1.0, 0.54), "rudder_line": ([(-0.165, -4.640), (0.50, -4.632), (0.60, -4.568), (1.706, -4.568)], ((-0.165, -4.632), (1.706, -4.568))),
    "patch": 0.0, "colours": {"upper": OLIVE, "upper2": OLIVE, "under": GREY, "nose": OLIVE, "boss": "5A5C5A"},
    "grain": {"wing": 0.30, "tail": 0.20, "fin": 0.17, "hull": 0.17},
    "lines": (0.6, 0.45), "under_from": -0.36,
    "hull_lines": [2.52, 1.20, -0.98, -1.75, -2.60, -3.45, -4.10],
    # (her one exhaust each side, low at the after edge of her cowling)
    "exhaust": (1.66, -34.0, 0.30, 0.022, 0.058),
    "guns": [(2.72, 0.05, 0.07, 0.018)], "nose_guns": (19.2, 0.008, 2.75, 2.50),
    "crew_of": "*", "nation_paint": True, "lamps": (0.95, 5.685),
    "scoops": [
        # (the carburettor's scoop on the top of her cowling, and the oil cooler's under it)
        ([(2.500, 0.630, 0.075, 0.045), (2.440, 0.640, 0.092, 0.058), (2.250, 0.650, 0.095, 0.060), (2.000, 0.645, 0.080, 0.052), (1.820, 0.635, 0.03, 0.025)], 0.0, 2.6),
        ([(2.620, -0.600, 0.110, 0.055), (2.560, -0.618, 0.135, 0.075), (2.400, -0.640, 0.140, 0.082), (2.150, -0.645, 0.125, 0.072), (1.900, -0.635, 0.05, 0.03)], 0.0, 2.4)],
    "extras": [
        ("body", (_POD, 1.04, 2.0, "coat")),
        ("body", (_blister(), 0.205, 2.0, "coat", "fine")),
        # (the engine's nose case in the mouth, inside its heads; and her pitot, a straight boom ahead of her port wing's tip)
        ("rod", ((2.60, 0.0, 0.0), (2.83, 0.0, 0.0), 0.225, 0.16, "engine", "fine")),
        ("rod", ((1.36, -5.22, 0.176), (1.86, -5.22, 0.176), 0.014, 0.011, "frame", "fine", "one"))],
    "plain_extras": (12, 0.35, 8),
    "side_marks": [(-2.30, 0.30, "*")], "wing_marks": [(4.05, 0.62, 0.46, "*", "*", True, True)], "code": (-1.25, 0.27),
}
# (two rifle-calibre guns in each wing, outside the airscrew's disc)
NUMBERS["guns"] = [(2.42, 0.05, 0.05, 0.016), (2.66, 0.05, 0.05, 0.016)]

SEATS = [(0, -0.07, 0.0, 0.0)]                              # (her pilot, under the middle of his hood)
SEAT_DROP = 0.045
TAIL_CUT = -1.75                                            # (where her tail comes away: behind her last window, before her mark)


def coat():
    """Olive above and grey below, with no second colour."""
    return lambda p: -1.0


def finish(m, fine=True):
    """What the sculptor does not lay: her wing's fillets, and her wheels lying flat in its underside."""
    import planes
    s = NUMBERS
    G = planes.game()
    hull = fitout.hull_body(G["Body"], s, fine)
    radials.fillet(m, hull, G, s["wing"], _FILLET)
    f = type("Cut", (), {"y_cut": abs(m.parts[m.part_at["wing.port"]].pivot[1]) - 1.0e-6, "x_cut": m.parts[m.part_at["tail"]].pivot[0]})()
    radials.panes(m, f, hull, _WINDOWS, "upper")
    radials.flat_wheel(m, f, G, s, 0.14, 1.06, 0.35)


def install():
    import planes
    planes.land(__import__(__name__))
