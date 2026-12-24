"""The Bristol Blenheim Mk IV, the light bomber that Britain sold to Finland, Greece, Yugoslavia, Turkey, Romania and
Portugal and built more of than of any other in 1939 (the game drew her as an invented stand-in until now).

There is no free drawing of her to measure, so she is laid out from her published measures (span 17.17 m, length 12.98 m,
height 3.0 m on her wheels, wing 43.6 square metres, airscrews 3.2 m, Bristol Mercury engines 1.31 m across) and from
photographs for the rest. The numbers are in the game's form (game/plane_numbers.py: stations of the fuselage as (x, z of
its middle, half its width, half its height), sections of a flying surface as (how far out, leading edge, trailing edge,
height, thickness)), x ahead, z up, in metres, with the airscrews' axis at about z = 0.

What planes.py reads from here: NAME and NUMBERS (her numbers, as EXTRA_PLANES[NAME]); SEATS (her pilot, to port under
his cabin's glass); NOSE_CREW (her navigator, at his bomb sight in her nose); BAY (her bomb bay); TAIL_CUT (where her tail
comes away); coat() (the two tones of her top: NUMBERS["graded"]); finish() (the brown collector ring at each cowling's
lip, the metal under her nose's glass). planes.land takes all of these in. Her gunner sits in her turret (a `dome`).
"""
import math

from mathutils import Vector, noise

import fitout
import radials
from fighters import SKIRT, hood_of

NAME = "Blenheim"


# ---- the Blenheim Mk IV, 1939 to 1941 ------------------------------------------------------------------------------------
# What she is: a slim round fuselage; the nose drawn out a metre ahead of the Mk I's so that her navigator has a table to
# work at, glazed nearly all round, its top scooped away on the port side so that her pilot, behind a windscreen that
# steps up out of it, sees down over it to the runway; his long glazed cabin, sinking into her back; the wing through
# her middle, flat out to her engines, its outer panels rising; a Bristol Mercury each side in a short round cowling
# with cooling gills behind and the exhaust's collector ring, burnt brown, for its front lip; the bomb bay under her wing; a
# power turret on her back behind the wing, half sunk in her; the tailplane high on her tail, one fin, a broad round
# rudder. Her nose's tip stands at x = 4.90, her rudder's end at -8.08.


def _hull():
    """Her fuselage from (x, the height of her back, the height of her keel, half her width)."""
    read = [(4.900, -0.215, -0.255, 0.02), (4.875, -0.110, -0.355, 0.130), (4.750, 0.045, -0.470, 0.265), (4.600, 0.145, -0.525, 0.335), (4.350, 0.260, -0.585, 0.405),
            (4.000, 0.375, -0.630, 0.465), (3.200, 0.530, -0.690, 0.540), (2.960, 0.555, -0.701, 0.552), (2.860, 0.565, -0.704, 0.557), (2.780, 0.571, -0.705, 0.561), (2.700, 0.576, -0.707, 0.563), (2.400, 0.592, -0.715, 0.573), (1.800, 0.615, -0.722, 0.583),
            (-0.800, 0.672, -0.712, 0.582), (-1.800, 0.655, -0.680, 0.566), (-2.800, 0.625, -0.612, 0.535), (-3.800, 0.585, -0.510, 0.483),
            (-5.600, 0.512, -0.275, 0.347), (-6.400, 0.480, -0.155, 0.270), (-7.500, 0.420, 0.045, 0.142), (-7.820, 0.380, 0.132, 0.086), (-7.930, 0.335, 0.195, 0.044),
            (-7.960, 0.285, 0.245, 0.012)]
    return [(x, round(0.5 * (a + b), 4), w, round(0.5 * (a - b), 4)) for x, a, b, w in read]


# How her nose's top is scooped away to port (fitout.hull_body's `scalloped`): from her windscreen's foot, where the scoop
# begins steeply, to her nose's tip, where it has run out: (x where it begins, is whole, is whole still, has run out; how
# deep, how far out from her middle line it is whole).
_SCALLOP = (2.69, 2.95, 4.05, 4.80, 0.215, 0.27)

