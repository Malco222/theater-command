"""A man at every gun (Brian, 26 November 2026: every gun position on an aircraft is manned). The finer B-17 drew nobody
at her two cheek guns or her radio room gun, and the finer He 111 nobody at her belly gondola's guns. This puts in the one
of them who can be seen, the B-17's navigator; the other two are made here and shelved (SHELVED, below, says why):

    python plane_crew.py Content/Models [--only=B17Fine]       write the men (Python with the bpy module: the shade needs it)
    python plane_crew.py --check Content/Models                change nothing; fail if a file is not what this writes
                                                               (without bpy: all but the new men's shade is checked)
    python plane_crew.py --turn-base Content/Models            (done once, 22 December 2026) the B-17 without these men, her
                                                               own men turned right side out and her shade taken off: bake
                                                               that with Tools/plane_shade.py, set BASE to what
    python plane_crew.py --base-sha Content/Models             says of it, and write the men

Run after Tools/planes_fine.py and Tools/plane_shade.py, which know nothing of these men; run it twice and the file is the same.

- Each man is a copy of one already in the same file, point for point (his paints, his detail): the head, trunk, boots and
  gloves are moved and turned whole; an arm or a leg is bent at its elbow or knee to reach the new gun or the floor, no
  bone longer or shorter. His gun's grips are his too (the part of the gun behind the skin, which these guns lacked).
  B-17: the navigator, the seated bombardier's copy, on a seat behind him, turned to the starboard cheek gun (one man has
  two cheek guns: he serves one at a time); the radio operator, a waist gunner's copy, facing aft with his head up under the
  hatch's glass. He 111: the belly gunner, the prone nose gunner's copy, lying in the gondola with his head to the rear gun.
- Append only: his points are the last of the near shape's lists and his triangles its last, so no index of the file as it
  was moves and every number that was there is there still. The far shape is left alone: it draws no man at a side or upper
  hand-held gun (it leaves out the waist gunners too).
- His corner shade is worked out as Tools/plane_shade.py works it out, for his points alone; the points already there keep
  the shade they have. So do not run plane_shade.py over a crewed file: it would shade her other points again (the pinned
  base below then fails, here and in --check).
- The finer B-17's finish (Content/Data/AirSkin/B17Fine-sheen.json, one gloss and metal a point): his points get what the
  same paint has on her other men and guns; `base_sha256` and `base_fnv64` are her file's again (less its shade lists).

- The backs of the heads (22 December 2026; Brian of a gunner seen from behind: "the gunners helmet isnt attached to this
  head"). Every man of the modeller's is a face, a neck and a helmet that is a shell with nothing in it, and every one was
  laid inside out. The other files are mended by Tools/planes_fine.py; this one here, with its functions. Her base's men
  are turned right side out and the base baked anew (--turn-base, above: the bake gives every other point of hers the
  shade it had, to the number, and her men the shade of men seen from outside, where it had been the darkest the bake
  goes). Then, after the navigator, the back of a head is laid into each of her nine helmets (his too), their points the
  last of all, shaded as his are and finished as her helmets are.

What a file is without these men and heads is pinned by its sha256 (BASE): the file as it is is cut back to that and they are laid anew.
"""
import hashlib
import json
import math
import os
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import planes_fine  # noqa: E402  (men_right_side_out, backs_of_heads, MODELLED)

# (each file as it is without these men: its near shape's points and triangles, and the whole file's sha256. The B-17's
# since 22 December 2026 with her own men right side out, BASE_INSIDE_OUT below being hers of before)
BASE = {
    "B17Fine": (143899, 142896, "87ad7874fd4fbe84d75267f54bfd33cd863a0a08ae2ab02ef5867bcc0b86f95a"),
    "He111Fine": (76736, 76593, "925885c3782751fb8955235866e91d3bedb79a0200747c8f361df3f2accc557c"),
}
LISTS = ("paints", "blend", "soot", "wear", "part")
UP = np.array((0.0, 0.0, 1.0))


