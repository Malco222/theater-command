"""A weapon or a piece of kit taken from an old soldier file, made fit to lie in a dressed man's picture"""

from collections import Counter, defaultdict

import numpy as np
from scipy.sparse import coo_matrix
from scipy.sparse.csgraph import connected_components

WELD = 2e-4  # metres: points nearer than this are one
MOST_EDGES = 10
INSIDE = 0.12  # how far within a patch's edges we keep


def welded(p):
    _, one = np.unique(np.round(p / WELD).astype(int), axis=0, return_inverse=True)
    return one.ravel()


def outward(p, n, t):
    """its triangles all wound the way their points face: one wound the other way is a hole to look through"""
    g = np.cross(p[t[:, 1]] - p[t[:, 0]], p[t[:, 2]] - p[t[:, 0]])
    side = (g * n[t].sum(1)).sum(1)
    way = 1 if np.sum(side > 0) * 2 > len(side) else -1
    wrong = side * way < 0
    t = t.copy()
    t[wrong] = t[wrong][:, [0, 2, 1]]
    return t


def closed(p, t):
    """triangles for the small openings a coarser size was left with"""
    one = welded(p)
    first = {}
    for i, k in enumerate(one):
        first.setdefault(k, i)
    w = one[t]
    edges = Counter((a[j], a[(j + 1) % 3]) for a in w.tolist() for j in range(3))
    then = defaultdict(list)
    for a, b in edges:
        if (b, a) not in edges and a != b:
            then[a].append(b)
    new = []
    for a in list(then):
        while then[a]:
            loop, at = [a], then[a].pop()
            while at != a and then[at] and len(loop) <= MOST_EDGES:
                loop.append(at)
                at = then[at].pop()
            if at == a and 3 <= len(loop) <= MOST_EDGES:
                v = [first[k] for k in loop]
                new += [[v[0], v[j + 1], v[j]] for j in range(1, len(v) - 1)]
    return np.array(new, int).reshape(-1, 3)


class Patches:
    """the plain patches of an army's picture: the longest even one of each paint, or a spot"""

    def __init__(s, q):
        uv, t, P = np.array(q['uv']).reshape(-1, 2), np.array(q['triangles']).reshape(-1, 3), np.array(q['paint'])
        n = len(uv)
        _, part = connected_components(
            coo_matrix((np.ones(len(t) * 2), (t[:, [0, 1]].ravel(), t[:, [1, 2]].ravel())), (n, n)), directed=False
        )
        a, b, c = (uv[t[:, k]] for k in range(3))
        area = abs((b - a)[:, 0] * (c - a)[:, 1] - (b - a)[:, 1] * (c - a)[:, 0]) / 2
        s.of = {}
        for paint in set(P.tolist()):
            best, i = 0, np.nonzero(P == paint)[0]
            s.of[paint] = uv[
                [i[np.argmin(np.linalg.norm(uv[i] - np.median(uv[i], 0), axis=1))]] * 2
            ]  # (coarser sizes give small things one even spot)
            for k in set(part[P == paint].tolist()):
                box = np.stack([uv[part == k].min(0), uv[part == k].max(0)])
                size, full = np.prod(box[1] - box[0]), area[part[t[:, 0]] == k].sum()
                if size > 0 and full * (full / size) ** 3 > best:
                    best, s.of[paint] = full * (full / size) ** 3, box

    def lay(s, p, n, paint):
        """where points of one paint lie in its patch: along the piece's length, and across it whichever way it faces"""
        lo, hi = s.of[paint]
        long = int((hi - lo)[1] > (hi - lo)[0])
        size = np.maximum(np.ptp(p, axis=0), 1e-6)
        q = (p - p.min(0)) / size
        far = int(size.argmax())
        near = [k for k in range(3) if k != far]
        across = np.where(abs(n[:, near[0]]) > abs(n[:, near[1]]), q[:, near[1]], q[:, near[0]])
        at = np.zeros((len(p), 2))
        at[:, long], at[:, 1 - long] = q[:, far], across
        return lo + (hi - lo) * (INSIDE + (1 - 2 * INSIDE) * at)