# Her cabin: its windscreen's flat front pane (its foot on her nose, its head), its side panes' feet; then its frames, each
# (x, the height of its sill, how far out it is there, the rail along its shoulder (out, up), its top); behind the last
# the metal runs down into her back (`_FAIRING`: rows for radials.hump, as the coaming her turret stands in is).
_FOOT, _HEAD = (2.790, 0.215), (2.440, 0.250, 0.985)
_SILLS = [(2.790, 0.215, 0.560), (2.620, 0.400, 0.470), (2.440, 0.487, 0.385), (2.390, 0.490, 0.380)]
_BACK = (2.390, (0.345, 0.915), 1.045)
_CABIN = [(2.375, 0.380, 0.490, (0.347, 0.915), 1.047), (1.950, 0.385, 0.496, (0.350, 0.925), 1.066), (1.500, 0.395, 0.497, (0.348, 0.918), 1.060), (1.050, 0.410, 0.494, (0.338, 0.892), 1.028),
          (0.640, 0.430, 0.485, (0.318, 0.842), 0.968)]
_FAIRING = [(0.650, 0.484, 0.420, 0.318, 0.842, 0.966), (0.350, 0.470, 0.430, 0.292, 0.812, 0.930), (0.000, 0.435, 0.455, 0.250, 0.770, 0.872), (-0.400, 0.370, 0.500, 0.190, 0.725, 0.800),
            (-0.800, 0.280, 0.550, 0.120, 0.690, 0.732), (-1.200, 0.150, 0.610, 0.050, 0.660, 0.672)]
_COAMING = [(-1.900, 0.200, 0.560, 0.120, 0.600, 0.635), (-2.080, 0.390, 0.430, 0.310, 0.615, 0.700), (-2.300, 0.480, 0.300, 0.430, 0.650, 0.752), (-2.720, 0.512, 0.200, 0.482, 0.670, 0.768),
            (-3.150, 0.480, 0.240, 0.430, 0.645, 0.750), (-3.500, 0.415, 0.330, 0.330, 0.612, 0.715), (-3.900, 0.300, 0.430, 0.200, 0.585, 0.655), (-4.300, 0.150, 0.510, 0.080, 0.555, 0.580)]


def _frame(hull, x, sill, ys, rail, top):
    """Half a frame of her cabin: its metal foot from her side up to the sill, a flat side pane leaning in to the rail
    at its shoulder, and its roof."""
    yb = ys + 0.004
    zb = min(sill - 0.07, radials.top_of(hull, x, yb) - 0.006)
    pts = [(yb - 0.03, zb - 0.06), (yb, zb), (ys, sill), rail]
    y1, z1 = rail
    for k in range(1, 5):
        a = math.radians(22.5 * k)
        pts.append((0.0 if k == 4 else y1 * math.cos(a), z1 + (top - z1) * math.sin(a)))
    return pts


def _canopy(hull):
    screen = radials.screen(hull, _FOOT, _HEAD, _SILLS, _BACK, bar=0.021)
    cabin = {"sections": [(r[0], _frame(hull, *r)) for r in _CABIN], "skirt": SKIRT, "hoops": [0, 1, 2, 3, 4], "rails": [SKIRT, 3, 7], "bar": 0.019}
    return [screen, cabin]


def _wing():
    """Her wing, from (how far out, leading edge, trailing edge, the height of its chord, how thick it is): through her
    middle, flat out past her engines, then 6.5 degrees up to her round tips."""
    read = [(0.0, 1.500, -1.950, -0.120, 0.610), (2.35, 1.490, -1.940, -0.120, 0.595), (2.65, 1.475, -1.880, -0.095, 0.575), (4.00, 1.375, -1.525, 0.062, 0.475),
            (5.50, 1.262, -1.130, 0.233, 0.365), (7.40, 1.120, -0.628, 0.449, 0.226), (7.92, 1.050, -0.462, 0.509, 0.183), (8.20, 0.945, -0.300, 0.540, 0.148),
            (8.38, 0.815, -0.140, 0.560, 0.110), (8.49, 0.675, 0.015, 0.573, 0.072), (8.555, 0.535, 0.160, 0.581, 0.036), (8.585, 0.40, 0.30, 0.585, 0.010)]
    return [(y, a, b, z, round(t / 0.86, 4)) for y, a, b, z, t in read]


GREEN, EARTH, SKY = "434A33", "685A42", "8B9BA1"            # (dark green and dark earth over a pale blue-grey)
_GUN = (0.022, 0.018, "steel")                              # (a .303's barrel and its jacket, as the others')
_OUT, _LEAD, _AXIS = 2.33, 0.95, 0.02                       # (her engines: how far out, and the game's `lead`: her airscrews 1.96 ahead of it)