def dump(D):
    return json.dumps(D, separators=(",", ":"), ensure_ascii=False)


def unit(v):
    v = np.asarray(v, float)
    return v / np.linalg.norm(v)


def about(axis, degrees):
    x, y, z = unit(axis)
    c, s = math.cos(math.radians(degrees)), math.sin(math.radians(degrees))
    K = np.array(((0, -z, y), (z, 0, -x), (-y, x, 0)))
    return np.eye(3) + s * K + (1 - c) * K @ K


def swing(a, b):
    """The least turn that takes direction a to direction b."""
    a, b = unit(a), unit(b)
    v, c = np.cross(a, b), float(a @ b)
    if np.linalg.norm(v) < 1e-9:
        return np.eye(3) if c > 0 else about(np.cross(a, UP if abs(a[2]) < 0.9 else (1.0, 0.0, 0.0)), 180)
    return about(v, math.degrees(math.atan2(np.linalg.norm(v), c)))


class Man:
    """Pieces of the near shape, each a run of its points, moved and gathered as one man."""

    def __init__(self, near):
        self.M = near
        self.P = np.array(near["points"], float).reshape(-1, 3)
        self.N = np.array(near["facings"], float).reshape(-1, 3)
        self.runs = []

    def mid(self, a, b):
        """The middle of points a to b (b not included)."""
        return self.P[a:b].mean(axis=0)

    def put(self, a, b, turn, from_, to, part=None):
        """Points a to b turned about `from_`, which goes to `to`."""
        P = (self.P[a:b] - from_) @ turn.T + to
        self.runs.append((a, b, P, self.N[a:b] @ turn.T, part))

    def rod(self, a, b, turn, j0, j1, to0, to1, part=None):
        """A limb's bone from joint j0 to j1, carried to to0 and to1 (as long as it was)."""
        R = swing(turn @ (j1 - j0), to1 - to0) @ turn
        self.put(a, b, R, j0, to0, part)
        return R

    @staticmethod
    def bend(a, c, first, second, toward):
        """The middle joint between a and c, bones `first` and `second` long, bent toward `toward`."""
        d = float(np.linalg.norm(c - a))
        assert abs(first - second) < d < first + second, "out of reach: %.3f m for bones of %.3f and %.3f" % (d, first, second)
        along = (c - a) / d
        x = (d * d + first * first - second * second) / (2 * d)
        side = np.asarray(toward, float) - (np.asarray(toward, float) @ along) * along
        return a + along * x + unit(side) * math.sqrt(max(first * first - x * x, 0.0))

    def arm(self, a, turn, shoulder, hand, toward, grip, body, gun):
        """An arm's 192 points from a: upper arm 38, elbow 58, forearm 38, glove 58. The glove goes to `hand`, turned by
        `grip`; the forearm and glove belong to the gun's part, as every gunner's in these files."""
        S, E, H = self.mid(a + 18, a + 28), self.mid(a + 38, a + 96), self.mid(a + 134, a + 192)
        elbow = self.bend(shoulder, hand, np.linalg.norm(E - S), np.linalg.norm(H - E), toward)
        R = self.rod(a, a + 38, turn, S, E, shoulder, elbow, body)
        self.put(a + 38, a + 96, R, E, elbow, body)
        self.rod(a + 96, a + 134, turn, E, H, elbow, hand, gun)
        self.put(a + 134, a + 192, grip, H, hand, gun)

    def leg(self, a, boot, turn, hip, ankle, toward, foot):
        """A leg's 126 points from a (thigh 34, knee 58, shin 34) and its boot's after them, the boot turned by `foot`."""
        H, K, A = self.mid(a + 16, a + 25), self.mid(a + 34, a + 92), self.mid(a + 117, a + 126)
        knee = self.bend(hip, ankle, np.linalg.norm(K - H), np.linalg.norm(A - K), toward)
        R = self.rod(a, a + 34, turn, H, K, hip, knee)
        self.put(a + 34, a + 92, R, K, knee)
        self.rod(a + 92, a + 126, turn, K, A, knee, ankle)
        self.put(a + 126, a + 126 + boot, foot, A, ankle)

    def add_to(self, near):
        """His points after the shape's last and his triangles after its last."""
        T = np.array(near["triangles"], int).reshape(-1, 3)
        for a, b, P, N, part in self.runs:
            first = len(near["paints"])
            near["points"] += [round(float(v), 3) for v in P.ravel()]
            near["facings"] += [round(float(v), 2) + 0.0 for v in N.ravel()]
            for k in LISTS:
                near[k] += near[k][a:b] if k != "part" or part is None else [part] * (b - a)
            whole = ((T >= a) & (T < b)).all(axis=1)
            assert (whole == ((T >= a) & (T < b)).any(axis=1)).all(), "points %d to %d no whole piece" % (a, b)
            near["triangles"] += [int(v) for v in (T[whole] - a + first).ravel()]


