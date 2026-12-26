"""Which points of a finer ship's near form belong to each of her light guns, so that the game can turn and lift them (the
owner, 25 December 2026: "how about the machine gun fire from the ships"). Until then every light gun stood as it was built.

    python gunmounts.py <Content/Models/Ships/Fine> <out folder> <name,name,...|all> [--files=<folder>]

builds each ship again as fineships.py does, up to her points and no further, and notes which of them the light guns'
makers (shipfit.py: oerlikon, bofors, type96, flak) lay down: what turns with the mounting (its house, its seats, the men
about it) and what is lifted besides (the guns). A ship whose finished file lies in --files (the ten named ships: they
have no maker here) is read from that, by its parts: a light gun's socket on a part "<mounting>.guns". The game's own
packed mesh keeps its points in another order and has more of them (they are cut finer for their shade), so each of its
pieces takes the word of the points it lies on. A gun that stands otherwise in the game's file than her maker has it now,
and one on a turret's roof, which turns with that, is left as it is. Writes <out>/<name>.json (the game's: Content/Models/Ships/Mounts):

    near     how many points the near form has that this was read off
    mounts   a list: n (the N of her socket "aa.N"), at (the middle of the trunnions, metres: forward, right, up), axis
             (what the mounting turns about: forward, right), bearing and lift (how it was built, degrees: round to
             starboard, and up), long (from the trunnions to the muzzles),
             sill (the least it may be lifted, degrees, every ten degrees round from there to starboard, so that its barrels
             come to nothing of hers; 90: not that way at all), turns and lifts (runs of the form's points: the first, how many)
    second   the same of the guns of her second battery (26 December 2026: "make sure all cannons can move around and shoot in
             a realistic range of motion"), the bigger guns along her sides, whose sockets are "muzzle.sec.<gun>.<barrel>":
             gun (their name, "P1"), mm (their calibre), apart (from one barrel to the next, metres), most (the highest they
             are lifted). They turn no further than their maker's own limits, and their sill keeps their shells clear of her
             as well as their barrels. No ship without them has the word.
"""
import json
import math
import os
import struct
import sys
import time
import zlib
from collections import Counter

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

import bpy  # noqa: E402,F401  (mathutils comes with it)
import numpy as np  # noqa: E402
from mathutils import Matrix, Vector  # noqa: E402
from mathutils.bvhtree import BVHTree  # noqa: E402
from mathutils.kdtree import KDTree  # noqa: E402

import rigid  # noqa: E402
import shipfit as fit  # noqa: E402

STILL, TURNS, LIFTS = 0, 1, 2
# The lifts a way round is tried at, from the highest down, and what stands for one that is not free even then.
LIFTED, BARRED = (75, 60, 45, 35, 25, 20, 15, 10, 5, 0, -5), 90
# The second batteries' calibres, millimetres: 127 for a ship not named; and her guns shut in casemates where they are others.
SECOND = {"Battleship_FRA": 130, "Battleship_GER": 150, "Battleship_ITA": 152, "Battleship_UK": 133, "Carrier": 114, "Cruiser_FRA": 90,
          "Cruiser_GER": 105, "Cruiser_ITA": 100, "Cruiser_UK": 102, "Akagi": 120}
SHUT_IN = {"Akagi": 200, "Battleship_SOV": 120, "Kaga": 200}


