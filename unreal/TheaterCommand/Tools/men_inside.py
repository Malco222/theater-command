"""Every man inside his aircraft (Brian, 23 December 2026, of the silver Mustang: "the plilots arm is coming through the
plane"). The modeller sat one man of one size in every cockpit, and in eleven files a cockpit is narrower or lower than he
is: an elbow, a shoulder, a helmet or a corner of his seat stands outside her skin. It is in the files themselves, so
it shows with painted glass and with clear glass alike, near and far.

    python Tools/men_inside.py Content/Models                  mend the files of SEATS where they lie (--only=Betty: that one)
    python Tools/plane_shade.py Content/Models/{...}.json       then: their corner shade, baked again over the mended shape
    python Tools/men_inside.py --check Content/Models           every file with a crew: how much of a man stands in the open

Run by any Python with the bpy module (pip install bpy), as plane_shade.py is: Blender's own ray caster is used.

What is done to a man of SEATS, in the near shape and in the far one alike:

- He is moved whole, with his mask, its hose, the glasses of his goggles and his seat (a gunner's hands stay on his grips, and his arms reach): down, where his helmet stands through the roof or the glass, by
  the least number of centimetres that puts it a centimetre inside; and toward the middle of the aircraft, where two men
  sit side by side with room between them.
- What is still too wide of a man who was not moved down is drawn in: at each point of his suit, his vest and his seat's back the way is
  measured from his own middle line, level and straight out to the side, to her skin or her glass. A piece that comes
  nearer to it than GAP is pressed in on that side, the more the further out a point lies, and never past GAP: the
  inner KEEP of the way is left as it was, so a shoulder stays round and an arm keeps its place on the lever.

No point, triangle, paint or part is added, dropped or put in another order: only `points` and `facings` change (and
`about`, which says so, and `shade` when it is baked again).

The check casts rays off every triangle of every man, WAYS of them all round, and counts the triangles from which more
than SEEN of those that leave his body reach the sky with nothing of her in the way, glass and all. A man in a closed
cockpit has none. Those who are seen by rights are in OPEN_AIR.
"""
import json
import math
import os
import sys

import numpy as np

try:
    import bpy  # noqa: F401  (brings mathutils when run by plain Python with the bpy module)
except ImportError:
    pass
from mathutils import Vector
from mathutils.bvhtree import BVHTree

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import planes_fine  # noqa: E402

MEN = planes_fine.MEN
WITH_HIM = MEN + ("inside",)     # (his mask, its hose and his seat's back go with him; a floor or a turret's ring, which lies level, does not)
DRAWN_IN = ("suit", "vest", "inside")
WALL = ("upper", "upper2", "under", "nose", "boss", "glass", "frame")
GAP = 0.018                 # (metres left between a man's side and her skin)
NEAR_LEVEL = (-0.06, -0.04, -0.02, 0.0, 0.02, 0.04, 0.06)     # (her skin is looked for at these heights about a point, and the nearest counts: a hood's
#                             foot may stand a finger clear of the skin under it, and a way straight out through that slit meets nothing)
REACH = 1.0                 # (metres out to the side that her skin is looked for: past any cockpit's side, short of a nacelle)
ARM = 0.25                  # (a hand that holds a grip stays on it as he is moved, and his arm follows him over this length)
KEEP = 0.55                 # (this much of the way from his middle line to her skin is left as it was)
WAYS, SEEN, LIFT = 128, 0.15, 0.0005
GLASS = (15, 0.045)         # (a goggle's glass: its points, and the most metres across; a dial has 13 points and is 7 cm)