def part_of(D, name):
    return [p["name"] for p in D["parts"]].index(name)


def gun_line(D, name):
    s = next(s for s in D["sockets"] if s["name"] == name)
    return np.array(s["at"], float), unit(s["facing"])


def frame(ahead):
    """A gun's own axes: ahead, to its side (level), up."""
    side = unit(np.cross(UP, ahead))
    return np.array((ahead, side, np.cross(ahead, side))).T


def navigator(D):
    """The B-17's navigator at the starboard cheek gun: the bombardier's copy (points 36273 to 39719, less the floor he
    sits over and his bombsight) with his seat, sat up 20 degrees; the grips a waist gunner's."""
    m = Man(D["near"])
    gun = part_of(D, "flexgun.1")
    muzzle, ahead = gun_line(D, "turret.7")
    was_muzzle, was_ahead = gun_line(D, "turret.10")
    G = frame(ahead) @ frame(was_ahead).T
    back = NAV_GRIPS                                       # (the grips so far behind the muzzle; the waist gun's are 1.595 m)
    waist = was_muzzle - was_ahead * 1.595
    grips = muzzle - ahead * back
    m.put(52324, 52422, G, waist, grips, gun)
    yaw = about(UP, math.degrees(math.atan2(ahead[1], ahead[0])))
    hip, sits = np.array((7.155, 0.0, -0.10)), np.array(NAV_SITS)
    up = yaw @ about((0.0, 1.0, 0.0), -NAV_UP)
    body = [(36273, 38412), (38434, 38506)]                # (head, neck, chest; belly)
    for a, b in body:
        m.put(a, b, up, hip, sits)
    m.put(38506, 38640, yaw, hip, sits)                    # (hips, seat and its post)
    m.put(38640, 38860, yaw, hip, sits)                    # (his legs, as he sat)
    m.put(38860, 39080, yaw, hip, sits)
    for a, was in ((39336, 52422), (39528, 52614)):
        S = m.mid(a + 18, a + 28)
        hand = G @ (m.mid(was + 134, was + 192) - waist) + grips
        shoulder = up @ (S - hip) + sits
        side = yaw @ np.array((0.0, math.copysign(1.0, S[1]), 0.0))
        m.arm(a, up, shoulder, hand, side * 0.7 - UP, yaw, None, gun)
    return m


def radio_operator(D):
    """The B-17's radio operator at the radio room's upper gun, facing aft: the port waist gunner's copy (points 49947 to
    52805, less his gun's post and its ammunition box), his head up under the hatch's glass."""
    m = Man(D["near"])
    gun = part_of(D, "flexgun.5")
    muzzle, ahead = gun_line(D, "turret.11")
    was_muzzle, was_ahead = gun_line(D, "turret.10")
    G = frame(ahead) @ frame(was_ahead).T
    waist = was_muzzle - was_ahead * 1.595
    grips = muzzle - ahead * RADIO_GRIPS
    m.put(52358, 52422, G, waist, grips, gun)              # (the grips alone: the gun's own end meets them)
    yaw = about(UP, math.degrees(math.atan2(0.0, -1.0) - math.atan2(was_ahead[1], was_ahead[0])))
    head, now = m.mid(49947, 51510), np.array(RADIO_HEAD)
    for a, b in ((49947, 51676), (51738, 51884)):
        m.put(a, b, yaw, head, now)
    for a in (51884, 52104):
        hip, ankle = (yaw @ (m.mid(a + i, a + j) - head) + now for i, j in ((16, 25), (117, 126)))
        m.leg(a, 94, yaw, hip, ankle + UP * RADIO_KNEES, (-1.0, 0.0, 0.0), yaw)
    for a in (52422, 52614):
        shoulder = yaw @ (m.mid(a + 18, a + 28) - head) + now
        hand = G @ (m.mid(a + 134, a + 192) - waist) + grips
        m.arm(a, yaw, shoulder, hand, (0.3, math.copysign(0.8, shoulder[1]), -1.0), G, None, gun)
    return m


