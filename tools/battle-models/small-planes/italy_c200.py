"""The Macchi C.200 Saetta, Italy's first fighter all of metal, in service from 1939 (the game drew her as an invented
stand-in until now). The C.202 is this machine with another engine in front.

Her lines are measured from a public three-view drawing of her at a known scale: measured, not traced, and nothing of the
drawing is used but its measures. The numbers are in the game's form (game/plane_numbers.py: stations of the fuselage as
(x, z of its middle, half its width, half its height), sections of a flying surface as (how far out, leading edge,
trailing edge, height, thickness)), x ahead, z up, in metres, with the airscrew's axis at z = 0.

What planes.py reads from here: NAME and NUMBERS (her numbers, as EXTRA_PLANES[NAME]); SEATS (her pilot, in the open
behind his windscreen: fitout.SEATS[NAME]) and SEAT_DROP; coat() (sand with a close mottle of green:
NUMBERS["graded"]); TAIL_CUT (where her tail comes away); finish() (the bulges over her engine's rocker boxes, her
wing's fillets, the hump behind her pilot, the panels each side of him, the louvres behind her cowling). planes.land
takes all of these in.
"""
import math

from mathutils import Vector, noise

import fitout
import radials
from fighters import hood_of
from fitout import port

NAME = "C200"


# ---- the C.200 as most of them were built, with an open cockpit -----------------------------------------------------------
# Measured from "Macchi MC.200 3-view" (Wikimedia Commons, public domain; drawing 17), its 3840 px picture: 314.5 pixels
# to the metre from her real span of 10.58 m, which gives her a length of 8.17 m (8.25 in the books). Her airscrew's axis
# is the middle of her cowling, at row 552 of the side view and row 2840.5 of the plan; her hub's front is at x = 3.05.
#
# A Fiat A.74, fourteen cylinders in two rows of seven, in a round cowling no wider than the engine: so each cylinder's
# rocker boxes stand out through it in a bulge of their own, two rows' worth, fourteen round her. A bare hub with three
# blades. The guns over her cowling; the oil cooler's box under it. Behind it the body steps in a hand's breadth, rises
# steeply to her cockpit so that her pilot sees over the nose, and runs on in a hump behind his head.
_HULL = [(3.050, 0.0, 0.010, 0.010), (3.047, 0.0, 0.042, 0.042), (3.020, 0.0, 0.046, 0.046), (3.017, 0.0, 0.080, 0.080), (3.005, 0.0, 0.093, 0.093), (2.985, 0.0, 0.096, 0.096), (2.866, 0.0, 0.096, 0.096),
         (2.862, 0.0, 0.070, 0.070), (2.786, 0.0, 0.070, 0.070),
         (2.784, 0.0, 0.437, 0.437), (2.780, 0.0, 0.455, 0.455), (2.766, 0.0, 0.480, 0.480), (2.735, 0.0, 0.505, 0.505), (2.690, 0.0, 0.525, 0.525), (2.620, 0.0, 0.5435, 0.5435),
         (2.535, 0.0, 0.556, 0.556), (2.400, 0.0, 0.560, 0.560), (2.200, 0.0, 0.558, 0.558), (2.064, 0.0, 0.550, 0.550), (1.900, 0.0, 0.541, 0.541), (1.750, 0.0, 0.530, 0.530),
         (1.738, 0.0, 0.527, 0.527), (1.728, -0.006, 0.396, 0.436), (1.600, 0.010, 0.423, 0.476), (1.400, 0.032, 0.457, 0.532), (1.200, 0.052, 0.480, 0.576), (1.000, 0.070, 0.496, 0.611),
         (0.800, 0.085, 0.507, 0.637), (0.600, 0.0985, 0.512, 0.6565), (0.400, 0.1095, 0.514, 0.6675), (0.200, 0.1145, 0.512, 0.6755), (0.000, 0.121, 0.509, 0.682), (-0.400, 0.133, 0.498, 0.660),
         (-0.800, 0.128, 0.482, 0.654), (-1.200, 0.1385, 0.460, 0.6365), (-1.600, 0.150, 0.434, 0.613), (-2.000, 0.163, 0.404, 0.581), (-2.400, 0.167, 0.369, 0.534), (-2.800, 0.1685, 0.331, 0.4785),
         (-3.200, 0.175, 0.286, 0.418), (-3.600, 0.183, 0.238, 0.353), (-4.000, 0.1885, 0.186, 0.2755), (-4.200, 0.193, 0.158, 0.231), (-4.400, 0.1945, 0.128, 0.1855), (-4.600, 0.189, 0.099, 0.140),
         (-4.800, 0.189, 0.064, 0.089), (-5.000, 0.1875, 0.027, 0.0335), (-5.115, 0.187, 0.006, 0.007)]
