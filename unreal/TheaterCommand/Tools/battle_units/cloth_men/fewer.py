"""A piece with fewer triangles (quadric collapse: pyfqmr)"""

import numpy as np
import pyfqmr

from cloth import tri_n

BOX = [
    [0, 1, 3], [0, 3, 2], [4, 6, 7], [4, 7, 5], [0, 4, 5], [0, 5, 1],
    [2, 3, 7], [2, 7, 6], [0, 2, 6], [0, 6, 4], [1, 5, 7], [1, 7, 3],
]  # fmt: skip


def fewer(p, t, n):
    """open edges kept where that leaves few enough; a tube too plain to thin becomes its own box"""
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
        out = (tri_n(q, k) * (q[k].mean(1) - q.mean(0))).sum() > 0
        return q, k if out else k[:, ::-1]
    return np.asarray(q, float), np.asarray(k, int)