def belly_gunner(D):
    """The He 111's belly gunner lying in the gondola, his head to the rear gun: the prone nose gunner's copy (points 30973
    to 34071, less the glazed nose's couch and his breathing hose), his head lower between his shoulders and his knees a
    little apart, for the gondola is low."""
    m = Man(D["near"])
    gun = part_of(D, "flexgun.3")
    muzzle, ahead = gun_line(D, "turret.3")
    was_muzzle, was_ahead = gun_line(D, "turret.1")
    G = frame(ahead) @ frame(was_ahead).T
    old = was_muzzle - was_ahead * 0.987
    grips = muzzle - ahead * BELLY_GRIPS
    m.put(33580, 33688, G, old, grips, gun)
    turn = about(UP, 180)
    chest, now = np.array((6.26, 0.10, -0.25)), np.array(BELLY_CHEST)
    m.put(30973, 32422, turn @ about((0.0, 1.0, 0.0), BELLY_NOD), m.mid(30973, 32422), np.array(BELLY_HEAD))
    neck = m.mid(32734, 32826)
    m.put(32734, 32826, turn @ about((0.0, 1.0, 0.0), BELLY_NECK), neck, 0.5 * (np.array(BELLY_HEAD) + now) + np.array((0.02, 0.0, 0.0)))
    for a, b in ((32826, 32898), (32922, 33140), (33480, 33522)):
        m.put(a, b, turn, chest, now)
    for a in (33140, 33310):
        hip, ankle = (turn @ (m.mid(a + i, a + j) - chest) + now for i, j in ((16, 25), (117, 126)))
        side = math.copysign(1.0, hip[1])
        m.leg(a, 44, turn, hip, np.array((ankle[0] - BELLY_KNEES, side * BELLY_FEET, ankle[2] + BELLY_ANKLES)), (0.0, side, 0.0), turn)
    for a in (33688, 33880):
        shoulder = turn @ (m.mid(a + 18, a + 28) - chest) + now
        hand = G @ (m.mid(a + 134, a + 192) - old) + grips
        m.arm(a, turn, shoulder, hand, (BELLY_ELBOWS[0], math.copysign(BELLY_ELBOWS[1], shoulder[1]), BELLY_ELBOWS[2]), G, None, gun)
    return m


# (where each man is: metres in the file's axes, x forward, y to starboard, z up; degrees)
BELLY_ELBOWS, BELLY_ANKLES = (0.0, 1.0, -0.8), 0.035
NAV_GRIPS, NAV_SITS, NAV_UP = 1.15, (6.30, 0.0, -0.10), 20
RADIO_GRIPS, RADIO_HEAD, RADIO_KNEES = 1.08, (-0.95, 0.0, 1.33), 0.05
BELLY_GRIPS, BELLY_CHEST, BELLY_HEAD, BELLY_NOD, BELLY_NECK, BELLY_KNEES, BELLY_FEET = 0.93, (-0.76, 0.0, -1.17), (-1.01, 0.0, -1.115), 0, 55, 0.15, 0.07
MEN = {"B17Fine": (navigator,)}
# (made and fitted, but not laid: neither can be shown as a man yet, so neither is paid for. Under the glass of the B-17's
# radio hatch her skin is whole, 0.25 m down, and the operator shows as a head and two gloves lying on it; the He 111's
# gondola windows are glass laid on whole skin, and nothing of her belly gunner shows from anywhere. Each goes into MEN
# once the modeller has opened the skin behind that glass; the pins named in AIR-SCENE.md item 109 move with them)
SHELVED = {"B17Fine": (radio_operator,), "He111Fine": (belly_gunner,)}


