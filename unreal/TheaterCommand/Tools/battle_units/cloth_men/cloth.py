"""A small cloth solver (XPBD, numba) and distance-field helpers for the soldiers' uniforms."""

import numpy as np, numba as nb
from scipy.spatial import cKDTree


def tri_n(p, t):
    n = np.cross(p[t[:, 1]] - p[t[:, 0]], p[t[:, 2]] - p[t[:, 0]])
    return n


def vert_n(p, t):
    n = tri_n(p, t)
    o = np.zeros_like(p)
    for k in range(3):
        np.add.at(o, t[:, k], n)
    return o / np.maximum(np.linalg.norm(o, axis=1, keepdims=True), 1e-12)


def edges(t):
    e = np.sort(np.vstack([t[:, [0, 1]], t[:, [1, 2]], t[:, [2, 0]]]), 1)
    return np.unique(e, axis=0)


def opposite(t):
    """pairs of points across each inner edge (for bending)"""
    e = np.vstack([t[:, [0, 1]], t[:, [1, 2]], t[:, [2, 0]]])
    o = np.concatenate([t[:, 2], t[:, 0], t[:, 1]])
    s = np.sort(e, 1)
    k = s[:, 0].astype(np.int64) * (t.max() + 1) + s[:, 1]
    r = np.argsort(k, kind='stable')
    k = k[r]
    o = o[r]
    h = np.where(k[:-1] == k[1:])[0]
    return np.stack([o[h], o[h + 1]], 1)


def sample(p, t, step):
    """points spread over the triangles about `step` apart, with the interpolated weights"""
    a = np.linalg.norm(tri_n(p, t), axis=1) / 2
    n = np.maximum(1, np.ceil(a / (step * step) * 1.2)).astype(int)
    T = np.repeat(np.arange(len(t)), n)
    r = np.random.default_rng(1).random((len(T), 2))
    s = np.sqrt(r[:, 0])
    b = np.stack([1 - s, s * (1 - r[:, 1]), s * r[:, 1]], 1)
    return T, b


class Field:
    """signed distance to a surface on a grid"""

    def __init__(s, p, t, n, cell=0.006, pad=0.06, near=0.05, lo=None, hi=None, extra=None):
        T, b = sample(p, t, 0.004)
        q = np.einsum('nk,nkj->nj', b, p[t[T]])
        m = np.einsum('nk,nkj->nj', b, n[t[T]])
        q = np.vstack([q, p[np.unique(t)]])
        m = np.vstack([m, n[np.unique(t)]])
        m /= np.maximum(np.linalg.norm(m, axis=1, keepdims=True), 1e-9)
        s.src = np.concatenate([T, np.full(len(np.unique(t)), -1)])
        s.q = q
        s.m = m
        s.tree = cKDTree(q)
        s.lo = (q.min(0) - pad) if lo is None else np.array(lo)
        s.hi = (q.max(0) + pad) if hi is None else np.array(hi)
        s.cell = cell
        s.dim = np.ceil((s.hi - s.lo) / cell).astype(int) + 1
        g = np.stack(np.meshgrid(*[s.lo[k] + np.arange(s.dim[k]) * cell for k in range(3)], indexing='ij'), -1).reshape(-1, 3)
        d, i = s.tree.query(g, k=6, distance_upper_bound=near, workers=4)
        ok = np.isfinite(d[:, 0])
        i0 = np.where(np.isfinite(d), i, 0)
        v = g[:, None] - q[i0]
        w = np.where(np.isfinite(d), 1 / np.maximum(d, 1e-4) ** 2, 0)
        sd = (np.einsum('nkj,nkj->nk', v, m[i0]) * w).sum(1) / np.maximum(w.sum(1), 1e-9)
        # true distance near the surface, the sign from the facings
        D = np.where(ok, np.sign(sd) * np.where(d[:, 0] < 0.006, np.abs(sd), np.where(ok, d[:, 0], 0)), near)
        s.idx = np.where(ok, i0[:, 0], -1).reshape(s.dim)
        D = D.reshape(s.dim)
        # inside far from the surface: flood from outside
        from scipy.ndimage import label

        far = ~ok.reshape(s.dim)
        lab, _ = label(far)
        out = lab[0, 0, 0]
        D[far & (lab != out)] = -near
        s.d = D


