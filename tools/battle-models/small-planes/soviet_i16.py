"""The Polikarpov I-16 (types 10 and 24), the Red Army's fighter from Spain to the first year of the war at home, laid
out to a measured drawing (the game drew her as an invented stand-in until now).

Her lines are measured from a public three-view drawing of the real aircraft at a known scale: measured, not traced,
and nothing of the drawing is used but its measures. The numbers are in the game's form (game/plane_numbers.py:
stations of the fuselage as (x, z of its middle, half its width, half its height), sections of a flying surface as
(how far out, leading edge, trailing edge, height, thickness)), x ahead, z up, in metres, with the airscrew's axis at
z = 0; her windscreen is a piece of the fighters' `canopy` (fighters.py).

What planes.py reads from here: NAME and NUMBERS (her numbers, as EXTRA_PLANES[NAME]); SEATS (her pilot, his head in the
open behind his windscreen: fitout.SEATS[NAME]) and SEAT_DROP; coat() (one green over one blue: NUMBERS["graded"]);
TAIL_CUT (where her tail comes away); finish() (what the sculptor does not lay: the shuttered plate across her cowling's
mouth, her wing's fillets, the pad behind his head, the seams of her wheels' covers). planes.land takes all of these in.
"""
import math

from mathutils import Vector

import fitout
import radials
from fighters import hood_of

NAME = "I16"


# ---- the I-16 type 10 of 1938 and type 24 of 1940 -------------------------------------------------------------------
# Measured from "Polikarpov I-16.svg" by Kaboldy (Wikimedia Commons, CC BY-SA 3.0: its measures only are used), its
# 3840 px picture. One sheet and one scale, 396 pixels to the metre, from the real span of 9.0 m (her length then comes
# to 6.03 m, within 7 cm of the real type 10's). The side view stands with her airscrew's axis level. The starter's dog
# on her spinner is at x = 2.16; her rudder ends at x = -3.84. The drawing is of the type 5, with a sliding hood; the
# types from the 10 on had the open cockpit and small windscreen laid here (from their photographs), two more guns, in
# troughs on her cowling, and stiffer wings.
#
# Her shape: a barrel, 1.36 m across her cowling and hardly less at her wing, that draws in to a point at her rudder; the
# M-25 (later the M-62) behind a flat plate with nine shuttered openings round a big spinner, and her exhausts single
# pipes in slots shaped like tears round the after half of her cowling; a two-bladed airscrew; the pilot far aft, his
# head in the open in front of a tall fairing that runs from his headrest down into her fin; a low wing, thick at its
# root and tapered, that runs into her side in a broad concave fillet reaching far behind it; a tall round rudder and a
# wide tailplane that stand close behind it. Her skin is birch ply moulded over her frames, smooth, with no rivets; her
# wing is ply back to its spar and fabric behind. Her wheels lie in her belly and the roots of her wing, wound up by hand.
#
# Her fuselage: the starter's dog, her spinner back to its foot, the flat plate across her cowling's mouth, her cowling,
# the step behind it down to her body, and her body back to her rudder post. (Under her cowling's step her top is level
# to behind her cockpit: the deck her windscreen and her headrest stand on.)
_HULL = [(2.160, 0.0, 0.018, 0.018), (2.108, 0.0, 0.020, 0.020), (2.104, 0.0, 0.075, 0.075), (2.080, 0.0, 0.130, 0.130),
         (2.030, 0.0, 0.195, 0.195), (1.952, 0.0, 0.250, 0.250), (1.890, 0.0, 0.282, 0.282), (1.850, 0.0, 0.297, 0.297),
         (1.846, 0.0, 0.265, 0.265), (1.801, 0.0, 0.265, 0.265),
         (1.797, 0.0, 0.537, 0.537), (1.786, 0.0, 0.566, 0.566), (1.768, 0.0, 0.592, 0.592), (1.737, 0.0, 0.628, 0.628), (1.707, 0.0, 0.652, 0.652),
         (1.677, 0.0, 0.667, 0.667), (1.646, 0.0, 0.677, 0.677), (1.590, 0.0, 0.682, 0.682), (1.500, 0.0, 0.679, 0.679), (1.313, 0.0, 0.673, 0.673),
         (1.162, 0.0, 0.668, 0.668), (1.010, 0.0, 0.663, 0.663), (0.859, 0.0, 0.658, 0.658), (0.678, 0.0, 0.654, 0.654),
         (0.664, 0.001, 0.640, 0.636), (0.555, 0.0015, 0.6395, 0.6345), (0.400, 0.003, 0.638, 0.633), (0.250, 0.0055, 0.636, 0.6305), (0.100, 0.0075, 0.633, 0.6285),
         (-0.050, 0.0095, 0.627, 0.6265), (-0.200, 0.011, 0.619, 0.625), (-0.354, 0.0143, 0.6135, 0.6215), (-0.505, 0.017, 0.605, 0.615),
         (-0.657, 0.0205, 0.595, 0.6085), (-0.808, 0.0245, 0.585, 0.6005), (-0.960, 0.029, 0.573, 0.592), (-1.110, 0.0365, 0.560, 0.5835),
         (-1.263, 0.041, 0.5465, 0.571), (-1.414, 0.0455, 0.531, 0.5585), (-1.566, 0.050, 0.5135, 0.542), (-1.717, 0.0535, 0.4945, 0.5235),
         (-1.869, 0.0555, 0.4745, 0.5025), (-2.020, 0.059, 0.451, 0.478), (-2.172, 0.061, 0.4265, 0.452), (-2.323, 0.063, 0.399, 0.422),
         (-2.475, 0.066, 0.3665, 0.390), (-2.626, 0.068, 0.333, 0.356), (-2.778, 0.073, 0.297, 0.320), (-2.929, 0.0755, 0.260, 0.2835),
         (-3.081, 0.083, 0.2205, 0.238), (-3.232, 0.083, 0.1775, 0.187), (-3.384, 0.0835, 0.1275, 0.1185), (-3.500, 0.081, 0.070, 0.055), (-3.560, 0.080, 0.02, 0.015)]