_SPINNER = 7
# (round at her cowling; behind it an oval with fuller shoulders, as she is drawn from ahead)
_TAPER = (0.68, 0.05, [(3.06, 0.0), (-5.2, 0.0)])
_SQUARES = [(3.06, 2.0), (1.735, 2.0), (1.40, 2.25), (-2.0, 2.25), (-3.6, 2.0)]

# Her windscreen: a flat front pane, a three-cornered pane each side of it, a roof over them as deep as a hand is long;
# then the open cockpit with a low panel each side, glazed, that hinged down for him to climb in.
_FOOT, _HEAD = (0.131, 0.135), (-0.185, 0.128, 1.120)
_SILLS = [(0.131, 0.135, 0.785), (0.040, 0.182, 0.775), (-0.070, 0.240, 0.762), (-0.185, 0.290, 0.748), (-0.244, 0.300, 0.741)]
_BACK = (-0.244, (0.140, 1.095), 1.154)
_REAR = -0.785                                              # (the front of the hump, against which his head rests)


def _canopy(hull):
    sills = [(x, y, max(z, radials.top_of(hull, x, y) + 0.018)) for x, y, z in _SILLS]
    return [radials.screen(hull, _FOOT, _HEAD, sills, _BACK, bar=0.016)]


def _wing():
    """Her wing's sections, from (how far out, leading edge, trailing edge, the height of its underside, how thick it is):
    both edges straight, as far as round tips; at its root the leading edge runs forward and the trailing one back in
    curves that meet her sides."""
    read = [(0.0, 1.700, -1.03, -0.570, 0.330), (0.20, 1.700, -1.01, -0.570, 0.330), (0.30, 1.698, -0.965, -0.569, 0.330), (0.36, 1.695, -0.918, -0.568, 0.330), (0.42, 1.680, -0.872, -0.565, 0.330), (0.47, 1.645, -0.800, -0.560, 0.330), (0.52, 1.590, -0.712, -0.554, 0.330), (0.56, 1.555, -0.645, -0.550, 0.330),
            (0.60, 1.525, -0.594, -0.546, 0.329), (0.66, 1.488, -0.545, -0.541, 0.327), (0.72, 1.460, -0.505, -0.537, 0.325), (0.80, 1.433, -0.471, -0.531, 0.321), (0.88, 1.422, -0.457, -0.526, 0.316),
            (1.50, 1.397, -0.381, -0.469, 0.284), (2.50, 1.355, -0.259, -0.377, 0.233), (3.50, 1.314, -0.138, -0.286, 0.184),
            (4.40, 1.277, -0.029, -0.204, 0.142), (4.70, 1.264, 0.009, -0.177, 0.127), (4.80, 1.249, 0.022, -0.167, 0.121), (4.90, 1.220, 0.053, -0.158, 0.114), (5.00, 1.170, 0.104, -0.148, 0.106), (5.10, 1.090, 0.183, -0.132, 0.085),
            (5.18, 0.998, 0.275, -0.115, 0.058), (5.24, 0.888, 0.383, -0.098, 0.031), (5.28, 0.757, 0.516, -0.087, 0.012), (5.29, 0.66, 0.61, -0.084, 0.005)]
    return [(y, a, b, round(low + 0.36 * t / 0.86, 4), round(t / 0.86, 4)) for y, a, b, low, t in read]


# The fillets at her wing's root (radials.fillet), up her sides and out over the wing, deepest at mid chord.
_FILLET = [(x, y, None, up, None) for x, y, up in radials.rows_between(
    [(1.52, 0.530, -0.36), (1.42, 0.660, -0.26), (1.20, 0.790, -0.14), (0.90, 0.850, -0.075), (0.50, 0.865, -0.060), (0.10, 0.860, -0.090), (-0.20, 0.850, -0.150), (-0.38, 0.825, -0.205),
     (-0.47, 0.760, -0.240), (-0.53, 0.665, -0.270), (-0.60, 0.580, -0.300), (-0.70, 0.517, -0.340), (-0.80, 0.460, -0.375), (-0.87, 0.412, -0.395)], 0.105)]