NUMBERS = {
    "title": "Blenheim Mk IV (our own model)", "year": 1939,
    "hull": _hull(), "square": 2.15, "scalloped": _SCALLOP, "screw": 1.60, "blades": 3,
    # (glass all round ahead of her navigator's table, and above a sill along her sides back to her windscreen)
    "glazed": (4.05, 2.96), "glazed_sill": 12.0, "windows_back": True, "nose_frames": ((4.75, 4.56, 4.32, 4.05, 3.69, 3.33, 2.975), 10), "nose_cap": 4.75, "nose_bar": 0.75,
    "nose_frames_paint": "upper", "cabin_ribs": (48.0, 90.0, 132.0),
    "hoods": hood_of([(_FOOT[0], 0.55, _FOOT[1], 0.01), (_HEAD[0], 0.385, 0.487, 0.60)] + [(r[0], r[1], r[2], r[4] - r[1]) for r in _CABIN]),
    "canopy": _canopy, "opening": (2.55, 0.72, 40.0), "opening_cabin": True, "pilot_wheel": True, "panel_wide": 0.68, "rivets": (3, 0.155), "frames_paint": "upper",
    "wing": _wing(), "aileron": (0.60, 0.94, 0.76), "flap": (0.12, 0.58, 0.80),
    "tail": [(0.0, -5.95, -7.36, 0.330, 0.19), (0.40, -5.985, -7.465, 0.330, 0.187), (1.20, -6.115, -7.440, 0.330, 0.155),
             (2.05, -6.280, -7.315, 0.330, 0.110), (2.42, -6.410, -7.180, 0.330, 0.078), (2.56, -6.515, -7.070, 0.330, 0.050), (2.64, -6.650, -6.930, 0.330, 0.022), (2.66, -6.75, -6.83, 0.330, 0.008)],
    "elevator": (0.09, 0.95, 0.60),
    "fin": [(0, -6.10, -7.90, 0.34, 0.15), (0, -5.60, -7.965, 0.47, 0.16), (0, -5.78, -8.010, 0.58, 0.16), (0, -6.14, -8.070, 0.90, 0.150), (0, -6.32, -8.080, 1.10, 0.138),
            (0, -6.50, -8.060, 1.30, 0.120), (0, -6.66, -8.005, 1.46, 0.100), (0, -6.80, -7.920, 1.585, 0.077), (0, -6.93, -7.810, 1.667, 0.054), (0, -7.06, -7.685, 1.718, 0.034), (0, -7.17, -7.570, 1.744, 0.019), (0, -7.28, -7.45, 1.755, 0.008)],
    "rudder": (0.0, 1.0, 0.5), "rudder_line": ([(0.34, -7.16), (1.755, -7.16)], ((0.34, -7.16), (1.755, -7.16))),
    "patch": 3.0, "colours": {"upper": GREEN, "upper2": EARTH, "under": SKY, "nose": GREEN, "boss": "171717"}, "lines": (0.66, 0.50), "under_from": -0.34,
    "grain": {"wing": 0.40, "tail": 0.28, "fin": 0.21, "hull": 0.24, "wide": True},
    "hull_lines": [2.40, 0.55, -1.95, -3.60, -5.60],
    # (each Mercury: its airscrew 2.33 m out; the nacelle back under her wing; the nine heads in the cowling's mouth)
    "engines": [(_OUT, _LEAD, _AXIS, True, 3.0)], "well": (_OUT, 0.42, 0.46), "engine_face": 9, "engine_fins": ((0.185, 0.245), (0.345, 0.395), 6), "blade_tips": "plain", "framed_windows": True,
    "tailwheel": (-6.62, -0.36), "tailwheel_leg": (-6.45, -0.08), "mast": (0.30, 0.86, 1.45, 0.0), "lamps": (1.02, 8.10),
    "crew_of": "*", "nation_paint": True,
    "extras": [
        # (her turret, glass over its metal ring, two guns firing aft over her tail)
        ("dome", ((-2.72, 0.0, 0.690), (0.50, 0.475, 0.500), 0.80)),
        ("rod", ((-2.95, 0.115, 0.930), (-3.86, 0.115, 1.010)) + _GUN),
        # (the hub of each airscrew; the intake on each cowling's back and the oil cooler's horn beside it)
        ("body", ([(3.145, _AXIS, 0.012, 0.012), (3.130, _AXIS, 0.060, 0.060), (3.085, _AXIS, 0.092, 0.092), (3.00, _AXIS, 0.108, 0.108), (2.83, _AXIS, 0.112, 0.112)], _OUT, 2.0, "boss", "fine")),
        ("body", ([(2.06, _AXIS + 0.70, 0.055, 0.050), (2.02, _AXIS + 0.705, 0.075, 0.065), (1.80, _AXIS + 0.700, 0.080, 0.075), (1.55, _AXIS + 0.665, 0.070, 0.080), (1.25, _AXIS + 0.60, 0.03, 0.04)], _OUT, 2.0, "coat", "fine")),
        # (the point each nacelle ends in, behind her trailing edge)
        ("body", ([(-2.020, 0.0, 0.0835, 0.0725), (-2.050, 0.0, 0.0825, 0.0715), (-2.160, 0.0, 0.066, 0.058), (-2.270, 0.0, 0.036, 0.032), (-2.310, 0.0, 0.010, 0.009)], _OUT, 2.0, "coat", "fine")),
        # (the one gun in her port wing, its muzzle out of the leading edge; her pitot under her nose; the DF loop's fairing on her back)
        ("rod", ((1.20, -3.35, 0.02), (1.62, -3.35, 0.02), 0.017, 0.014, "leg", "fine", "one")),
        ("rod", ((3.30, -0.30, -0.50), (3.30, -0.30, -0.83), 0.013, 0.013, "leg", "fine", "one")),
        ("rod", ((3.24, -0.30, -0.83), (3.62, -0.30, -0.83), 0.013, 0.009, "leg", "fine", "one"))],
    "plain_extras": (12, 0.35, 6),
    # (her owner's marks: on her sides behind her wing, on her wings, on her fin; her number behind them)
    "side_marks": [(-4.35, 0.36, "*")], "wing_marks": [(6.35, 0.20, 0.72, "*", "*", True, True)], "code": (-5.12, 0.30),
}