@nb.njit(cache=True, fastmath=True)
def look(D, lo, cell, p):
    g = (p - lo) / cell
    i = np.empty(3, np.int64)
    for k in range(3):
        i[k] = int(min(max(g[k], 0), D.shape[k] - 2.001))
    f0 = min(max(g[0] - i[0], 0), 1)
    f1 = min(max(g[1] - i[1], 0), 1)
    f2 = min(max(g[2] - i[2], 0), 1)
    c = np.empty((2, 2, 2))
    for a in range(2):
        for b in range(2):
            for e in range(2):
                c[a, b, e] = D[i[0] + a, i[1] + b, i[2] + e]
    x = c[0] * (1 - f0) + c[1] * f0
    y = x[0] * (1 - f1) + x[1] * f1
    v = y[0] * (1 - f2) + y[1] * f2
    dx = c[1] - c[0]
    dx1 = dx[0] * (1 - f1) + dx[1] * f1
    g0 = dx1[0] * (1 - f2) + dx1[1] * f2
    dy = x[1] - x[0]
    g1 = dy[0] * (1 - f2) + dy[1] * f2
    g2 = y[1] - y[0]
    n = np.sqrt(g0 * g0 + g1 * g1 + g2 * g2) + 1e-9
    return v, g0 / n, g1 / n, g2 / n