class Watch:
    """Notes, while a ship is built, which mounting is being laid and which of its frames the pieces hang on."""

    def __init__(self):
        self.mounts, self.now, self.men, self.frame, self.tags = [], None, 0, None, []

    def on(self):
        for name in ("oerlikon", "bofors", "type96", "flak"):
            setattr(fit, name, self.maker(name, getattr(fit, name)))
        fit.man = self.figure(fit.man)
        fit.aa_socket = self.numbered(fit.aa_socket)
        fit.Frame.sub = self.hung(fit.Frame.sub)
        for name in ("_put", "rod", "lathe", "disc", "ball", "pipe", "plate", "loft", "slab"):
            setattr(fit.Frame, name, self.laid(getattr(fit.Frame, name)))
        rigid.Model.add = self.adds(rigid.Model.add)

    def maker(self, name, make):
        def made(yard, x, y, z, bearing=0.0, *a, **k):
            was, self.now = self.now, {"kind": name, "axis": Vector((x, y, z)), "bearing": bearing, "ring": k.get("ammo_ring") or 0.0, "n": 0}
            self.mounts.append(self.now)
            try:
                return make(yard, x, y, z, bearing, *a, **k)
            finally:
                self.now = was
        return made

    def figure(self, man):
        def stands(*a, **k):
            self.men += 1
            try:
                return man(*a, **k)
            finally:
                self.men -= 1
        return stands

    def numbered(self, socket):
        def given(yard, p, d, part=None):
            socket(yard, p, d, part)
            if self.now is not None:
                self.now["n"] = int(yard.m.sockets[-1]["name"].split(".")[1])
                self.now["muzzle"], self.now["way"] = Vector(p), Vector(d)
        return given

    def hung(self, sub):
        def frame(F, at, yaw=0.0, pitch=0.0, roll=0.0):
            G = sub(F, at, yaw, pitch, roll)
            # (the guns' own frame is the one that stands over the mounting's middle at the trunnions' height)
            cradle = self.now is not None and not self.men and not yaw and abs(at[0]) + abs(at[1]) < 1e-6 and at[2] > .9 and not getattr(F, "lifts", False)
            G.lifts = getattr(F, "lifts", False) or cradle
            if cradle and "at" not in self.now:
                self.now["at"], self.now["lift"] = Vector(G.o), pitch
            return G
        return frame

    def laid(self, piece):
        def put(F, *a, **k):
            was, self.frame = self.frame, F
            try:
                return piece(F, *a, **k)
            finally:
                self.frame = was
        return put

    def adds(self, add):
        def added(m, verts, *a, **k):
            base = len(m.verts)
            add(m, verts, *a, **k)
            if self.now is None:
                return
            what = LIFTS if getattr(self.frame, "lifts", False) and not self.men else TURNS
            vs = m.verts[base:]
            if self.now["ring"] and what == TURNS and not self.men:
                mid = sum(vs, Vector()) / len(vs) - self.now["axis"]
                if math.hypot(mid.x, mid.y) > self.now["ring"] - .45:
                    return                                   # (the clips along the tub's wall stay where they are)
            self.tags.append((base, len(m.verts), len(self.mounts) - 1, what))
        return added


def read_shp(path):
    """A packed form: points (metres, her own frame), group a point, triangles."""
    raw = open(path, "rb").read()
    assert raw[:4] == b"SHP1", path
    d = zlib.decompress(raw[8:])
    points, triangles, _ = struct.unpack_from("<3I", d, 0)
    box = struct.unpack_from("<6f", d, 12)
    at, o = [], 36
    for k in range(3):
        q = np.cumsum(np.frombuffer(d, "<u2", points, o).astype(np.uint32)) & 0xFFFF
        at.append(box[k] + q / 65535.0 * box[3 + k])
        o += 2 * points
    o += 3 * points + 5 * points
    group = np.frombuffer(d, "u1", points, o)
    o += points
    corners, seen, n, shift, value = [], -1, 0, 0, 0
    for b in d[o:]:
        value |= (b & 127) << shift
        if b & 128:
            shift += 7
            continue
        c = seen + 1 - value
        seen = max(seen, c)
        corners.append(c)
        value = shift = 0
        n += 1
        if n == triangles * 3:
            break
    return np.stack(at, 1), group, np.array(corners, dtype=np.int64).reshape(-1, 3)


def pieces_of(at, tri):
    """The number of the piece each point is on: what hangs together by triangles, or by points in one place."""
    n = len(at)
    root = np.arange(n)
    _, same = np.unique(np.round(at / .002).astype(np.int64), axis=0, return_inverse=True)
    same = same.ravel()
    first = np.full(same.max() + 1, n)
    np.minimum.at(first, same, np.arange(n))
    a = np.concatenate([tri[:, 0], tri[:, 1], np.arange(n)])
    b = np.concatenate([tri[:, 1], tri[:, 2], first[same]])
    while True:                                              # (least label over every edge, and halving the way there)
        ra, rb = root[a], root[b]
        low = np.minimum(ra, rb)
        new = root.copy()
        np.minimum.at(new, ra, low)
        np.minimum.at(new, rb, low)
        new = new[new]
        if (new == root).all():
            return root
        root = new


def runs(which):
    """A row of point numbers as runs (first, how many)."""
    which = np.sort(which)
    if not len(which):
        return []
    cut = np.flatnonzero(np.diff(which) != 1) + 1
    return [[int(q[0]), int(len(q))] for q in np.split(which, cut)]


