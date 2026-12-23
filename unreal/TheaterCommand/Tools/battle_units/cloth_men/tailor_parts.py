"""What is sewn, buckled and hung on an army's finished uniform: the pieces every army's kit is put together from.

A piece is dict(p, t, paint, W, kind, kit, rides): points at rest, triangles, whose colour, bones, what it is made of,
which piece of kit it belongs to (None: always worn) and whether it lies on the cloth and moves with it.
"""

import numpy as np
import trimesh
from scipy.interpolate import PchipInterpolator
from scipy.spatial import cKDTree
from cloth import tri_n
from garment import compact
from parts import On, grid_tris, slab

UP = np.array([0, 0, 1.0])
ARM = ('arm', 'hand', 'finger', 'thumb')


def unit(v):
    return v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-9)


def facing_out(p, t, c=None):
    c = p.mean(0) if c is None else c
    return t if (tri_n(p, t) * (p[t].mean(1) - c)).sum() > 0 else t[:, ::-1]


def joined(*pieces):
    P, F, k = [], [], 0
    for p, t in pieces:
        P.append(p)
        F.append(np.asarray(t) + k)
        k += len(p)
    return np.vstack(P), np.vstack(F)


def noise3(p, s, seed=0):
    from scipy.ndimage import map_coordinates

    g = np.random.default_rng(seed).random((48, 48, 48))
    return map_coordinates(g, ((p / s) % 48).T, order=1, mode='grid-wrap') * 2 - 1


def cushion(c, axes, half, pw=0.45, lump=0.0, seed=0, sub=3, shape=None):
    """a stuffed box: axes (side, out, up), half sizes; pw small is a crate, 1 an egg"""
    m = trimesh.creation.icosphere(sub)
    v, f = np.array(m.vertices), np.array(m.faces)
    b = np.sign(v) * np.abs(v) ** pw
    b /= np.maximum(np.abs(b).max(1, keepdims=True) ** 0.3, 1e-6)
    h = b * half
    if shape is not None:
        h = shape(b, h)
    p = c + h @ np.array(axes)
    if lump:
        p += (v @ np.array(axes)) * (noise3(v * np.max(half), 0.045, seed) * lump)[:, None]
    return p, facing_out(p, f)


def smoothed(q, its, closed=False):
    q = q.copy()
    for _ in range(its):
        if closed:
            q = 0.25 * np.roll(q, 1, 0) + 0.5 * q + 0.25 * np.roll(q, -1, 0)
        else:
            q[1:-1] = 0.25 * q[:-2] + 0.5 * q[1:-1] + 0.25 * q[2:]
    return q