_SPINNER = 8                                                # (the dog and the spinner, which turn)
_FACE = 1.799                                               # (the flat plate across her cowling's mouth)

# Her windscreen (types 10 to 24, from photographs; its place and height the drawing's): a flat pane on her deck leaning
# well back, a pane each side of it, a light frame behind. Her cockpit's edge comes up from her sides to either side of it.
_FOOT, _HEAD = (-0.385, 0.125), (-0.605, 0.098, 0.872)
_SILLS = [(-0.385, 0.125, 0.630), (-0.500, 0.185, 0.618), (-0.605, 0.226, 0.598), (-0.690, 0.243, 0.590)]
_BACK = (-0.690, (0.108, 0.852), 0.866)
_HEADREST = -1.215                                          # (where the fairing behind his head begins)


def _canopy(hull):
    return [radials.screen(hull, _FOOT, _HEAD, _SILLS, _BACK)]


# Her wing: from 0.8 m out its leading edge runs back 0.088 m a metre and its trailing edge forward 0.163, as far as her
# round tips; 5 degrees of dihedral drawn out flatter as her thickness goes (its middle rises 2 cm a metre), 14 per cent
# thick at the root. Inboard of that its root is hidden in the fillet, whose edge at the wing's own trailing edge is these
# first sections' (_fillet() below carries it on behind).
_WING = [(0.0, 1.17, -1.24, -0.385, 0.33), (0.62, 1.150, -1.300, -0.362, 0.300), (0.72, 1.143, -1.270, -0.360, 0.292), (0.80, 1.136, -1.095, -0.358, 0.283),
         (0.90, 1.126, -0.960, -0.357, 0.278), (1.00, 1.119, -0.894, -0.356, 0.272), (1.20, 1.101, -0.845, -0.351, 0.262), (1.50, 1.075, -0.797, -0.345, 0.246),
         (2.00, 1.030, -0.715, -0.3365, 0.219), (2.50, 0.987, -0.634, -0.3265, 0.191), (3.00, 0.943, -0.553, -0.317, 0.164), (3.50, 0.900, -0.471, -0.308, 0.136),
         (3.80, 0.872, -0.394, -0.303, 0.120), (4.00, 0.856, -0.309, -0.299, 0.110), (4.10, 0.842, -0.253, -0.2965, 0.104), (4.20, 0.811, -0.186, -0.294, 0.098),
         (4.30, 0.751, -0.097, -0.292, 0.085), (4.35, 0.707, -0.042, -0.291, 0.070), (4.40, 0.653, 0.023, -0.2905, 0.055), (4.45, 0.569, 0.111, -0.290, 0.032),
         (4.485, 0.470, 0.215, -0.290, 0.014), (4.50, 0.37, 0.31, -0.290, 0.006)]