# The hump behind his head: (x, half its breadth where it leaves her back, the height of that, half its breadth where its
# sides turn over into its round top and the height of that, its top).
_HUMP = [(-0.785, 0.315, 0.660, 0.150, 1.020, 1.111), (-0.900, 0.306, 0.662, 0.148, 1.012, 1.104), (-1.050, 0.287, 0.668, 0.142, 0.992, 1.090), (-1.200, 0.263, 0.676, 0.133, 0.965, 1.067), (-1.350, 0.236, 0.686, 0.121, 0.932, 1.035),
         (-1.500, 0.202, 0.694, 0.106, 0.892, 0.995), (-1.650, 0.164, 0.702, 0.087, 0.845, 0.947), (-1.800, 0.118, 0.708, 0.064, 0.795, 0.887), (-1.930, 0.072, 0.712, 0.040, 0.755, 0.824), (-2.060, 0.022, 0.722, 0.012, 0.735, 0.756)]

SAND, GREEN, GREY = "C2A878", "4E5232", "A9ACA8"            # (the desert's hazel sand, dark olive green over it, pale grey under her)

NUMBERS = {
    "title": "C.200 Saetta (our own model)", "year": 1939,
    "hull": _HULL, "square": 2.0, "taper": _TAPER, "taper_squares": _SQUARES,
    "screw": 1.515, "blades": 3, "spinner": _SPINNER, "engine": "radial", "lip": 2.786, "nose_back": 1.90, "gill_proud": 0.010,
    "heads": (7, 2, 0.325, 0.078, 0.06), "mouth": 0.445,
    "hoods": hood_of([(_FOOT[0], 0.78, _FOOT[1], 0.01), (_HEAD[0], 0.745, 0.29, 0.385), (_BACK[0], 0.740, 0.300, 0.40), (-0.50, 0.72, 0.300, 0.415), (-0.78, 0.70, 0.300, 0.40)]),
    "canopy": _canopy,
    "opening": (-0.21, -0.745, 63.0),                       # (her cockpit, open from her instrument panel to the hump)
    "frames_paint": "upper",
    "wing": _wing(), "wing_cut": 0.885,
    "aileron": (0.565, 0.905, 0.77), "flap": (0.17, 0.56, 0.78),
    "tail": [(0.0, -3.26, -4.10, 0.195, 0.112), (0.10, -3.265, -4.18, 0.195, 0.112), (0.20, -3.276, -4.279, 0.195, 0.110), (0.30, -3.287, -4.376, 0.195, 0.108), (0.40, -3.298, -4.374, 0.195, 0.106),
             (0.80, -3.368, -4.323, 0.195, 0.094), (1.00, -3.428, -4.275, 0.195, 0.086), (1.20, -3.514, -4.204, 0.195, 0.075), (1.30, -3.574, -4.153, 0.195, 0.066), (1.40, -3.655, -4.085, 0.195, 0.052),
             (1.45, -3.713, -4.034, 0.195, 0.040), (1.49, -3.780, -3.970, 0.195, 0.022), (1.508, -3.85, -3.90, 0.195, 0.006)],
    "elevator": (0.13, 0.95, 0.60),
    "fin": [(0, -3.60, -4.66, 0.30, 0.10), (0, -3.42, -4.668, 0.54, 0.105), (0, -3.22, -4.665, 0.585, 0.105), (0, -3.34, -4.661, 0.62, 0.105), (0, -3.44, -4.658, 0.66, 0.104), (0, -3.475, -4.656, 0.70, 0.103),
            (0, -3.584, -4.634, 0.90, 0.097), (0, -3.689, -4.599, 1.10, 0.088), (0, -3.815, -4.541, 1.30, 0.074), (0, -3.885, -4.498, 1.40, 0.064), (0, -3.975, -4.438, 1.50, 0.048), (0, -4.047, -4.389, 1.55, 0.036),
            (0, -4.130, -4.325, 1.59, 0.020), (0, -4.21, -4.26, 1.61, 0.006)],
    "rudder": (0.0, 1.0, 0.54), "rudder_line": ([(0.30, -4.188), (1.61, -4.188)], ((0.30, -4.188), (1.61, -4.188))),
    "patch": 1.0, "colours": {"upper": SAND, "upper2": GREEN, "under": GREY, "nose": SAND, "boss": "6C6D6A"},
    "grain": {"wing": 0.20, "tail": 0.16, "fin": 0.15, "hull": 0.15},
    "lines": (0.6, 0.45), "under_from": -0.42,
    "hull_lines": [2.535, 2.064, 1.053, -0.785, -2.25, -3.20, -4.188],
    # (one short pipe each side, low behind her cowling)
    "exhaust": (1.70, -46.0, 0.30, 0.020, 0.052),
    "guns": [], "nose_guns": (22.5, 0.016, 1.60, 1.28),
    "crew_of": "ITA", "nation_paint": True, "armour": False, "lamps": (1.17, 5.02),
    "tailwheel": (-4.398, -0.203), "tailwheel_leg": (-4.26, -0.02),
    "extras": [
        # (the box of the oil cooler under her cowling, its mouth ahead, and the elbow of the engine's intake behind it)
        ("rod", ((1.25, -4.17, -0.175), (1.75, -4.17, -0.180), 0.013, 0.010, "frame", "fine", "one")),
        ("rod", ((2.60, 0.0, 0.0), (2.84, 0.0, 0.0), 0.215, 0.13, "engine", "fine"))],
    "scoops": [([(2.515, -0.585, 0.088, 0.110), (2.400, -0.590, 0.092, 0.116), (2.100, -0.588, 0.092, 0.118), (1.850, -0.590, 0.092, 0.122), (1.720, -0.560, 0.080, 0.105), (1.640, -0.50, 0.03, 0.03)], 0.0, 4.0)],
    "plain_extras": (12, 0.35, 8),
    "side_marks": [(-2.62, 0.29, "*")], "wing_marks": [(3.95, 0.52, 0.46, "*", "*", True, True)], "code": (-1.55, 0.27),
}

