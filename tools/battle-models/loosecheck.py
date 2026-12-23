"""Finds what hangs in the air on a finished or a raw ship's file.

    python3 loosecheck.py <file.json> [gap=0.09] [show=14]

The mesh is taken apart into its pieces (points joined by edges); two pieces belong together when some place on one lies
within `gap` metres of the other's faces. Whatever is not joined to her hull that way, piece by piece, is a group in the
air: a man over no deck, a platform on no pillar, a crate a hand's breadth over its hatch. (shipcheck.py's `loose` asks
only whether a piece is near any other; this asks whether it is held up.) Parts that turn are taken at rest.
"""
import json
import sys
from collections import Counter

import bpy  # noqa: F401  (mathutils comes with it)
from mathutils import Vector
from mathutils.bvhtree import BVHTree


def groups(path, gap=.09):
    D = json.load(open(path))
    n = D["near"]
    P, T = n["points"], n["triangles"]
    P = [tuple(P[i:i + 3]) for i in range(0, len(P), 3)]
    at, weld = {}, []
    for p in P:                                              # (points on one spot are one point)
        k = (round(p[0], 3), round(p[1], 3), round(p[2], 3))
        weld.append(at.setdefault(k, len(at)))
    pts = [Vector(k) for k in at]
    up = list(range(len(pts)))

    def root(a, u=up):
        while u[a] != a:
            u[a] = u[u[a]]
            a = u[a]
        return a
    F, paint = [], []
    for i in range(0, len(T), 3):
        t = tuple(weld[j] for j in T[i:i + 3])
        if len(set(t)) < 3:
            continue
        F.append(t)
        paint.append(n["paints"][T[i]])
        a = root(t[0])
        for q in t[1:]:
            b = root(q)
            if a != b:
                up[b] = a
    ids, isl = {}, []
    for t in F:
        isl.append(ids.setdefault(root(t[0]), len(ids)))
    m = len(ids)
    tree = BVHTree.FromPolygons(pts, F)
    joined = list(range(m))
    samples = [set() for _ in range(m)]
    for t, k in zip(F, isl):
        s = samples[k]
        if len(s) > 1600:
            continue
        a, b, c = (pts[j] for j in t)
        s.update((tuple(a), tuple(b), tuple(c), tuple((a + b + c) / 3)))
        for p, q in ((a, b), (b, c), (c, a)):
            L = (q - p).length
            if L > .5:
                for i in range(1, min(12, int(L / .3))):
                    s.add(tuple(p.lerp(q, i / min(12, int(L / .3)))))
    for i, j in tree.overlap(tree):                          # (faces that pass through one another)
        a, b = root(isl[i], joined), root(isl[j], joined)
        if a != b:
            joined[a] = b
    for k, s in enumerate(samples):
        for p in s:
            for _, _, j, _ in tree.find_nearest_range(Vector(p), gap):
                o = isl[j]
                if o != k:
                    a, b = root(o, joined), root(k, joined)
                    if a != b:
                        joined[a] = b
    size = Counter()
    for k in isl:
        size[root(k, joined)] += 1
    main = size.most_common(1)[0][0]
    out = {}
    for t, k, pt in zip(F, isl, paint):
        g = root(k, joined)
        if g == main:
            continue
        o = out.setdefault(g, [0, Vector((1e9,) * 3), Vector((-1e9,) * 3), Counter()])
        o[0] += 1
        o[3][D["paint_names"][pt]] += 1
        for j in t:
            o[1] = Vector(map(min, o[1], pts[j]))
            o[2] = Vector(map(max, o[2], pts[j]))
    return m, sorted(out.values(), key=lambda o: -(o[2] - o[1]).length)


if __name__ == "__main__":
    opt = dict(a.split("=") for a in sys.argv[2:] if "=" in a)
    m, found = groups(sys.argv[1], float(opt.get("gap", .09)))
    print("%s: %d pieces, %d groups in the air" % (sys.argv[1].split("/")[-1], m, len(found)))
    for f, lo, hi, c in found[:int(opt.get("show", 14))]:
        print("   %4d faces  x %.1f..%.1f  y %.1f..%.1f  z %.1f..%.1f  %s" % (f, lo.x, hi.x, lo.y, hi.y, lo.z, hi.z, " ".join(k for k, _ in c.most_common(3))))