class Bench:
    """the man in his finished clothes, and what is laid on him"""

    def __init__(s, T, tunic, trousers):
        s.T, s.H, s.names, s.nb = T, T.H, T.man.names, T.nb
        p, t, r, _, W = tunic
        s.on = On(r, t)
        s.Wt, s.tree = W, cKDTree(r)
        s.arm = np.array([any(k in n for k in ARM) for n in s.names])
        torso = (W[:, s.arm].sum(1)[t].max(1) < 0.55) | (np.abs(r[t][:, :, 1]).max(1) < 0.165)
        pt, tt = compact(r, t[torso])
        q, f = trousers[2], trousers[1]
        s.body = On(*joined((pt, tt), compact(q, f[(q[f][:, :, 2] > 0.74).all(1)])))
        s.legs = On(q, f)
        s.out = {}

    def wear(s, names):
        """these pieces are part of what straps lie on from now on"""
        P, F = joined((s.body.p, s.body.t), *[(s.out[k]['p'], s.out[k]['t']) for k in names])
        s.body = On(P, F)

    # ---- bones
    def bone(s, n, **share):
        """rigid on bones by share"""
        w = np.zeros(s.nb)
        for k, v in share.items():
            w[s.names.index(k)] = v
        return np.tile(w / w.sum(), (n, 1))

    def near(s, q, k=30, arms=True):
        """as the cloth under it"""
        d, i = s.tree.query(q, k=k)
        w = 1 / (d + 0.004) ** 2
        W = np.einsum('nk,nkj->nj', w / w.sum(1, keepdims=True), s.Wt[i])
        if not arms:
            W[:, s.arm] = 0
            W /= np.maximum(W.sum(1, keepdims=True), 1e-9)
        return W

    def hip(s, n):
        return s.bone(n, pelvis=1.0)

    def waist(s, n):
        return s.bone(n, pelvis=0.5, spine_01=0.5)

    def back(s, n):
        return s.bone(n, chest=0.8, spine_02=0.2)

    def put(s, name, pt, paint, W, kind, kit=None, rides=False, c0=None):
        p, t = pt
        s.out[name] = dict(
            p=np.asarray(p, float),
            t=np.asarray(t, int),
            paint=paint,
            W=W(len(p)) if callable(W) else W,
            kind=kind,
            kit=kit,
            rides=rides,
            c0=np.asarray(p if c0 is None else c0, float),
        )

    # ---- finding places on him
    def side(s, x, y, z, flat=True):
        """(place, facing) on him looking in from (x, y) at height z"""
        d = unit(np.array([x, y, 0.0]))
        q, n = s.body.hit([np.array([0, 0, z]) + d * 0.6], -d)
        n = n[0] * ([1, 1, 0] if flat else [1, 1, 1])
        return q[0], unit(n)

    def ring(s, zs, n=72, ease=4):
        """how far out he is, round his middle, over several heights: (angles, radius)"""
        an = np.linspace(-np.pi, np.pi, n + 1)
        d = np.stack([np.cos(an), np.sin(an), 0 * an], 1)
        R = []
        for z in zs:
            q, _ = s.body.hit(np.array([0, 0, z]) + d * 0.6, -d)
            R.append(np.hypot(q[:, 0], q[:, 1]))
        r = 0.5 * np.nanmin(R, 0) + 0.5 * np.nanmedian(R, 0)
        r[0] = r[-1] = (r[0] + r[-1]) / 2
        r = smoothed(r[:-1, None], ease, True)[:, 0]
        return an, np.append(r, r[0])

    def sash(s, shoulder=-1, top=(0.105, 1.475), hip=(0.165, 1.02), n=72, ease=5):
        """a loop from one shoulder to the other hip, on the cloth: (points, facings), from the hip round by the front"""
        a = np.array([0, shoulder * top[0], top[1]])
        b = np.array([0, -shoulder * hip[0], hip[1]])
        c, e2 = (a + b) / 2, unit(a - b)
        th = -np.pi / 2 + np.arange(n) / n * 2 * np.pi
        d = np.cos(th)[:, None] * np.array([1.0, 0, 0]) + np.sin(th)[:, None] * e2
        q, m = s.body.hit(c + d * 0.6, -d)
        r = ((q - c) * d).sum(1)
        ok = np.isfinite(r)
        ok &= r < np.nanmedian(r) * 2.2
        i = np.arange(n)
        r = np.interp(i, i[ok], r[ok], period=n)
        r = np.maximum(smoothed(r[:, None], ease, True)[:, 0], r - 0.004)
        m = np.where(ok[:, None], m, d)
        return c + d * smoothed(r[:, None], 1, True), unit(smoothed(np.nan_to_num(m), ease, True))

    def over(s, ys, n=46, z0=1.335, first=-62.0, last=240.0):
        """a strap from his front over the shoulder down his back: ys {degrees: y}; 0 is ahead, 90 up"""
        th = np.radians(np.linspace(first, last, n))
        k = sorted(ys)
        y = PchipInterpolator(k, [ys[j] for j in k])(np.degrees(th))
        d = np.stack([np.cos(th), 0 * th, np.sin(th) * 0.9], 1)
        q, m = s.body.hit(np.stack([-0.005 + 0.45 * d[:, 0], y, z0 + 0.45 * d[:, 2]], 1), -unit(d))
        ok = np.isfinite(q[:, 0]) & (q[:, 2] > 1.118)
        q, m = q[ok], m[ok]
        far = np.hypot(q[:, 0] + 0.005, q[:, 2] - z0)  # (a ray that slipped through a fold)
        near = np.array([np.median(far[max(i - 3, 0) : i + 4]) for i in range(len(far))])
        q, m = q[np.abs(far - near) < 0.022], m[np.abs(far - near) < 0.022]
        for k, low in ((0, 1.090), (-1, 1.090)):  # down to the belt at both ends
            z = np.arange(q[k, 2] - 0.012, low - 0.001, -0.012)
            if not len(z):
                continue
            ahead = np.array([1.0 if k == 0 else -1.0, 0, 0])
            a, c = s.body.hit(np.stack([0 * z, 0 * z + q[k, 1], z], 1) + ahead * 0.5, -ahead)
            g = np.isfinite(a[:, 0])
            a, c = a[g], c[g]
            q, m = (np.vstack([a[::-1], q]), np.vstack([c[::-1], m])) if k == 0 else (np.vstack([q, a]), np.vstack([m, c]))
        return smoothed(q, 3), unit(smoothed(m, 4))

    def strap(s, q, m, w, h, lift=0.003, closed=False):
        """a flat strap along places q facing m"""
        if closed:
            q, m = np.vstack([q, q[:1]]), np.vstack([m, m[:1]])
        far = np.r_[0, np.cumsum(np.linalg.norm(np.diff(q, axis=0), axis=1))]
        even = np.linspace(0, far[-1], max(len(q), int(far[-1] / 0.013)))
        q, m = (np.stack([np.interp(even, far, v[:, k]) for k in range(3)], 1) for v in (q, m))
        m = unit(m)
        d = np.gradient(q, axis=0)
        if closed:
            d[0] = d[-1] = d[0] + d[-1]
        side = unit(np.cross(unit(d), m))
        # nowhere under the cloth, across its whole width
        need = np.zeros(len(q))
        for k in (-1, -0.5, 0, 0.5, 1):
            a, _ = s.body.hit(q + side * w * k + m * 0.05, -m)
            up = ((a - q) * m).sum(1)
            need = np.maximum(need, np.where(np.isfinite(up) & (np.abs(up) < 0.030), up, 0))
        need = np.array([need[max(i - 1, 0) : i + 2].max() for i in range(len(need))])
        q = q + m * smoothed(need[:, None], 2)
        return slab(q + m * lift, side, m, w, h)

    def sheet(s, o, n, w, h, high, edge=0.0, m=9, k=9, on=None, foot=None, up=UP):
        """a patch of cloth laid on him: half width w, from o down h; high(u, v) its height; foot(u) longer or shorter"""
        on = on or s.body
        side = unit(np.cross(n, up))
        down = unit(np.cross(side, n))
        down = down * np.sign(-down[2] if abs(down[2]) > 0.1 else 1)
        u, v = np.linspace(-1, 1, m), np.linspace(0, 1, k)
        U, V = np.meshgrid(u, v, indexing='ij')
        L = h * (1 if foot is None else foot(U))
        q = o + (U * w)[..., None] * side + (V * L)[..., None] * down
        a, b = on.hit(q.reshape(-1, 3) + n * 0.12, -n)
        ok = np.isfinite(a[:, 0]) & (np.abs((a - q.reshape(-1, 3)) @ n) < 0.06)
        if not ok.all():
            _, i = cKDTree(q.reshape(-1, 3)[ok]).query(q.reshape(-1, 3))
            depth = ((a - q.reshape(-1, 3)) @ n)[ok][i]
            a = q.reshape(-1, 3) + n * depth[:, None]
            b = b[ok][i]
        a, b = a.reshape(m, k, 3), b.reshape(m, k, 3)
        for _ in range(4):
            for x in (a, b):
                x[1:-1] = 0.25 * x[:-2] + 0.5 * x[1:-1] + 0.25 * x[2:]
                x[:, 1:-1] = 0.25 * x[:, :-2] + 0.5 * x[:, 1:-1] + 0.25 * x[:, 2:]
        b = unit(b)
        p = (a + b * high(U, V)[..., None]).reshape(-1, 3)
        t = grid_tris(m, k)
        # its edge goes down into the cloth
        ring = np.r_[
            np.arange(k), np.arange(1, m) * k + k - 1, (m - 1) * k + np.arange(k - 2, -1, -1), np.arange(m - 2, 0, -1) * k
        ]
        low = (a + b * (edge - 0.003)).reshape(-1, 3)[ring]
        j = np.arange(len(ring))
        jn = (j + 1) % len(ring)
        if (tri_n(p, t) * b.reshape(-1, 3)[t[:, 0]]).sum() < 0:
            t = t[:, ::-1]
        skirt = np.vstack([np.c_[ring[j], len(p) + j, ring[jn]], np.c_[ring[jn], len(p) + j, len(p) + jn]])
        q2 = np.vstack([p, low])
        mid = p.mean(0)
        if (tri_n(q2, skirt) * (q2[skirt].mean(1) - mid)).sum() < 0:
            skirt = skirt[:, ::-1]
        # each point's own place on the patch: across, down, and its half width (mm) and length in one number
        L = np.broadcast_to(L, U.shape)
        own = np.stack([U * w, V * L, np.floor(w * 1000) + L], -1).reshape(-1, 3)
        return (q2, np.vstack([t, skirt])), a, b, np.vstack([own, own[ring]])


def turned_in(p, t, loop, inward, depth):
    """an open edge folded inside, so cloth has thickness; the fold faces his body"""
    n = len(loop)
    b = p[loop] + inward * 0.004
    k = len(p)
    f = []
    for i in range(n):
        j = (i + 1) % n
        f += [(loop[i], loop[j], k + i), (loop[j], k + j, k + i), (k + i, k + j, k + n + i), (k + j, k + n + j, k + n + i)]
    return np.vstack([p, b, b + depth]), np.vstack([t, np.array(f)])