SEATS = [(0, -0.565, 0.0, 0.0)]                             # (her pilot, his head against the pad on the hump behind him)
SEAT_DROP = 0.0
TAIL_CUT = -2.12                                            # (where her tail comes away: behind the hump, before her mark)


def coat():
    """Sand with a close mottle of dark green: small soft blotches, sprayed by hand, no two alike and on her sides as on
    her top (so by where a point is in all three directions, where the sculptor's own patches are laid from above)."""
    def field(p):
        return 0.17 * (noise.noise(Vector((p.x / 0.36 + 7.3, p.y / 0.36 + 2.1, p.z / 0.36 - 4.7))) - 0.05)
    return field


def _panels(m, hull):
    """The low panel each side of the open cockpit: from the windscreen's frame its edge sweeps down in a curve and runs
    back level to the hump; two panes in a metal frame, its foot on her side."""
    def out(z):                                             # (how far out the panel stands at a height: it leans in as the windscreen's sides do)
        return 0.300 - (0.300 - 0.140) * max(0.0, min(1.0, (z - 0.741) / (1.095 - 0.741)))
    top = [(-0.244, 1.095), (-0.300, 1.095), (-0.395, 1.092), (-0.422, 1.02), (-0.455, 0.967), (-0.500, 0.928), (-0.555, 0.905), (-0.620, 0.898), (-0.700, 0.898), (-0.782, 0.898)]
    X = Vector((1.0, 0.0, 0.0))
    m.use("plane")
    for hand in (1.0, -1.0):
        def at(x, z):
            return port(Vector((x, hand * out(z), z)))
        way = port(Vector((0.0, hand, 0.45)).normalized())
        low = [(x, 0.741) for x, _ in top]
        rows = [[at(x, 0.741 + (z - 0.741) * t) for x, z in top] for t in (0.0, 0.5, 1.0)]
        m.sheet(rows, "glass", up=way)
        foot = [Vector((x, 0.0, 0.0)) for x, _ in top]
        plate = [[at(x, 0.741) for x, _ in top], [port(Vector((v.x, hand * 0.312, radials.top_of(hull, v.x, 0.312) - 0.01))) for v in foot]]
        m.sheet(plate, "upper", up=way)
        half = 0.013
        for line in (top, low, [(-0.395, 0.741), (-0.395, 0.92), (-0.395, 1.092)], [(-0.530, 0.741), (-0.530, 0.915)], [(-0.775, 0.741), (-0.775, 0.898)]):
            pts = [at(x, z) for x, z in line]
            for turn in ((1.0, -1.0) if m.fine else (1.0,)):
                m.strip(pts, [way * turn] * len(pts), half, "upper", lift=0.004)
        # (the frame of the little roof over the windscreen's back edge)
    arc = [(0.140 * math.cos(a), 1.095 + 0.059 * math.sin(a)) for a in (math.pi * k / 8.0 for k in range(9))]
    m.sheet([[port(Vector((x, y, z - drop))) for y, z in arc] for x, drop in ((-0.244, 0.0), (-0.395, 0.003))], "glass", up=Vector((0.0, 0.0, 1.0)))
    for turn in ((1.0, -1.0) if m.fine else (1.0,)):
        m.strip([port(Vector((-0.395, y, z - 0.003))) for y, z in arc], [port(Vector((0.0, math.cos(a), math.sin(a)))) * turn for a in (math.pi * k / 8.0 for k in range(9))], 0.013, "upper", lift=0.004)