def cut_back(D, name):
    """The file's data without these men."""
    points, triangles, _ = BASE[name]
    near = D["near"]
    for k in near:
        near[k] = near[k][:3 * points if k in ("points", "facings") else 3 * triangles if k == "triangles" else points]
    return D


def shade_of(D, first):
    """The corner shade of the near shape's points from `first` on, by Tools/plane_shade.py's own rays and numbers."""
    import plane_shade as ps
    M, names = D["near"], D["paint_names"]
    P, N, T, pa, part = ps.arrays(M)
    spin = [k for k, p in enumerate(D["parts"]) if p.get("kind") == "spin" or p.get("name") == "bombs"]
    clear = [k for k, n in enumerate(names) if n in ps.CLEAR]
    skip = [k for k, n in enumerate(names) if n in ps.NO_SHADE]
    casts = ~(np.isin(part, spin)[T].any(1) | np.isin(pa[T[:, 0]], clear))
    reach = min(max(ps.REACH_OF_SPAN * float(D["span"]), ps.REACH_LO), ps.REACH_HI)
    tree = ps.BVHTree.FromPolygons([tuple(p) for p in P.tolist()], [tuple(t) for t in T[casts].tolist()], epsilon=0.0)
    ps._JOB.update(tree=tree, P=P, N=N, reach=reach, D=ps.ray_dirs(ps.RAYS))
    rows = np.arange(first, len(P))
    occ = ps._occlude(rows)
    _, inv = np.unique(np.round(P[rows] / 0.001).astype(np.int64), axis=0, return_inverse=True)
    inv = inv.ravel()
    occ = (np.bincount(inv, occ) / np.bincount(inv))[inv]
    k = np.array([ps.K_OF.get(names[p], ps.K_OF["default"]) for p in pa[rows]])
    s = 1.0 - k * np.clip((occ - ps.OCC0) / (ps.OCC1 - ps.OCC0), 0.0, 1.0) ** ps.RAMP
    s[np.isin(pa[rows], skip)] = 1.0
    return json.loads(ps.numbers(np.clip(s, ps.LO, 1.0)))


