"""A piece with fewer triangles (quadric collapse: pyfqmr)"""

import meshoptimizer
import numpy as np
import pyfqmr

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