# kind: each man who is mended: the box his pieces lie in (x, y, z from and to), how far toward the aircraft's middle and
# how far down he goes (metres)
SEATS = {
    "MustangBare": [((-1.0, 0.6, -0.46, 0.46, -0.4, 1.1), 0.0, 0.0)],
    "SturmovikFine": [((0.4, 1.6, -0.46, 0.46, -0.1, 1.4), 0.0, 0.0)],
    "Hurricane": [((-0.6, 0.6, -0.46, 0.46, -0.4, 1.2), 0.0, 0.0)],
    "Fw190": [((-0.8, 0.4, -0.46, 0.46, -0.4, 1.1), 0.0, 0.0)],
    "CarrierFighter": [((-0.6, 0.6, -0.46, 0.46, -0.4, 1.2), 0.0, 0.0)],
    "Fighter": [((-0.6, 0.6, -0.46, 0.46, -0.4, 1.2), 0.0, 0.0)],
    "Warhawk": [((-1.0, 0.2, -0.46, 0.46, -0.4, 1.1), 0.0, 0.0)],
    "Betty": [((4.9, 5.8, -0.6, 0.0, 0.8, 1.8), 0.05, 0.0), ((4.9, 5.8, 0.0, 0.6, 0.8, 1.8), 0.05, 0.0)],
    "BomberFine": [((3.4, 4.1, -0.6, 0.0, 0.5, 1.5), 0.05, 0.0), ((3.4, 4.1, 0.0, 0.6, 0.5, 1.5), 0.05, 0.0),
                   ((-1.9, -1.2, -0.45, 0.45, 0.5, 1.4), 0.0, 0.04)],
    "Nell": [((4.1, 4.8, -0.6, 0.0, 0.5, 1.4), 0.02, 0.0), ((4.1, 4.8, 0.0, 0.6, 0.5, 1.4), 0.02, 0.0),
             ((1.15, 1.7, -0.45, 0.45, 0.5, 1.4), 0.0, 0.08)],
    "SM79": [((1.3, 2.0, -0.6, 0.0, 0.4, 1.4), 0.0, 0.08), ((1.3, 2.0, 0.0, 0.6, 0.4, 1.4), 0.0, 0.08)],
}

# kind: how many triangles of its men the check sees in the open by rights, near and far (as the files stand on 23 December 2026)
OPEN_AIR = {
    "B17Fine": (3010, 345), "Wellington": (949, 0),                 # (the open windows of the waist and the beam)
    "Devastator": (2723, 59), "DauntlessFine": (2689, 128), "SturmovikFine": (2221, 120), "Dauntless": (77, 56),     # (a gunner in the open)
    "I16": (2715, 107), "C200": (1952, 102),                        # (her pilot, in an open cockpit)
    "SM79": (1998, 109),                                            # (her dorsal gunner, in his opening: Tools/sm79_cabin.py)
    "He111Fine": (65, 4),                                           # (her upper gunner, under a hood open behind)
    "Spitfire": (33, 0), "Bf109": (33, 0), "D520": (22, 0), "Wildcat": (3, 0),     # (no man: the padding of the cockpit's rim, in his leather)
    "Betty": (1, 2), "BomberFine": (2, 11), "Nell": (4, 3),         # (their pilots' waists, inside, through the slit under the hood's foot)
}


def shape(D, lod):
    N = D[lod]
    return (np.array(N["points"], float).reshape(-1, 3), np.array(N["facings"], float).reshape(-1, 3),
            np.array(N["triangles"], int).reshape(-1, 3), np.array(N["paints"], int))


def tree_of(P, T):
    return BVHTree.FromPolygons([tuple(p) for p in P.tolist()], [tuple(t) for t in T.tolist()], epsilon=0.0)


def pieces_of(P, T, paint, names, which, box):
    """The pieces in these paints that lie wholly inside the box: the points of each, with its paint's name."""
    lo, hi = np.array(box[0::2]), np.array(box[1::2])
    out = []
    for name in which:
        if name not in names:
            continue
        for piece in planes_fine.pieces_in(P, T, paint, names.index(name))[0]:
            points = np.unique(T[piece])
            if name == "inside" and np.ptp(P[points, 2]) < 0.02:
                continue
            if np.all(P[points] >= lo) and np.all(P[points] <= hi):
                out.append((name, points))
    return out


def glasses_of(P, T, paint, names, box):
    """The glasses of the goggles of the men in the box: the points of each. They wear the paint of the panel's dials, which
    are larger and stay where they are."""
    return [("lens", p) for _, p in pieces_of(P, T, paint, names, ("lens",), box) if len(p) == GLASS[0] and np.ptp(P[p], axis=0).max() < GLASS[1]]


def goes_with_him(P, his):
    """How much of his move each point of a man takes, 0 to 1: all of it, but for his hands and, less and less, his arms."""
    heads = [P[p].mean(axis=0) for n, p in his if n == "goggles"]
    goes = {}
    hands = [p for n, p in his if n == "leather" and np.ptp(P[p], axis=0).max() < 0.13 and heads
             and np.linalg.norm(P[p].mean(axis=0) - np.mean(heads, axis=0)) > 0.16]
    for k, (name, points) in enumerate(his):
        goes[k] = np.ones(len(points))
        if hands and any(points is h for h in hands):
            goes[k][:] = 0.0
        elif hands and name == "suit" and np.ptp(P[points, 1]) < 0.30:      # (an arm or its elbow: his body is wider)
            far = np.min([np.linalg.norm(P[points] - P[h].mean(axis=0), axis=1) for h in hands], axis=0)
            goes[k] = np.clip(far / ARM, 0.0, 1.0)
    return goes