def crewed(text, name):
    """The file's text with its men and the backs of their heads (their shade not yet laid)."""
    D = cut_back(json.loads(text), name)
    digest = hashlib.sha256(dump(D).encode()).hexdigest()
    assert digest == BASE[name][2], "%s without these men is not the file they were made for (sha256 %s)" % (name, digest)
    said = []
    # (each man copied from the file as it was, laid after the one before)
    for make in MEN[name]:
        p, t = len(D["near"]["paints"]), len(D["near"]["triangles"]) // 3
        make(D).add_to(D["near"])
        said.append("%s: %d points, %d triangles" % (make.__name__.replace("_", " "), len(D["near"]["paints"]) - p, len(D["near"]["triangles"]) // 3 - t))
    # (then the back of every head, the new men's too: the last points of all)
    shade = D["near"].pop("shade")
    D["near"], heads = planes_fine.backs_of_heads(D, planes_fine.MODELLED[name])
    D["near"]["shade"] = shade
    said.append(heads)
    return D, said


# (the finer B-17 without these men as she was until 22 December 2026, her own men inside out: what --turn-base starts from)
BASE_INSIDE_OUT = {"B17Fine": "c3898bf298b20c9e59875979f585cc2f681df50ad313de3a0c5ef788d57bb8fa"}


def turn_base(text, name):
    """The file without these men, its own men turned right side out and its shade taken off (to be baked anew)."""
    D = cut_back(json.loads(text), name)
    digest = hashlib.sha256(dump(D).encode()).hexdigest()
    assert digest == BASE_INSIDE_OUT[name], "%s without these men is not the base of before (sha256 %s)" % (name, digest)
    for lod in ("near", "far"):
        del D[lod]["shade"]
    D["near"], said = planes_fine.men_right_side_out(D)
    return dump(D), said


def fnv(data):
    h = 0xCBF29CE484222325
    for b in data:
        h = ((h ^ b) * 0x100000001B3) & 0xFFFFFFFFFFFFFFFF
    return h


def sheen(text, D, name):
    """Her finish with the new points': each the gloss and metal its paint has on her other men and their guns."""
    S = json.loads(text)
    points = BASE[name][0]
    paints = D["near"]["paints"]
    men = np.r_[36273:38412, 38434:39720, 49947:52806]
    of = {}
    for k in ("gloss", "metal"):
        S["near"][k] = S["near"][k][:points]
        for i in men:
            of.setdefault((k, paints[i]), {}).setdefault(S["near"][k][i], []).append(i)
        S["near"][k] += [max(of[(k, p)], key=lambda v: len(of[(k, p)][v])) for p in paints[points:]]
    assert all(len(v) == 1 for v in of.values()), "a paint with two finishes on her men"
    bare = json.loads(dump(D))
    for lod in ("near", "far"):
        del bare[lod]["shade"]
    data = dump(bare).encode()
    S["base_sha256"], S["base_fnv64"] = hashlib.sha256(data).hexdigest(), "%016x" % fnv(data)
    return json.dumps(S, separators=(",", ":"), ensure_ascii=False) + text[len(text.rstrip()):]


def main(argv):
    check = "--check" in argv
    only = [a[len("--only="):] for a in argv if a.startswith("--only=")]
    folders = [a for a in argv if not a.startswith("--")]
    if len(folders) != 1 or not all(n in MEN for n in only):
        print(__doc__)
        return 2
    if "--turn-base" in argv or "--base-sha" in argv:
        for name in only or BASE_INSIDE_OUT:
            path = os.path.join(folders[0], name + ".json")
            text = open(path).read()
            if "--base-sha" in argv:
                D = json.loads(text)
                print("  %s: (%d, %d, \"%s\")" % (name, len(D["near"]["paints"]), len(D["near"]["triangles"]) // 3, hashlib.sha256(dump(D).encode()).hexdigest()))
                continue
            text, said = turn_base(text, name)
            with open(path + ".tmp", "w") as f:
                f.write(text)
            os.replace(path + ".tmp", path)
            print("  %s: without these men, %s; her shade taken off (bake it now: Tools/plane_shade.py)" % (name, said))
        return 0
    try:
        import bpy  # noqa: F401
        rays = True
    except ImportError:
        rays = False
        if not check:
            print("the shade needs Python with the bpy module")
            return 2
    ok = True
    for name in only or MEN:
        path = os.path.join(folders[0], name + ".json")
        was = open(path).read()
        D, said = crewed(was, name)
        first = BASE[name][0]
        theirs = json.loads(was)["near"]["shade"][first:]
        D["near"]["shade"] += shade_of(D, first) if rays else theirs
        whole = len(D["near"]["shade"]) == len(D["near"]["paints"])
        files = [(path, was, dump(D))]
        finish = os.path.join(folders[0], "..", "Data", "AirSkin", name + "-sheen.json")
        if os.path.exists(finish) and whole:
            text = open(finish).read()
            files.append((finish, text, sheen(text, D, name)))
        for p, a, b in files:
            same = a == b and whole
            if check:
                ok = ok and same
                print("  %s %s: %s%s" % ("ok  " if same else "FAIL", os.path.basename(p), "; ".join(said), "" if rays else " (the new men's shade not worked out again: no bpy)"))
            else:
                if not same:
                    with open(p + ".tmp", "w") as f:
                        f.write(b)
                    os.replace(p + ".tmp", p)
                print("  %s: %s%s" % (os.path.basename(p), "; ".join(said), " (as it was)" if same else ""))
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