# The fillet: from her leading edge back it widens the root by a hand's breadth; behind the wing it runs on along her side,
# its thin edge rising and drawing in to nothing under her fin. (x, how far out its edge is, its height or None for on her
# wing, how high it runs up her side, where its underside meets her side)
_FILLET = [(1.12, 0.665, None, -0.29, None), (0.95, 0.7, None, -0.13, None), (0.7, 0.72, None, -0.07, None), (0.4, 0.725, None, -0.05, None),
           (0.1, 0.725, None, -0.05, None), (-0.2, 0.725, None, -0.06, None), (-0.5, 0.725, None, -0.07, None), (-0.8, 0.725, None, -0.07, None),
           (-1.0, 0.725, None, -0.055, None), (-1.18, 0.725, None, -0.03, -0.41), (-1.29, 0.716, -0.352, -0.01, -0.39), (-1.42, 0.665, -0.318, 0.015, -0.355),
           (-1.577, 0.6, -0.262, 0.035, -0.3), (-1.72, 0.548, -0.2, 0.055, -0.24), (-1.85, 0.5, -0.138, 0.065, -0.18), (-2.0, 0.4595, -0.06, 0.075, -0.09)]

# Her fin: its leading edge comes up out of the headrest's fairing; her rudder behind her post (x = -3.181), its foot cut
# away along her tail cone, its trailing edge and top one round curve, as drawn.
_FIN = [(0, -2.95, -3.565, 0.10, 0.10), (0, -2.90, -3.634, 0.15, 0.11), (0, -2.86, -3.681, 0.20, 0.115), (0, -2.80, -3.717, 0.25, 0.12), (0, -2.72, -3.750, 0.30, 0.12),
        (0, -2.55, -3.801, 0.40, 0.12), (0, -2.45, -3.828, 0.50, 0.12), (0, -2.38, -3.841, 0.60, 0.118), (0, -2.355, -3.841, 0.70, 0.115), (0, -2.443, -3.826, 0.80, 0.11),
        (0, -2.534, -3.801, 0.90, 0.10), (0, -2.622, -3.768, 1.00, 0.094), (0, -2.713, -3.722, 1.10, 0.086), (0, -2.804, -3.669, 1.20, 0.078), (0, -2.893, -3.602, 1.30, 0.068),
        (0, -2.984, -3.510, 1.40, 0.054), (0, -3.034, -3.447, 1.45, 0.044), (0, -3.112, -3.355, 1.50, 0.028), (0, -3.185, -3.285, 1.522, 0.012)]
_HINGE = [(0.10, -3.545), (0.15, -3.525), (0.20, -3.433), (0.25, -3.338), (0.30, -3.225), (0.33, -3.181), (1.522, -3.181)]

GREEN, BLUE = "434F38", "8FA7B3"                            # (the Soviet air force's dark green, a little faded, over its light blue)

