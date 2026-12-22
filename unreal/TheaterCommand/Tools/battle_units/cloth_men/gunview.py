"""Hard edges for wood and steel (`hard`), and the Soviet rifle beside today's, drawn when this is run."""

import numpy as np

from cloth import tri_n
from guns import mosin, mosin_bolt
from man import Man, paints
from scene import mesh, view


def hard(p, t, deg=38):
    """facings that stay sharp over hard edges: (points, triangles, facings)"""
    f = tri_n(p, t)
    f = f / np.maximum(np.linalg.norm(f, axis=1, keepdims=True), 1e-12)
    u, i = np.unique(np.round(p, 6), axis=0, return_inverse=True)
    i = i.ravel()[t]
    from collections import defaultdict

    d = defaultdict(list)
    for k, r in enumerate(i):
        for a in r:
            d[a].append(k)
    ar = np.linalg.norm(np.cross(p[t[:, 1]] - p[t[:, 0]], p[t[:, 2]] - p[t[:, 0]]), axis=1)
    c = np.cos(np.radians(deg))
    q = []
    n = []
    T = np.empty_like(t)
    seen = {}
    for k, r in enumerate(i):
        for j, a in enumerate(r):
            m = [h for h in d[a] if f[h] @ f[k] > c]
            v = (f[m] * ar[m][:, None]).sum(0)
            v /= np.linalg.norm(v) + 1e-12
            key = (t[k, j],) + tuple(np.round(v, 2))
            if key not in seen:
                seen[key] = len(q)
                q.append(p[t[k, j]])
                n.append(v)
            T[k, j] = seen[key]
    return np.array(q), T, np.array(n)


if __name__ == '__main__':
    m = Man()
    c = paints('SOV', m)
    o = {**mosin(), **mosin_bolt()}
    ms = []
    for k, (pn, p, t) in o.items():
        q, T, n = hard(p, t)
        ms.append(mesh(q, T, n, np.tile(c[pn], (len(q), 1)), order=[0, 2, 1]))
    print(sum(len(t) for _, _, t in o.values()))
    view('v1.json', ms, [0.5, 1.65, 1.15], [0.55, 0.5, 1.02], fov=46, w=1300, h=500, sun_from=[0.45, 0.75, 0.8])
    view('v2.json', ms, [-0.1, 0.9, 1.35], [0.3, 0.5, 1.02], fov=46, w=1300, h=500, sun_from=[0.1, 0.75, 0.8])