def sill(mount, tree):
    """The least the barrels may be lifted (degrees) every ten degrees round, from the way they were built on to starboard,
    so that neither there nor any higher do they come to something of hers. BARRED: they may not point that way at all."""
    at, long = mount["at"], (mount["muzzle"] - mount["at"]).length
    out = []
    for turn in range(0, 360, 10):
        low = BARRED
        for lift in LIFTED:
            if not free_way(tree, at, math.radians(mount["bearing"] + turn), math.radians(lift), long):
                break
            low = lift
        out.append(low)
    return out


def free_way(tree, at, bearing, lift, long, clear=.45):
    way = Vector((math.cos(bearing) * math.cos(lift), math.sin(bearing) * math.cos(lift), math.sin(lift)))
    # (a barrel's length and a hand's breadth past the muzzle, and a hand's breadth round it; clear: what it stands in to here)
    if tree.ray_cast(at + way * clear, way, long + .15 - clear)[0] is not None:
        return False
    return all(tree.find_nearest(at + way * (clear + (long - clear) * k / 5.0), .1)[0] is None for k in range(6))


def shell_way(tree, muzzle, way):
    """Whether a shell that leaves there goes clear of everything of hers."""
    return tree.ray_cast(muzzle + way * .3, way, 120.0)[0] is None


def second_sill(mount, tree):
    """The same for a mounting of the second battery, each of its barrels and the shells that leave it, within its limits."""
    out = []
    for turn in range(0, 360, 10):
        low, off = BARRED, (turn + 180) % 360 - 180
        round_ = Matrix.Rotation(math.radians(turn), 3, "Z")             # (sideways is to starboard here: plus is clockwise from above)
        bearing = math.radians(mount["bearing"] + turn)
        for lift in LIFTED:
            if not mount["least"] <= off <= mount["most"] or lift > mount["high"] + 4 or lift < mount["low"]:
                continue
            way = Vector((math.cos(bearing) * math.cos(math.radians(lift)), math.sin(bearing) * math.cos(math.radians(lift)), math.sin(math.radians(lift))))
            froms = [mount["axis"] + round_ @ (g - mount["axis"]) for g in mount["guns"]]
            if not all(free_way(tree, g, bearing, math.radians(lift), mount["long"], mount["clear"]) and shell_way(tree, g + way * mount["long"], way) for g in froms):
                break
            low = lift
        out.append(low)
    return out


def second(name, parts, sockets, flip):
    """The mountings of her second battery off a model's parts, and what the points of each part do: {part: (mounting, what)}.
    flip: the model counts sideways to port."""
    over = (lambda v: Vector((v[0], -v[1], v[2]))) if flip else Vector
    of = (lambda p, k: p[k]) if isinstance(parts[0], dict) else getattr
    by = {of(p, "name"): (i, p) for i, p in enumerate(parts)}
    mounts, does = [], {}
    for n, (i, p) in by.items():
        if not n.startswith("sec.") or n.count(".") != 1:
            continue
        guns = sorted((q for q in by if q.startswith(n + ".gun.")), key=lambda q: int(q.rsplit(".", 1)[1]))
        out = [next(s for s in sockets if s["name"] == f"muzzle.{n}.{q.rsplit('.', 1)[1]}") for q in guns]
        if not guns:
            continue
        way = over(out[0]["facing"])
        at, muzzle = ([sum((over(v) for v in row), Vector()) / len(row)] for row in ([of(by[q][1], "pivot") for q in guns], [s["at"] for s in out]))
        lift = of(by[guns[0]][1], "limits")
        turn = of(p, "limits")
        shut = turn[1] - turn[0] <= 120                                # (built ahead of abeam or behind it, it turns further one way)
        does[i] = (len(mounts), TURNS)
        does.update({by[q][0]: (len(mounts), LIFTS) for q in guns})
        mounts.append({"kind": "second", "gun": n[4:], "axis": over(of(p, "pivot")), "at": at[0], "muzzle": muzzle[0], "way": way, "guns": [over(of(by[q][1], "pivot")) for q in guns],
                       "bearing": math.degrees(math.atan2(way.y, way.x)), "lift": math.degrees(math.asin(max(-1.0, min(1.0, way.z)))),
                       "long": (muzzle[0] - at[0]).length, "least": turn[0], "most": turn[1], "low": lift[0], "high": min(lift[1], 82),
                       "clear": 1.4 if shut else .45,                       # (a casemate's gun goes out through her side)
                       "mm": 155 if n[4] == "C" else SHUT_IN.get(name, SECOND.get(name, 127)) if shut else SECOND.get(name, 127),
                       "apart": (over(out[1]["at"]) - over(out[0]["at"])).length if len(out) > 1 else 0.0})
    return mounts, does