def drawn_in(way, room):
    """How far out a point goes that lay `way` out, with `room` to go: as it was up to KEEP of the room, then ever less,
    never past the room. And how steep that is there."""
    free = KEEP * room
    rest = room - free
    over = np.maximum(way - free, 0.0)
    return np.where(way > free, free + rest * (1.0 - np.exp(-over / rest)), way), np.where(way > free, np.exp(-over / rest), 1.0)


def mend(D, lod, seats):
    """The shape's points and facings with the men of `seats` inside, and what was done, in words."""
    names = D["paint_names"]
    P, F, T, paint = shape(D, lod)
    walls = [names.index(n) for n in WALL if n in names]
    wall = tree_of(P, T[np.isin(paint[T], walls).all(axis=1)])
    said = []
    for box, inboard, down in seats:
        his = pieces_of(P, T, paint, names, WITH_HIM, box) + glasses_of(P, T, paint, names, box)
        body = np.unique(np.concatenate([p for n, p in his if n in ("suit", "vest")]))
        middle = 0.5 * (P[body, 1].min() + P[body, 1].max()) if box[2] * box[3] >= 0 else 0.0
        toward = -math.copysign(inboard, middle) if inboard else 0.0
        goes = goes_with_him(P, his)
        for k, (_, points) in enumerate(his):
            P[points, 1] += goes[k] * toward
            P[points, 2] -= goes[k] * down
        middle += toward
        most = 0.0
        for name, points in his:
            if name not in DRAWN_IN or down:
                continue
            for side in (-1.0, 1.0):
                mine = points[(P[points, 1] - middle) * side > 0.0]
                if not len(mine):
                    continue
                room = np.empty(len(mine))
                # (a seat's back is a board with nothing between its corners: it goes in as far as its narrowest place asks)
                board = [z - P[mine, 2].min() for z in np.arange(P[mine, 2].min(), P[mine, 2].max() + 0.01, 0.02)] if name == "inside" and len(points) <= 24 else None
                for j, i in enumerate(mine):
                    heights = [P[mine, 2].min() + dz for dz in board] if board else [P[i, 2] + dz for dz in NEAR_LEVEL]
                    # (from outside inward: what shuts him in is the outermost, not the deck his shoulders stand through)
                    at = [wall.ray_cast(Vector((P[i, 0], middle + side * REACH, z)), Vector((0.0, -side, 0.0)), REACH)[0] for z in heights]
                    room[j] = min((abs(a[1] - middle) - GAP for a in at if a is not None), default=np.inf)
                way = np.abs(P[mine, 1] - middle)
                if not np.any(way > room):
                    continue
                held = np.isfinite(room)
                mine, way, room = mine[held], way[held], np.maximum(room[held], 0.01)
                new, steep = drawn_in(way, room)
                most = max(most, float((way - new).max()))
                P[mine, 1] = middle + side * new
                F[mine, 1] /= np.maximum(steep, 0.05)
                F[mine] /= np.maximum(np.linalg.norm(F[mine], axis=1), 1e-9)[:, None]
        said.append(", ".join(w for w in ("%.0f cm down" % (100 * down) if down else "", "%.0f cm toward the middle" % (100 * inboard) if inboard else "",
                                          "drawn in by %.0f cm at most" % (100 * most) if most else "") if w) or "as he was")
    return P, F, said


def sphere(n):
    k = np.arange(n) + 0.5
    z = 1 - 2 * k / n
    a = math.pi * (1 + 5 ** 0.5) * k
    r = np.sqrt(1 - z * z)
    return np.stack([r * np.cos(a), r * np.sin(a), z], 1)


def in_the_open(D, lod):
    """The men's triangles that stand in the open (see the module's words): their rows."""
    names = D["paint_names"]
    P, _, T, paint = shape(D, lod)
    man = np.isin(paint[T], [names.index(n) for n in MEN if n in names]).all(axis=1)
    gone = np.isin(paint[T], [names.index(n) for n in ("blur", "blur_tip") if n in names]).any(axis=1)
    tree = tree_of(P, T[~man & ~gone])
    ways = sphere(WAYS)
    spots = np.array([[1 / 3, 1 / 3, 1 / 3], [0.8, 0.1, 0.1], [0.1, 0.8, 0.1], [0.1, 0.1, 0.8]])
    out = []
    for t in np.flatnonzero(man):
        A = P[T[t]]
        n = np.cross(A[1] - A[0], A[2] - A[0])
        size = np.linalg.norm(n)
        if size < 1e-12:
            continue
        n /= size
        mine = [Vector(w) for w in ways[ways @ n > 0.05].tolist()]
        for at in spots @ A + n * LIFT:
            o = Vector(at)
            left = int(SEEN * len(mine)) + 1        # (as many as make him seen: no need to cast the rest)
            for k, w in enumerate(mine):
                if left > len(mine) - k:
                    break
                if tree.ray_cast(o, w)[0] is None:
                    left -= 1
                    if not left:
                        break
            if not left:
                out.append(t)
                break
    return np.array(out, int)