NUMBERS = {
    "title": "I-16 (our own model)", "year": 1938,
    "hull": _HULL, "square": 2.0,
    "screw": 1.43, "blades": 2, "spinner": _SPINNER, "engine": "radial", "lip": 1.80,
    # (her front plate stands in the mouth of her cowling: the mouth is cut open to the nine heads of her engine behind it,
    #  and the plate laid over it by finish(); no gills behind)
    "mouth": 0.545, "heads": (9, 1, 0.42, 0.090, 0.075), "gill_proud": None,
    # (nine single pipes: four each side, in slots round the after half of her cowling. (x of the slot's front, degrees
    #  round her from her beam, long, wide, the pipe's radius))
    "slots": [(1.18, 50.0, 0.37, 0.105, 0.036), (1.18, 10.0, 0.37, 0.105, 0.036), (1.20, -30.0, 0.37, 0.105, 0.036), (1.28, -66.0, 0.37, 0.105, 0.036)],
    "hoods": hood_of([(_FOOT[0], 0.630, _FOOT[1], 0.01), (_HEAD[0], 0.598, 0.226, 0.274), (_BACK[0], 0.590, 0.243, 0.276), (-0.98, 0.575, 0.243, 0.345), (-1.20, 0.57, 0.20, 0.34)]),
    "canopy": _canopy,
    "opening": (-0.70, -1.185, 63.0),                        # (her cockpit, open from her instrument panel to his headrest)
    "frames_paint": "upper", "under_from": -0.40,
    "wing": _WING,
    # (her ailerons ran nearly the whole of her trailing edge and drooped as flaps: from close by her fillet to her tips)
    "aileron": (0.262, 0.905, 0.80), "flap": (0.17, 0.255, 0.80),
    "tail": [(0.0, -2.60, -3.52, 0.078, 0.14), (0.20, -2.62, -3.58, 0.078, 0.135), (0.27, -2.64, -3.70, 0.078, 0.132), (0.33, -2.63, -3.81, 0.078, 0.128), (0.40, -2.60, -3.864, 0.078, 0.122),
             (0.60, -2.607, -3.864, 0.078, 0.110), (0.80, -2.720, -3.854, 0.078, 0.095), (1.00, -2.832, -3.826, 0.078, 0.085), (1.20, -2.944, -3.783, 0.078, 0.073),
             (1.40, -3.058, -3.715, 0.078, 0.060), (1.50, -3.115, -3.667, 0.078, 0.050), (1.60, -3.178, -3.600, 0.078, 0.038), (1.65, -3.218, -3.559, 0.078, 0.028),
             (1.70, -3.274, -3.495, 0.078, 0.016), (1.727, -3.345, -3.42, 0.078, 0.006)],
    "elevator": (0.16, 0.965, 0.54),
    "fin": _FIN, "rudder": (0.0, 1.0, 0.54), "rudder_line": (_HINGE, ((0.33, -3.181), (1.522, -3.181))),
    "patch": 0.0, "colours": {"upper": GREEN, "upper2": GREEN, "under": BLUE, "nose": GREEN, "boss": GREEN},
    "grain": {"wing": 0.14, "tail": 0.12, "fin": 0.10, "hull": 0.11},
    "lines": (0.6, 0.45),
    # (her cowling's two joints; the seams of her moulded halves; where her tail cone is joined on)
    "hull_lines": [1.55, 0.67, -1.30, -2.55],
    # (two ShKAS in troughs along the top of her cowling, two in her wing just outside her airscrew's disc)
    "nose_guns": (20.0, 0.012, 1.50, 0.74), "guns": [(1.62, 0.10, 0.115, 0.016)],
    "crew_of": "SOV",
    "nation_paint": True,
    "armour": False, "rim": 0.017, "rivets": False, "lamps": (0.30, 4.5),
    "tailwheel": (-3.40, -0.335), "tailwheel_leg": (-3.10, -0.12),
    "extras": [
        # (her pitot, a straight boom ahead of her port wing)
        ("rod", ((0.90, -2.65, -0.330), (1.33, -2.65, -0.330), 0.013, 0.010, "frame", "fine", "one")),
        # (the fairing behind his head, from the bulkhead behind his seat down along her back into the root of her fin)
        ("body", ([(-1.200, 0.735, 0.07, 0.08), (-1.206, 0.72, 0.135, 0.145), (-1.222, 0.695, 0.180, 0.196), (-1.263, 0.665, 0.203, 0.238), (-1.414, 0.624, 0.210, 0.260), (-1.566, 0.592, 0.208, 0.269),
                   (-1.717, 0.562, 0.204, 0.274), (-1.869, 0.532, 0.196, 0.275), (-2.020, 0.500, 0.186, 0.275), (-2.172, 0.467, 0.172, 0.273), (-2.323, 0.433, 0.156, 0.267),
                   (-2.475, 0.400, 0.138, 0.250), (-2.626, 0.37, 0.120, 0.225), (-2.800, 0.33, 0.098, 0.195), (-3.000, 0.27, 0.072, 0.165), (-3.16, 0.20, 0.03, 0.12)], 0.0, 2.0, "coat")),
        # (the fairing her tailwheel's leg stands in)
        ("body", ([(-2.98, -0.115, 0.010, 0.02), (-3.03, -0.125, 0.034, 0.060), (-3.12, -0.115, 0.040, 0.085), (-3.22, -0.080, 0.034, 0.085), (-3.32, -0.035, 0.012, 0.04)], 0.0, 2.0, "under", "fine"))],
    "plain_extras": (12, 0.3, 8),
    # (her owner's marks: on each side behind her cockpit, on each wing above and below, on her rudder)
    "side_marks": [(-2.03, 0.27, "*")], "wing_marks": [(3.15, 0.20, 0.42, "*", "*", True, True)], "code": (-1.42, 0.27),
}