def built(name, m):
    """A ship as her maker leaves her: (points, each point's (mounting, what it does), the mountings, how many light guns)."""
    says = [(-1, STILL)] * len(m.verts)
    for a, b, mount, what in watch.tags:
        says[a:b] = [(mount, what)] * (b - a)
    more, does = second(name, m.parts, m.sockets, True)
    for f, part in zip(m.faces, m.fpart):
        if part in does:
            for i in f:
                says[i] = (len(watch.mounts) + does[part][0], does[part][1])
    used = {i for f in m.faces for i in f}
    # (her maker counts sideways to port, the game's files to starboard)
    over = lambda v: Vector((v.x, -v.y, v.z))
    mounts = [{**g, "bearing": -g["bearing"], **{k: over(g[k]) for k in ("axis", "at", "muzzle", "way") if k in g}} for g in watch.mounts] + more
    return [(over(m.verts[k]), says[k]) for k in sorted(used)], mounts, sum(1 for s in m.sockets if s["name"].startswith("aa."))


def filed(name, path):
    """The same off a finished file."""
    d = json.load(open(path))
    parts, mounts, does = d["parts"], [], {}
    aa = [s for s in d["sockets"] if s["name"].startswith("aa.")]
    for s in aa:
        p = parts[s["part"]]
        if not p["name"].endswith(".guns"):
            continue
        way = Vector(s["facing"])
        does[p["parent"]], does[s["part"]] = (len(mounts), TURNS), (len(mounts), LIFTS)
        mounts.append({"kind": p["name"].split(".")[0].rstrip("0123456789"), "n": int(s["name"].split(".")[1]), "axis": Vector(parts[p["parent"]]["pivot"]), "at": Vector(p["pivot"]),
                       "bearing": math.degrees(math.atan2(way.y, way.x)), "lift": math.degrees(math.asin(way.z)), "muzzle": Vector(s["at"]), "way": way})
    more, turns = second(name, parts, d["sockets"], False)
    does.update({part: (len(mounts) + k, what) for part, (k, what) in turns.items()})
    mounts += more
    at = d["near"]["points"]
    return [(Vector(at[3 * k:3 * k + 3]), does.get(q, (-1, STILL))) for k, q in enumerate(d["near"]["part"])], mounts, len(aa)


def share(d, which):
    all_round = [v for q in d["mounts"] for v in q["sill"]]
    return sum(1 for v in all_round if which(v)) / max(1, len(all_round))


