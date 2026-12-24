"""A piece with fewer triangles (quadric collapse: pyfqmr)"""

import meshoptimizer
import numpy as np
import pyfqmr
from scipy.sparse import coo_matrix
from scipy.sparse.csgraph import connected_components
from scipy.spatial import cKDTree

from cloth import tri_n

BOX = [
    [0, 1, 3], [0, 3, 2], [4, 6, 7], [4, 7, 5], [0, 4, 5], [0, 5, 1],
    [2, 3, 7], [2, 7, 6], [0, 2, 6], [0, 6, 4], [1, 5, 7], [1, 7, 3],
]  # fmt: skip


def area(p, t):
    return np.linalg.norm(np.cross(p[t[:, 1]] - p[t[:, 0]], p[t[:, 2]] - p[t[:, 0]]), axis=1).sum() / 2


def along(p, t, n):
    """a strap or a scabbard in about n triangles, on points of its own"""
    o = np.zeros(t.size, np.uint32)
    m = meshoptimizer.simplify(o, t.astype(np.uint32).ravel(), p.astype(np.float32), target_index_count=3 * n, target_error=0.5)
    at, k = np.unique(o[:m], return_inverse=True)
    return p[at], k.reshape(-1, 3)


def fewer(p, t, n):
    """open edges kept where that leaves few enough; a tube too plain to thin becomes its own box, unless that box would
    be far greater than the piece: a sack's strap goes round a man's chest, and its box would be a crate with him inside"""
    if n >= len(t):
        return p, t
    for border in (True, False):
        s = pyfqmr.Simplify()
        s.setMesh(p, t.astype(np.int32))
        s.simplify_mesh(target_count=n, aggressiveness=4, preserve_border=border, verbose=0)
        q, k, _ = s.getMesh()
        if len(k) <= max(n * 1.12, n + 3):
            return np.asarray(q, float), np.asarray(k, int)
    if len(k) > 2 * n and n <= 20:
        a, b = p.min(0), p.max(0)
        q = np.array([[x, y, z] for x in (a[0], b[0]) for y in (a[1], b[1]) for z in (a[2], b[2])])
        k = np.array(BOX)
        if area(q, k) > 2.2 * area(p, t):
            return along(p, t, 2 * n)
        out = (tri_n(q, k) * (q[k].mean(1) - q.mean(0))).sum() > 0
        return q, k if out else k[:, ::-1]
    return np.asarray(q, float), np.asarray(k, int)


def sheets(p, t):
    """the triangles of each piece that hangs together, the largest first"""
    _, same = np.unique(p.round(5), axis=0, return_inverse=True)
    k = same.ravel()[t]
    n = k.max() + 1
    m = coo_matrix((np.ones(2 * len(k)), (np.r_[k[:, 0], k[:, 1]], np.r_[k[:, 1], k[:, 2]])), (n, n))
    part = connected_components(m, directed=False)[1][k[:, 0]]
    return sorted((t[part == i] for i in np.unique(part)), key=lambda a: -area(p, a))


def rim(t):
    """a sheet's open edges, each the way its triangle runs"""
    e = t[:, [[0, 1], [1, 2], [2, 0]]].reshape(-1, 2)
    _, i, k = np.unique(np.sort(e, 1), axis=0, return_index=True, return_counts=True)
    return e[i[k == 1]]


def sewn(p, t, gap=0.001):
    """a side cap's seams at the brow and the nape are two edges that only touch: thinned as they are, they part and one sees
    through his head. Here the points of an open edge within gap of each other become one"""
    e = np.unique(rim(t))
    near = cKDTree(p[e]).query_pairs(gap, output_type='ndarray')
    same = connected_components(coo_matrix((np.ones(len(near)), (e[near[:, 0]], e[near[:, 1]])), (len(p), len(p))), directed=False)[1]
    q = np.stack([np.bincount(same, x) for x in p.T], 1) / np.bincount(same)[:, None]
    t = same[t]
    return q, t[(t != np.roll(t, 1, 1)).all(1)]


def helmet(p, t, n):
    """a helmet in about n triangles. Its steel, its lining and its rolled rim are sheets of their own a few millimetres
    apart: thinned in one lot they pull away from each other, and his skull shows between them. So he has the steel, with
    the crest that stands above it, and one plain lid from rim to rim in place of all that is under it: the underside of
    a brim where it stands out from his head, and hidden in his head elsewhere"""
    if n >= len(t):
        return p, t
    steel, *rest = sheets(p, t)
    out, up = p[steel].mean(1) - p[steel].reshape(-1, 3).mean(0), tri_n(p, steel)
    turned_in = (up * out)[:, :2].sum(1) < -0.3 * np.linalg.norm(out[:, :2], axis=1) * np.linalg.norm(up, axis=1)
    steel = steel[~turned_in]
    top = p[steel][:, :, 2].max() + 0.005
    crest = [a for a in rest if p[a][:, :, 2].max() > top]
    made = []
    for a, k in [(steel, round(0.84 * n)), *((c, 24 if n > 100 else 10) for c in crest)]:
        u, i = np.unique(p[a.ravel()].round(6), axis=0, return_inverse=True)
        made.append((along if n <= 100 else fewer)(u, i.reshape(-1, 3), k))
    q, f = made[0]
    e = rim(f)
    mid = q[np.unique(e)].mean(0) + [0, 0, 0.02]
    made.append((np.r_[q[e[:, ::-1].ravel()], [mid]], np.c_[np.arange(2 * len(e)).reshape(-1, 2), np.full(len(e), 2 * len(e))]))
    at = np.cumsum([0] + [len(q) for q, _ in made])
    return np.concatenate([q for q, _ in made]), np.concatenate([f + k for (_, f), k in zip(made, at)])
