"""The sewn and buckled pieces laid on the finished cloth: collar, shoulder boards, buttons, soles, blanket roll, duffel."""

import numpy as np

from cloth import tri_n, vert_n


def grid_tris(n, m, close_u=False, close_v=False):
    t = []
    for i in range(n if close_u else n - 1):
        for j in range(m if close_v else m - 1):
            a = i * m + j
            b = ((i + 1) % n) * m + j
            c = ((i + 1) % n) * m + (j + 1) % m
            d = i * m + (j + 1) % m
            t += [(a, b, c), (a, c, d)]
    return np.array(t)


def outward(p, t, c=None):
    c = p.mean(0) if c is None else c
    n = tri_n(p, t)
    return t if (n * (p[t].mean(1) - c)).sum() > 0 else t[:, ::-1]


def tube(path, rad, seg, up, squash=1.0, wob=None, cap=True):
    """a round piece along a path; rad per station; squash along `up`"""
    path = np.asarray(path)
    n = len(path)
    d = np.gradient(path, axis=0)
    d /= np.linalg.norm(d, axis=1, keepdims=True)
    up = np.broadcast_to(up, path.shape)
    b = np.cross(d, up)
    b /= np.linalg.norm(b, axis=1, keepdims=True)
    u = np.cross(b, d)
    a = np.arange(seg) / seg * 2 * np.pi
    r = np.asarray(rad)[:, None] * (1 if wob is None else 1 + wob)
    p = path[:, None] + (r * np.cos(a))[..., None] * b[:, None] + (r * np.sin(a) * squash)[..., None] * u[:, None]
    p = p.reshape(-1, 3)
    t = grid_tris(n, seg, close_v=True)
    if cap:
        p = np.vstack([p, path[:1], path[-1:]])
        k = n * seg
        t = np.vstack(
            [
                t,
                [(k, j, (j + 1) % seg) for j in range(seg)],
                [(k + 1, (n - 1) * seg + (j + 1) % seg, (n - 1) * seg + j) for j in range(seg)],
            ]
        )
    ref = np.repeat(path, seg, 0)
    f = t[: 2 * (n - 1) * seg]
    s = (tri_n(p, f) * (p[f] - np.vstack([ref, path[:1], path[-1:]])[f]).mean(1)).sum()
    return p, (t if s > 0 else t[:, ::-1])


def slab(mid, side, nor, w, h, rows=1, bend=0.0):
    """a flat strap along `mid`: side and facing at each station, half width w, thickness h"""
    mid = np.asarray(mid)
    n = len(mid)
    w = np.broadcast_to(w, n)[:, None]
    prof = [(-1, 0), (-1, 0.8), (-0.9, 1), (0, 1.1), (0.9, 1), (1, 0.8), (1, 0)]
    p = np.stack([mid + side * w * a + nor * (h * b - bend * a * a) for a, b in prof], 1).reshape(-1, 3)
    m = len(prof)
    t = grid_tris(n, m)
    ends = []
    for i in (0, n - 1):
        for j in range(1, m - 1):
            ends.append((i * m, i * m + j, i * m + j + 1) if i else (i * m, i * m + j + 1, i * m + j))
    f = t
    s = (tri_n(p, f) * (np.repeat(nor, m, 0)[f[:, 0]] * 0.2 + (p[f].mean(1) - np.repeat(mid, m, 0)[f[:, 0]]))).sum()
    if s < 0:
        t = t[:, ::-1]
        ends = [e[::-1] for e in ends]
    return p, np.vstack([t, ends])


def dome(c, n, r, h, seg=10):
    n = n / np.linalg.norm(n)
    a = np.cross(n, [0, 0, 1.0] if abs(n[2]) < 0.9 else [1.0, 0, 0])
    a /= np.linalg.norm(a)
    b = np.cross(n, a)
    an = np.arange(seg) / seg * 2 * np.pi
    rings = [(1, 0), (0.95, 0.6), (0.6, 0.95)]
    p = [c + r * k * (np.cos(an)[:, None] * a + np.sin(an)[:, None] * b) + n * h * z for k, z in rings]
    p = np.vstack(p + [(c + n * h)[None]])
    t = np.vstack([grid_tris(3, seg, close_v=True), [(2 * seg + j, 2 * seg + (j + 1) % seg, 3 * seg) for j in range(seg)]])
    import trimesh

    m = trimesh.Trimesh(p, t, process=False)
    trimesh.repair.fix_winding(m)
    t = np.array(m.faces)
    f = tri_n(p, t)
    s = (f * n).sum()
    return p, (t if s > 0 else t[:, ::-1])


class On:
    """the finished cloth, to lay things on"""

    def __init__(s, p, t):
        import trimesh

        s.n = vert_n(p, t)
        s.p = p
        s.t = t
        s.m = trimesh.Trimesh(p, t, process=False)

    def hit(s, o, d):
        o = np.atleast_2d(o).astype(float)
        d = np.broadcast_to(np.asarray(d, float), o.shape)
        h, r, f = s.m.ray.intersects_location(o, d, multiple_hits=False)
        q = np.full(o.shape, np.nan)
        n = np.full(o.shape, np.nan)
        q[r] = h
        import trimesh

        b = trimesh.triangles.points_to_barycentric(s.p[s.t[f]], h)
        m = np.einsum('nk,nkj->nj', b, s.n[s.t[f]])
        n[r] = m / np.linalg.norm(m, axis=1, keepdims=True)
        return q, n