def ship(name, points, mounts, count, fine, out):
    t = time.time()
    at, group, tri = read_shp(os.path.join(fine, name + ".near.shp"))
    find = KDTree(len(points))
    for k, (p, _) in enumerate(points):
        find.insert(p, k)
    find.balance()
    piece = pieces_of(at, tri)
    # (only what lies within reach of a gun is looked at)
    stands = {s["name"]: Vector(s["at"]) for s in json.load(open(os.path.join(fine, name + ".json")))["sockets"]}
    guns = [(k, g) for k, g in enumerate(mounts) if g.get("n") and "at" in g and (stands[f"aa.{g['n']}"] - g["muzzle"]).length < .1]
    sides = [(k, g) for k, g in enumerate(mounts) if g["kind"] == "second" and any((q - g["muzzle"]).length < max(.15, g["apart"]) for s, q in stands.items() if s.startswith(f"muzzle.sec.{g['gun']}."))]
    near = np.zeros(len(at), dtype=bool)
    for _, g in guns + sides:
        near |= ((at - np.array(g["at"])) ** 2).sum(1) < (81.0 if g["kind"] == "second" else 16.0)
    says = {}
    for i in np.flatnonzero(near):
        # (a barrel may have been made with a side more or less since: two fingers' breadth off will do where nothing is nearer)
        for _, k, far in find.find_range(Vector(at[i]), .006) or [find.find(Vector(at[i]))]:
            if far < .04:
                says.setdefault(int(piece[i]), Counter())[points[k][1]] += 1.0 if far < .006 else .1
    label = {p: c.most_common(1)[0][0] for p, c in says.items()}
    mount_of = np.array([label.get(int(p), (-1, -1)) for p in piece])
    side = {k for k, _ in sides}
    static = [tuple(int(v) for v in f) for f in tri if mount_of[f[0]][0] < 0 or mount_of[f[0]][0] in side]
    pts = [Vector(p) for p in at]
    tree = BVHTree.FromPolygons(pts, static)
    d = {"near": int(len(at)), "mounts": []}
    for k, g in guns:
        mine = mount_of[:, 0] == k
        lifts, turns = np.flatnonzero(mine & (mount_of[:, 1] == LIFTS)), np.flatnonzero(mine & (mount_of[:, 1] == TURNS))
        if group[mine].any():
            continue
        d["mounts"].append({"n": g["n"], "kind": g["kind"], "at": [round(v, 3) for v in g["at"]], "axis": [round(v, 3) for v in g["axis"].xy], "bearing": round(g["bearing"], 2), "lift": round(g["lift"], 2),
                            "long": round((g["muzzle"] - g["at"]).length, 3), "sill": sill(g, tree), "turns": runs(turns), "lifts": runs(lifts)})
    d["mounts"].sort(key=lambda q: q["n"])
    for k, g in sides:
        mine = mount_of[:, 0] == k
        lifts, turns = np.flatnonzero(mine & (mount_of[:, 1] == LIFTS)), np.flatnonzero(mine & (mount_of[:, 1] == TURNS))
        if group[mine].any() or not len(lifts):
            print("  %-16s %s stays as built" % (name, g["gun"]))
            continue
        # (what else of hers lies where it turns: all but itself, the light guns and its neighbours as they were built)
        reach = ((at - np.array(g["at"])) ** 2).sum(1) < 130.0 ** 2
        others = BVHTree.FromPolygons(pts, [tuple(int(v) for v in f) for f in tri if mount_of[f[0]][0] != k and reach[f[0]]])
        d.setdefault("second", []).append({"gun": g["gun"], "mm": g["mm"], "apart": round(g["apart"], 2), "at": [round(v, 3) for v in g["at"]], "axis": [round(v, 3) for v in g["axis"].xy], "bearing": round(g["bearing"], 2),
                                           "lift": round(g["lift"], 2), "most": g["high"], "long": round(g["long"], 3), "sill": second_sill(g, others), "turns": runs(turns), "lifts": runs(lifts)})
    os.makedirs(out, exist_ok=True)
    with open(os.path.join(out, name + ".json"), "w") as f:
        json.dump(d, f, separators=(",", ":"))
    print("  %-16s %2d of %2d light guns turn; %d points, %d runs; %d%% of the ways round are free low down, %d%% not at all; %.0f s" % (
        name, len(d["mounts"]), count, sum(r[1] for q in d["mounts"] for r in q["turns"] + q["lifts"]),
        sum(len(q["turns"]) + len(q["lifts"]) for q in d["mounts"]), round(100 * share(d, lambda v: v <= 5)), round(100 * share(d, lambda v: v > 45)), time.time() - t), flush=True)
    for q in d.get("second", ()):
        free = [t if t < 180 else t - 360 for t, v in zip(range(0, 360, 10), q["sill"]) if v <= 15]
        print("      %-3s %d mm from %4.0f, %s" % (q["gun"], q["mm"], q["bearing"], "low down %d to %d" % (min(free), max(free)) if free else "never low down"))
    return d


watch = Watch()


def main():
    a = [q for q in sys.argv[1:] if not q.startswith("--")]
    files = next((q.split("=", 1)[1] for q in sys.argv[1:] if q.startswith("--files=")), "")
    fine, out, names = a[:3]
    watch.on()
    import fineships
    builders = fineships.fine()
    names = sorted(f[:-9] for f in os.listdir(fine) if f.endswith(".near.shp")) if names == "all" else names.split(",")
    for n in names:
        path = os.path.join(files, n + ".json")
        if n in builders:
            watch.mounts.clear()
            watch.tags.clear()
            ship(n, *built(n, builders[n]().m), fine, out)
        elif files and os.path.exists(path):
            ship(n, *filed(n, path), fine, out)
        else:
            print("  %-16s has neither a maker nor a file here: her guns stand still" % n)


if __name__ == "__main__":
    main()
