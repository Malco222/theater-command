"""Finds the guns that lie through something when they are at rest, and the gun houses that stand through a wall.

    python3 clashcheck.py <file.json> ...

Every gun, gun house and tube bank is taken as the file lays it; whatever of another part passes through it is listed: the
part, its paint, how many faces, one place. (A torpedo turntable let into the deck is meant to be.) `loosecheck.py` finds
what is held by nothing; this finds what stands in the way.
"""
import json
import sys

import bpy  # noqa: F401  (mathutils comes with it)
from mathutils import Vector
from mathutils.bvhtree import BVHTree


def clashes(path):
    D = json.load(open(path))
    n = D["near"]
    P, T, part = n["points"], n["triangles"], n["part"]
    pts = [Vector(P[i:i + 3]) for i in range(0, len(P), 3)]
    names = [p["name"] for p in D["parts"]]
    family = [k.split(".gun")[0] for k in names]
    guns, rest = [], []
    for i in range(0, len(T), 3):
        t = tuple(T[i:i + 3])
        k = part[t[0]]
        house = names[k].split(".")[0] in ("turret", "sec", "tubes") and min(pts[j].z for j in t) > D["parts"][k]["pivot"][2] + .12
        (guns if ".gun" in names[k] or house else rest).append(t)
    out = {}
    for i, j in BVHTree.FromPolygons(pts, guns).overlap(BVHTree.FromPolygons(pts, rest)):
        a, b = part[guns[i][0]], part[rest[j][0]]
        if family[a] == family[b]:
            continue
        o = out.setdefault((names[a], names[b], D["paint_names"][n["paints"][rest[j][0]]]), [0, sum((pts[q] for q in rest[j]), Vector()) / 3])
        o[0] += 1
    return out


if __name__ == "__main__":
    for path in sys.argv[1:]:
        found = clashes(path)
        print(path.split("/")[-1], "" if found else "clear")
        for k, (count, at) in sorted(found.items()):
            print("   ", *k, count, [round(v, 1) for v in at])