SEATS = [(0, -0.965, 0.0, 0.0)]                             # (her pilot, his head against the pad on the fairing behind him)
SEAT_DROP = 0.0
TAIL_CUT = -1.72                                            # (where her tail comes away: behind her cockpit, before her mark)


def coat():
    """Green above and blue below, with no second colour (the line between them is her skin's own turn downward)."""
    return lambda p: -1.0


def finish(m, fine=True):
    """What the sculptor does not lay: the plate across her cowling's mouth with its nine shuttered openings, the fillets
    at her wing's root, and on the fine model the pad his head rests on, the door on each side of her cockpit, the seams
    of the covers over her wheels, and the ring joint of her cowling's lip."""
    import planes
    s = NUMBERS
    G = planes.game()
    hull = fitout.hull_body(G["Body"], s, fine)
    radials.shutter(m, 0.0, (_FACE, 0.262, 0.543, 9, 0.325, 0.498, 14.5, 0.022), "nose")
    radials.fillet(m, hull, G, s["wing"], _FILLET)
    if not fine:
        return
    m.use("plane")
    m.ball((-1.213, 0.0, 0.752), (0.050, 0.150, 0.135), "leather", 18, 10)
    radials.side_door(m, hull, -0.74, -1.12, 22.0, 61.0)
    tree = radials.skin_tree(m)
    down = Vector((0.0, 0.0, 1.0))
    for hand in (1.0, -1.0):
        # (each wheel lies flat in her belly between her spars, its leg in the root of her wing: the round of its cover, and
        #  the leg's two covers out to where the leg is hinged)
        ring = [Vector((0.336 + 0.345 * math.cos(a), hand * (0.36 + 0.345 * math.sin(a)), -1.0)) for a in (2.0 * math.pi * k / 40.0 for k in range(41))]
        radials.seam(m, tree, ring, down, part="plane")
        for part, y0, y1 in (("plane", 0.70, None), ("wing.port" if hand > 0.0 else "wing.starboard", None, 1.30)):
            cut = abs(m.parts[m.part_at["wing.port"]].pivot[1])
            a, b = (y0, cut) if y1 is None else (cut, y1)
            if b - a < 0.03:
                continue
            for x in (0.47, 0.20):
                radials.seam(m, tree, [Vector((x, hand * (a + (b - a) * k / 8.0), -1.0)) for k in range(9)], down, part=part)
            if y1 is not None:
                radials.seam(m, tree, [Vector((0.47 - 0.27 * k / 4.0, hand * b, -1.0)) for k in range(5)], down, part=part)


def install():
    import planes
    planes.land(__import__(__name__))