def finish(m, fine=True):
    """What the sculptor does not lay: the bulges over her rocker boxes, the fillets at her wing's root, the hump behind
    her pilot with the pad his head rests on, the panels each side of him, and on the fine model the louvres in her sides
    behind the cowling, the covers over her wheels, and the panels of her upper deck."""
    import planes
    s = NUMBERS
    G = planes.game()
    hull = fitout.hull_body(G["Body"], s, fine)
    since = len(m.verts)
    skin = lambda p, n: "under" if p.z < s["under_from"] * math.hypot(p.y, p.z) else "upper"
    radials.bulges(m, hull, 2.535, 1.94, 14, 0.058, 0.060, skin, first=90.0 / 7.0 - 90.0)
    radials.fillet(m, hull, G, s["wing"], _FILLET)
    radials.hump(m, hull, _HUMP, "upper", "inside")
    radials.lay_coat(m, G, s, since)
    _panels(m, hull)
    if fine:
        m.ball((-0.772, 0.0, 0.985), (0.045, 0.105, 0.075), "leather", 18, 10)
        # (the louvres: two pairs one over the other behind the cowling, a row of four at mid height, two more on her shoulder)
        for x, z in ((1.68, 0.165), (1.60, 0.165), (1.68, -0.10), (1.60, -0.10), (1.385, 0.185), (1.315, 0.185), (1.245, 0.195), (1.155, 0.20), (1.24, 0.50), (1.165, 0.505)):
            for hand in (1.0, -1.0):
                on = [radials.on_side(hull, x, z - 0.055 + 0.11 * k / 4.0, hand) for k in range(5)]
                m.strip([port(p) for p, n in on], [port(n) for p, n in on], 0.009, "line", lift=0.004)
        tree = radials.skin_tree(m)
        down = Vector((0.0, 0.0, 1.0))
        cut = abs(m.parts[m.part_at["wing.port"]].pivot[1])
        for hand in (1.0, -1.0):
            # (the covers over her wheels, drawn up inward into her belly, and the narrow doors over the legs out to their hinges)
            ring = [Vector((0.86 + 0.33 * math.cos(a), hand * (0.42 + 0.33 * math.sin(a)), -1.0)) for a in (2.0 * math.pi * k / 40.0 for k in range(41))]
            radials.seam(m, tree, ring, down, part="plane")
            for x in (0.98, 0.76):
                radials.seam(m, tree, [Vector((x, hand * (cut + (1.55 - cut) * k / 8.0), -1.0)) for k in range(9)], down, part="wing.port" if hand > 0.0 else "wing.starboard")
        up = Vector((0.0, 0.0, -1.0))
        for hand in (1.0, -1.0):
            # (the covers of her guns' boxes on the deck ahead of her windscreen)
            for x0, x1 in ((1.01, 0.62), (0.57, 0.16)):
                a, b = 0.035, 0.31
                ring = [(x0, a), (0.5 * (x0 + x1), a), (x1, a), (x1, 0.5 * (a + b)), (x1, b), (0.5 * (x0 + x1), b), (x0, b), (x0, 0.5 * (a + b)), (x0, a)]
                radials.seam(m, tree, [Vector((x, hand * y, 1.4)) for x, y in ring], up, part="plane")


def install():
    import planes
    planes.land(__import__(__name__))