@nb.njit(cache=True, fastmath=True)
def run(
    x,
    E,
    LE,
    B,
    LB,
    pinw,
    goal,
    D,
    C,
    lo,
    cell,
    gap,
    steps,
    iters,
    dt,
    cs,
    cb,
    grav,
    damp,
    fric,
    selfr,
    rest,
    bw,
    D2,
    lo2,
    cell2,
    gap2,
    pull,
):
    N = len(x)
    v = np.zeros_like(x)
    lamE = np.zeros(len(E))
    lamB = np.zeros(len(B))
    HS = 1 << 18
    first = np.full(HS, -1)
    nxt = np.empty(N, np.int64)
    aS = cs / (dt * dt)
    for st in range(steps):
        o = x.copy()
        for i in range(N):
            for k in range(3):
                v[i, k] *= damp
            v[i, 2] -= grav * dt
            sp = np.sqrt(v[i, 0] ** 2 + v[i, 1] ** 2 + v[i, 2] ** 2)
            if sp > 1.5:
                for k in range(3):
                    v[i, k] *= 1.5 / sp
            for k in range(3):
                x[i, k] += v[i, k] * dt
        lamE[:] = 0
        lamB[:] = 0
        for it in range(iters):
            for e in range(len(E)):
                a, b = E[e, 0], E[e, 1]
                dx = x[a, 0] - x[b, 0]
                dy = x[a, 1] - x[b, 1]
                dz = x[a, 2] - x[b, 2]
                l = np.sqrt(dx * dx + dy * dy + dz * dz) + 1e-12
                wa = 1.0 - pinw[a]
                wb = 1.0 - pinw[b]
                w = wa + wb
                if w < 1e-6:
                    continue
                dl = (-(l - LE[e]) - aS * lamE[e]) / (w + aS)
                lamE[e] += dl
                s = dl / l
                x[a, 0] += wa * s * dx
                x[a, 1] += wa * s * dy
                x[a, 2] += wa * s * dz
                x[b, 0] -= wb * s * dx
                x[b, 1] -= wb * s * dy
                x[b, 2] -= wb * s * dz
            for e in range(len(B)):
                a, b = B[e, 0], B[e, 1]
                dx = x[a, 0] - x[b, 0]
                dy = x[a, 1] - x[b, 1]
                dz = x[a, 2] - x[b, 2]
                l = np.sqrt(dx * dx + dy * dy + dz * dz) + 1e-12
                if l >= LB[e]:
                    continue
                wa = 1.0 - pinw[a]
                wb = 1.0 - pinw[b]
                w = wa + wb
                if w < 1e-6:
                    continue
                aB = cb * bw[a] / (dt * dt)
                dl = (-(l - LB[e]) - aB * lamB[e]) / (w + aB)
                lamB[e] += dl
                s = dl / l
                x[a, 0] += wa * s * dx
                x[a, 1] += wa * s * dy
                x[a, 2] += wa * s * dz
                x[b, 0] -= wb * s * dx
                x[b, 1] -= wb * s * dy
                x[b, 2] -= wb * s * dz
            for i in range(N):
                if pinw[i] >= 1:
                    continue
                p = x[i]
                d, n0, n1, n2 = look(D, lo, cell, p)
                if d < gap[i]:
                    c = gap[i] - d
                    x[i, 0] += c * n0
                    x[i, 1] += c * n1
                    x[i, 2] += c * n2
                    tx = x[i, 0] - o[i, 0]
                    ty = x[i, 1] - o[i, 1]
                    tz = x[i, 2] - o[i, 2]
                    q = tx * n0 + ty * n1 + tz * n2
                    x[i, 0] -= fric * (tx - q * n0)
                    x[i, 1] -= fric * (ty - q * n1)
                    x[i, 2] -= fric * (tz - q * n2)
                else:
                    q0 = int((p[0] - lo[0]) / cell + 0.5)
                    q1 = int((p[1] - lo[1]) / cell + 0.5)
                    q2 = int((p[2] - lo[2]) / cell + 0.5)
                    if q0 >= 0 and q1 >= 0 and q2 >= 0 and q0 < D.shape[0] and q1 < D.shape[1] and q2 < D.shape[2]:
                        m = C[q0, q1, q2]
                        if d > m and d < 0.045:
                            c = min(d - m, 0.004)
                            x[i, 0] -= c * n0
                            x[i, 1] -= c * n1
                            x[i, 2] -= c * n2
                if D2.shape[0] > 2:
                    d, n0, n1, n2 = look(D2, lo2, cell2, p)
                    if d < gap2:
                        c = gap2 - d
                        x[i, 0] += c * n0
                        x[i, 1] += c * n1
                        x[i, 2] += c * n2
        if pull > 0:
            for i in range(N):
                if pinw[i] > 0:
                    for k in range(3):
                        x[i, k] += (goal[i, k] - x[i, k]) * pinw[i]
        if selfr > 0 and st % 2 == 0:
            inv = 1 / selfr
            first[:] = -1
            for i in range(N):
                h = (
                    int(np.floor(x[i, 0] * inv)) * 73856093
                    ^ int(np.floor(x[i, 1] * inv)) * 19349663
                    ^ int(np.floor(x[i, 2] * inv)) * 83492791
                ) & (HS - 1)
                nxt[i] = first[h]
                first[h] = i
            for i in range(N):
                ix = int(np.floor(x[i, 0] * inv))
                iy = int(np.floor(x[i, 1] * inv))
                iz = int(np.floor(x[i, 2] * inv))
                for a in range(-1, 2):
                    for b in range(-1, 2):
                        for c in range(-1, 2):
                            h = ((ix + a) * 73856093 ^ (iy + b) * 19349663 ^ (iz + c) * 83492791) & (HS - 1)
                            j = first[h]
                            while j >= 0:
                                if j > i:
                                    dx = x[i, 0] - x[j, 0]
                                    dy = x[i, 1] - x[j, 1]
                                    dz = x[i, 2] - x[j, 2]
                                    l2 = dx * dx + dy * dy + dz * dz
                                    if l2 < selfr * selfr and l2 > 1e-12:
                                        r = (
                                            (rest[i, 0] - rest[j, 0]) ** 2
                                            + (rest[i, 1] - rest[j, 1]) ** 2
                                            + (rest[i, 2] - rest[j, 2]) ** 2
                                        )
                                        if r > 4 * selfr * selfr:
                                            l = np.sqrt(l2)
                                            wa = 1.0 - pinw[i]
                                            wb = 1.0 - pinw[j]
                                            if wa + wb > 1e-6:
                                                s = (selfr - l) / l / (wa + wb) * 0.8
                                                x[i, 0] += wa * s * dx
                                                x[i, 1] += wa * s * dy
                                                x[i, 2] += wa * s * dz
                                                x[j, 0] -= wb * s * dx
                                                x[j, 1] -= wb * s * dy
                                                x[j, 2] -= wb * s * dz
                                j = nxt[j]
        for i in range(N):
            for k in range(3):
                v[i, k] = (x[i, k] - o[i, k]) / dt
    return x