SEATS = [(0, 1.88, 0.10, 0.0)]                              # (her pilot, to port)
SEAT_DROP = 0.10
NOSE_CREW = [(3.72, -0.10, 0.10, 0.0)]                      # (her navigator, at his bomb sight in her nose)
BAY = (1.15, -1.35)                                         # (her bomb bay, under her wing)
TAIL_CUT = -3.70                                            # (where her tail comes away: behind her turret, before her mark)


def coat():
    """Dark green and dark earth in the broad waves that every British day bomber wore, the edge of each soft for a hand's
    breadth: a noise drawn out aslant across her, as a distance from its own edge in metres."""
    def wave(x, y):
        return noise.noise(Vector(((x + 0.55 * abs(y) + 31.7) / 2.5, (y * 0.9 - 0.25 * x + 12.3) / 2.9, 4.4))) + 0.02

    def field(p):
        f = wave(p.x, p.y)
        slope = math.hypot(wave(p.x + 0.01, p.y) - f, wave(p.x, p.y + 0.01) - f) / 0.01
        return max(-2.0, min(2.0, f / max(slope, 0.05) / 0.13)) * 0.045
    return field


def finish(m, fine=True):
    """What the sculptor does not lay: the metal behind her cabin's glass and the coaming round her turret; and the
    collector ring that is each cowling's front lip, burnt brown by the exhaust it gathers."""
    import planes
    s = NUMBERS
    G = planes.game()
    hull = fitout.hull_body(G["Body"], s, fine)
    since = len(m.verts)
    radials.hump(m, hull, _FAIRING, "upper", "inside")
    radials.hump(m, hull, _COAMING, "upper", "upper")
    radials.lay_coat(m, G, s, since)
    skin = {m.paint_at[k] for k in ("upper", "upper2", "under", "nose") if k in m.paint_at}
    burnt = m.paint_at["exhaust"]
    lip = _LEAD + 1.75
    for k, f in enumerate(m.faces):
        if fine and m.fpaint[k] == m.paint_at.get("head"):
            m.fpaint[k] = m.paint_at["hub"]                # (her cylinders' heads: the paint they come in is also a man's, whom the checks count)
        if m.fpaint[k] not in skin:
            continue
        c = sum((Vector(m.verts[i]) for i in f), Vector()) / len(f)
        r = math.hypot(abs(c.y) - _OUT, c.z - _AXIS)
        if lip - 0.20 < c.x < lip + 0.20 and 0.42 < r < 0.72:
            m.fpaint[k] = burnt
            if k < len(m.fcoat) and m.fcoat[k]:
                m.fcoat[k] = type(m.fcoat[k])(0)
    if not fine:
        # (the scribed lines of her gills, which stand off the far model's coarser nacelles)
        keep = [k for k in range(len(m.faces)) if m.fpaint[k] != m.paint_at.get("line")]
        for name in ("faces", "fpaint", "fpart", "fsmooth", "fcoat"):
            row = getattr(m, name)
            row[:] = [row[k] for k in keep if k < len(row)]


def install():
    import planes
    planes.land(__import__(__name__))