def rounded(old, new):
    """The list of numbers with only those changed that moved (rounded as the files round theirs)."""
    return [o if abs(o - n) < 5e-5 else round(float(n), 4) + 0.0 for o, n in zip(old, new.reshape(-1).tolist())]


ABOUT = " Her crew set inside her skin by Tools/men_inside.py (23 December 2026)."
# (the first run of that day left the glasses of their goggles where they were, 2 to 8 cm off: a file it mended is given
# only their move)
ABOUT_GLASSES = " And their goggles' glasses with them."


def glasses_too(D, lod, seats):
    """The shape's points with the glasses of the men of `seats` moved as the men were, and how many."""
    names = D["paint_names"]
    P, _, T, paint = shape(D, lod)
    n = 0
    for box, inboard, down in seats:
        its = glasses_of(P, T, paint, names, box) if inboard or down else []
        for _, points in its:
            P[points, 1] -= math.copysign(inboard, box[2] + box[3]) if inboard else 0.0
            P[points, 2] -= down
        n += len(its)
    return P, n


def mend_files(models, names, log=print):
    ok = True
    for name in names:
        path = os.path.join(models, name + ".json")
        text = open(path).read()
        D = json.loads(text)
        if ABOUT in D["about"]:
            moved = {lod: glasses_too(D, lod, SEATS[name]) for lod in ("near", "far")}
            if ABOUT_GLASSES in D["about"] or not any(n for _, n in moved.values()):
                log("  %s.json: as it is (mended before)" % name)
                continue
            for lod, (P, n) in moved.items():
                N = D[lod]
                if n:
                    N["points"] = rounded(N["points"], P)
                    text = planes_fine.put(text, lod, N)
                log("  %s.json %s: %d glasses of their goggles moved with them" % (name, lod, n))
            text = planes_fine.put_string(text, "about", D["about"] + ABOUT_GLASSES)
            with open(path + ".tmp", "w") as f:
                f.write(text)
            os.replace(path + ".tmp", path)
            continue
        text = planes_fine.strip_shade(text)
        for lod in ("near", "far"):
            N = json.loads(text)[lod]
            P, F, said = mend(D, lod, SEATS[name])
            N["points"], N["facings"] = rounded(N["points"], P), rounded(N["facings"], F)
            text = planes_fine.put(text, lod, N)
            log("  %s.json %s: %s" % (name, lod, "; ".join(said)))
        text = planes_fine.put_string(text, "about", D["about"] + ABOUT + ABOUT_GLASSES)
        Out = json.loads(text)
        for lod in ("near", "far"):
            left = len(in_the_open(Out, lod))
            log("       %s: %d of a man's triangles in the open before, %d after" % (lod, len(in_the_open(D, lod)), left))
            ok = ok and left <= OPEN_AIR.get(name, (0, 0))[lod == "far"]
        with open(path + ".tmp", "w") as f:
            f.write(text)
        os.replace(path + ".tmp", path)
    return ok


def check_files(models, names, log=print):
    ok = True
    for name in names:
        D = json.load(open(os.path.join(models, name + ".json")))
        if D.get("kind") != "aircraft" or "skin" not in D.get("paint_names", []):
            continue
        for lod in ("near", "far"):
            seen, most = len(in_the_open(D, lod)), OPEN_AIR.get(name, (0, 0))[lod == "far"]
            ok = ok and seen <= most
            if seen or lod == "near":
                log("  %s %s.json %s: %d of a man's triangles in the open%s" % ("ok  " if seen <= most else "FAIL", name, lod, seen,
                                                                               " (%d by rights)" % most if most else ""))
    return ok


def main(argv):
    if "--" in argv:
        argv = argv[argv.index("--") + 1:]
    only = [a[len("--only="):] for a in argv if a.startswith("--only=")]
    argv = [a for a in argv if not a.startswith("--only=")]
    if len(argv) == 2 and argv[0] == "--check":
        every = [f[:-len(".json")] for f in sorted(os.listdir(argv[1])) if f.endswith(".json") and os.path.getsize(os.path.join(argv[1], f)) > 50000]
        return 0 if check_files(argv[1], only or every) else 1
    if len(argv) == 1 and not argv[0].startswith("--") and all(n in SEATS for n in only):
        return 0 if mend_files(argv[0], only or list(SEATS)) else 1
    print(__doc__)
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
