"""The Soviet rifleman's new pieces on his finished uniform, all at rest: name -> (points, triangles, paint, weights, kind)"""

import pickle

import numpy as np
import trimesh
from scipy.spatial import cKDTree

from cloth import edges, tri_n, vert_n
from garment import Tailor, compact, loops, smooth_on, st
from parts import On, dome, grid_tris, slab, tube

P_ = {
    'tunic': 0,
    'trousers': 1,
    'boots': 2,
    'straps': 4,
    'helmet': 5,
    'pack': 6,
    'skin': 7,
    'wood': 8,
    'steel': 9,
    'leather': 12,
    'blanket': 13,
}


def subdiv(p, t, n=1):
    for _ in range(n):
        p, t = trimesh.remesh.subdivide_loop(p, t, 1)
    return p, t


def weld(p, t, tol=5):
    u, i = np.unique(np.round(p, tol), axis=0, return_inverse=True)
    t = i.ravel()[t]
    return u, t[(t[:, 0] != t[:, 1]) & (t[:, 1] != t[:, 2]) & (t[:, 0] != t[:, 2])]


def noise3(p, s, seed=0):
    """soft value noise at size s (m)"""
    from scipy.ndimage import map_coordinates

    g = np.random.default_rng(seed).random((48, 48, 48))
    q = (p / s) % 48
    return map_coordinates(g, q.T, order=1, mode='grid-wrap') * 2 - 1


def hem(p, t, loop, inward, depth):
    """turn an open edge in: a strip going inside, so cloth has thickness"""
    n = len(loop)
    a = p[loop]
    b = a + inward * 0.004
    c = b + depth
    k = len(p)
    q = np.vstack([p, b, c])
    f = []
    for i in range(n):
        j = (i + 1) % n
        f += [(loop[i], loop[j], k + i), (loop[j], k + j, k + i), (k + i, k + j, k + n + i), (k + j, k + n + j, k + n + i)]
    return q, np.vstack([t, np.array(f)])


def make(o, T, kit='roll'):
    out = {}
    H = T.H
    p, t, r, x_, W_ = o['tunic']
    k = np.zeros(len(p))
    for sd, sg in (('l', -1), ('r', 1)):
        on = p[:, 1] * sg > 0.3
        k[on] = st(1.42, 1.64, T.arm(p[on], sd))
    # (the cuffs lie smooth: at rest his bent wrists would leave them torn)
    d = r - p
    dd = smooth_on(t, len(p), d, 60)
    o['tunic'] = (p, t, p + d * (1 - k[:, None]) + dd * k[:, None] * 0.22, x_, W_)
    W1 = lambda b, n: np.tile(np.eye(T.nb)[T.man.names.index(b)], (n, 1))
    p0, t0, tu, _, Wt = o['tunic']
    on = On(tu, t0)
    tree = cKDTree(tu)
    near = lambda q, k=30: (
        lambda d, i: np.einsum('nk,nkj->nj', (lambda w: w / w.sum(1, keepdims=True))(1 / (d + 0.004) ** 2), Wt[i])
    )(*tree.query(q, k=k))
    # --- the garments, their open edges turned in
    for k, pn in (('tunic', 0), ('trousers', 1), ('boots', 2)):
        p, t, r, _, W = o[k]
        n = vert_n(r, t)
        q, tt, c0, WW = r, t, p, W
        for l in loops(t):
            if len(l) < 25:
                continue
            m = r[l].mean(0)
            inn = m - r[l]
            inn /= np.maximum(np.linalg.norm(inn, axis=1, keepdims=True), 1e-6)
            ax = (n[l]).mean(0)
            # which way the cloth goes from its edge
            d = (smooth_on(t, len(r), r, 2)[l] - r[l]).mean(0)
            d /= np.linalg.norm(d) + 1e-9
            d = np.tile(d, (len(l), 1))
            q2, tt = hem(q, tt, np.array(l)[::-1], inn[::-1], d[::-1] * 0.022 + inn[::-1] * 0.006)
            L2 = np.array(l)[::-1]
            q = q2
            c0 = np.vstack([c0, p[L2], p[L2]])
            WW = np.vstack([WW, W[L2], W[L2]])
        out[k] = dict(p=q, t=tt, paint=pn, W=WW, c0=c0, kind='cloth' if k != 'boots' else 'kirza')
    # --- the stand collar
    a = np.linspace(-np.pi, np.pi, 65)[:-1]
    ang = np.stack([np.cos(a), np.sin(a), 0 * a], 1)
    rx, ry = 0.066, 0.071
    base = np.array([0.012, 0, 1.513]) + ang * [rx, ry, 0]
    base[:, 2] += -0.17 * (base[:, 0] - 0.012)
    top = base + ang * [-0.005, -0.005, 0] + [-0.002, 0, 0.034]
    pts = []
    prof = [
        (0, 0, -0.012),
        (0, 0.0022, 0),
        (0.5, 0.0028, 0),
        (0.92, 0.0024, 0),
        (1, 0, 0),
        (0.92, -0.0022, 0),
        (0.4, -0.002, 0),
        (0, -0.002, -0.008),
    ]
    for f, off, dz in prof:
        pts.append(base + (top - base) * f + ang * off + [0, 0, dz])
    c = np.stack(pts, 1).reshape(-1, 3)
    t = grid_tris(64, len(prof), close_u=True)
    s = (tri_n(c, t) * np.repeat(ang, len(prof), 0)[t[:, 0]])[np.isin(t[:, 0] % len(prof), (1, 2))].sum()
    t = t if s > 0 else t[:, ::-1]
    WC = near(c)
    WC = 0.45 * WC + 0.55 * W1('neck', len(c))
    out['collar'] = dict(p=c, t=t, paint=0, W=WC, kind='cloth')
    # --- shoulder boards
    for sg, nm in ((-1, 'l'), (1, 'r')):
        ys = np.linspace(0.080, 0.196, 12)
        w = np.full(12, 0.027)
        w[0] = 0.013
        w[1] = 0.022
        w[2] = 0.0265
        cx = 0.014

        def lay(ww, h, a=(-1, -1, -0.92, -0.5, 0, 0.5, 0.92, 1, 1), k=(-0.6, 0.75, 1, 1.08, 1.12, 1.08, 1, 0.75, -0.6)):
            q = np.stack([np.stack([cx + ww * x, sg * ys, 1.62 + 0 * ys], 1) for x in a], 1).reshape(-1, 3)
            s_, n_ = on.hit(q, [0, 0, -1])
            s_ = s_.reshape(12, len(a), 3)
            n_ = n_.reshape(12, len(a), 3)
            for _ in range(3):
                s_[1:-1] = 0.25 * s_[:-2] + 0.5 * s_[1:-1] + 0.25 * s_[2:]
                s_[:, 1:-1] = 0.25 * s_[:, :-2] + 0.5 * s_[:, 1:-1] + 0.25 * s_[:, 2:]
                n_[1:-1] = 0.25 * n_[:-2] + 0.5 * n_[1:-1] + 0.25 * n_[2:]
            n_ /= np.linalg.norm(n_, axis=2, keepdims=True)
            p = s_ + n_ * (np.array(k) * h + 0.0055)[None, :, None]
            m = len(a)
            t = grid_tris(12, m)
            t = np.vstack(
                [t, [(0, j, j + 1) for j in range(1, m - 1)], [(11 * m, 11 * m + j + 1, 11 * m + j) for j in range(1, m - 1)]]
            )
            p = p.reshape(-1, 3)
            f = t[: 2 * 11 * (m - 1)]
            sgn = (tri_n(p, f) * n_.reshape(-1, 3)[f[:, 0]]).sum()
            return p, (t if sgn > 0 else t[:, ::-1]), s_, n_

        p, t, s_, n_ = lay(w, 0.0042)
        out['board_' + nm] = dict(p=p, t=t, paint=0, W=near(p), kind='board')
        p, t, _, _ = lay(w + 0.0022, 0.0022)
        out['pipe_' + nm] = dict(p=p, t=t, paint='piping', W=near(p), kind='board')
        p, t = dome(s_[1, 4] + n_[1, 4] * 0.0062, n_[1, 4], 0.0080, 0.004)
        out['btn_' + nm] = dict(p=p, t=t, paint=9, W=near(p), kind='steel')
    # --- buttons down the placket, on the collar and the cuffs
    B = []
    for z in (1.452, 1.400, 1.348):
        q, n = on.hit([[0.4, 0.0, z]], [-1, 0, 0])
        B.append((q[0], n[0]))
    for i, (q, n) in enumerate(B):
        p, t = dome(q - n * 0.001, n, 0.0075, 0.004)
        out[f'btn{i}'] = dict(p=p, t=t, paint=9, W=near(p), kind='steel')
    # --- soles and heels
    bt = o['boots'][2]
    for sg, nm in ((-1, 'l'), (1, 'r')):
        f = bt[(bt[:, 1] * sg > 0) & (bt[:, 2] < 0.055)][:, :2]
        ax = (H['ball_' + nm] - H['foot_' + nm])[:2]
        ax /= np.linalg.norm(ax)
        sd = np.array([-ax[1], ax[0]])
        c = f.mean(0)
        u = (f - c) @ ax
        v = (f - c) @ sd
        us = np.linspace(u.min() + 0.002, u.max() - 0.001, 20)
        hi = np.array([v[np.abs(u - x) < 0.012].max() for x in us])
        lo = np.array([v[np.abs(u - x) < 0.012].min() for x in us])
        hi = smooth_line(hi[:, None])[:, 0]
        lo = smooth_line(lo[:, None])[:, 0]
        hi[[0, -1]] = (hi + lo)[[0, -1]] / 2 + 0.012
        lo[[0, -1]] = (hi + lo)[[0, -1]] / 2 - 0.018
        ring = np.vstack([np.stack([us, hi + 0.004], 1), np.stack([us, lo - 0.004], 1)[::-1]])
        ring[0, 0] -= 0.004
        ring[-1, 0] -= 0.004
        ring[19, 0] += 0.004
        ring[20, 0] += 0.004
        R = c + ring[:, :1] * ax + ring[:, 1:] * sd
        n = len(R)
        ht = lambda x: np.where(x < -0.045, 0.0, 0.012)
        zb = ht(ring[:, 0])
        pts = np.vstack([np.c_[R, np.full(n, 0.032)], np.c_[R + (c - R) * 0.02, np.full(n, 0.030) * 0 + 0.024], np.c_[R, zb]])
        tr = (
            [(i, (i + 1) % n, n + i) for i in range(n)]
            + [((i + 1) % n, n + (i + 1) % n, n + i) for i in range(n)]
            + [(n + i, n + (i + 1) % n, 2 * n + i) for i in range(n)]
            + [(n + (i + 1) % n, 2 * n + (i + 1) % n, 2 * n + i) for i in range(n)]
        )
        for i in range(19):
            a_, b_, c_, d_ = i, i + 1, n - 1 - i, n - 2 - i
            tr += [(2 * n + a_, 2 * n + b_, 2 * n + c_), (2 * n + b_, 2 * n + d_, 2 * n + c_), (a_, c_, b_), (b_, c_, d_)]
        t = np.array(tr)
        tm = trimesh.Trimesh(pts, t, process=False)
        trimesh.repair.fix_normals(tm)
        t = np.asarray(tm.faces)
        t = t if tm.volume > 0 else t[:, ::-1]
        w = st(-0.01, 0.03, ((pts[:, :2] - c) @ ax) - ((H['ball_' + nm][:2] - c) @ ax))[:, None]
        out['sole_' + nm] = dict(
            p=pts,
            t=t,
            paint=12,
            W=W1('foot_' + nm, len(pts)) * (1 - w * 0.95) + W1('ball_' + nm, len(pts)) * w * 0.95,
            kind='sole',
        )
    return out, on, near


def smooth_line(q, its=3):
    q = np.array(q, float)
    for _ in range(its):
        m = q.copy()
        m[1:-1] = 0.25 * q[:-2] + 0.5 * q[1:-1] + 0.25 * q[2:]
        q = m
    return q


def old_piece(T, first, pred=None):
    """a connected piece of today's file by the number of its first triangle"""
    t = T.L['triangles']
    P = T.L['points']
    u, i = np.unique(np.round(P, 5), axis=0, return_inverse=True)
    i = i.ravel()
    from scipy.sparse import coo_matrix
    from scipy.sparse.csgraph import connected_components

    e = edges(i[t])
    _, l = connected_components(coo_matrix((np.ones(len(e)), (e[:, 0], e[:, 1])), shape=(len(u),) * 2), directed=False)
    return t[l[i[t[:, 0]]] == l[i[t[first, 0]]]][:, ::-1]  # (the file winds the other way)


def kit(T, on, near, which):
    out = {}
    PE = lambda n: np.tile(np.eye(T.nb)[T.man.names.index('pelvis')], (n, 1))

    def side(x, y, z, back=0.0):
        c = np.array([-0.0, 0, z])
        d = np.array([x, y, 0.0])
        d /= np.linalg.norm(d)
        q, n = on.hit([c + d * 0.6], -d)
        n = n[0] * [1, 1, 0.0]
        n /= np.linalg.norm(n)
        return q[0], n

    # --- his spade in its cover, handle down, at his left back hip
    q, n = side(-0.45, -0.85, 0.93)
    u = np.array([0, 0, 1.0])
    s = np.cross(n, u)
    m = q + n * 0.012
    zs = np.linspace(-0.095, 0.09, 9)
    w = 0.072 * np.array([0.55, 0.86, 0.97, 1, 1, 1, 1, 0.99, 0.95])
    mid = m + zs[:, None] * u
    p, t = slab(mid, np.tile(s, (9, 1)), np.tile(n, (9, 1)), w, 0.020)
    out['spade_cover'] = dict(p=p, t=t, paint=4, W=PE(len(p)), kind='canvas')
    ph = m + n * 0.012 + np.linspace(-0.05, -0.335, 10)[:, None] * u
    r = np.array([0.017, 0.0165, 0.0155, 0.015, 0.015, 0.015, 0.015, 0.0155, 0.019, 0.016])
    p, t = tube(ph, r, 12, n)
    out['spade_handle'] = dict(p=p, t=t, paint=8, W=PE(len(p)), kind='wood')
    for dz in (0.03, -0.06):
        md = m + n * 0.021 + s * np.linspace(-0.074, 0.074, 7)[:, None] + u * dz
        md[[0, -1]] -= n * 0.008
        p, t = slab(md, np.tile(u, (7, 1)), np.tile(n, (7, 1)), 0.008, 0.003)
        out[f'spade_strap{dz}'] = dict(p=p, t=t, paint=12, W=PE(len(p)), kind='leather')
    # --- the water bottle in its cloth cover, right back hip
    q, n = side(-0.50, 0.78, 0.93)
    s = np.cross(n, u)
    m = q + n * 0.034
    z = np.array([-0.095, -0.09, -0.075, -0.03, 0.02, 0.055, 0.075, 0.085, 0.09, 0.112])
    r = np.array([0.028, 0.045, 0.052, 0.055, 0.055, 0.050, 0.036, 0.020, 0.0135, 0.0135])
    p, t = tube(m + z[:, None] * u, r, 20, n, squash=0.66)
    out['bottle'] = dict(p=p, t=t, paint=13, W=PE(len(p)), kind='felt')
    p, t = tube(m + np.array([0.108, 0.112, 0.128, 0.131])[:, None] * u, [0.0145, 0.0155, 0.0155, 0.012], 12, n)
    out['bottle_cap'] = dict(p=p, t=t, paint=9, W=PE(len(p)), kind='steel')
    a = np.linspace(-np.pi, np.pi, 29)
    for tag, dz, hh in (('a', 0.035, 0.009), ('b', -0.04, 0.009)):
        rad = 0.0555 if tag == 'b' else 0.0545
        ring = m + u * dz + s * np.cos(a)[:, None] * rad + n * np.sin(a)[:, None] * rad * 0.66
        nn = s * np.cos(a)[:, None] * 0.66 + n * np.sin(a)[:, None]
        nn /= np.linalg.norm(nn, axis=1, keepdims=True)
        p, t = slab(ring - nn * 0.0005, np.tile(u, (29, 1)), nn, hh, 0.0028)
        out['bottle_strap_' + tag] = dict(p=p, t=t, paint=4, W=PE(len(p)), kind='canvas')
    # --- the bread bag beside it
    q, n = side(-0.15, 0.95, 0.90)
    s = np.cross(n, u)
    v = trimesh.creation.icosphere(3).vertices
    f = trimesh.creation.icosphere(3).faces
    bx = np.sign(v) * np.abs(v) ** 0.45
    bx /= np.maximum(np.abs(bx).max(1, keepdims=True) ** 0.25, 1e-6)
    p = (
        q
        + n * 0.022
        + s * bx[:, :1] * 0.085
        + u * bx[:, 2:] * 0.095 * (1 - 0.0 * bx[:, 2:])
        + n * bx[:, 1:2] * 0.030 * (1.15 - 0.35 * bx[:, 2:])
    )
    p += n * (noise3(p, 0.05, 3) * 0.006)[:, None]
    tt = f if (tri_n(p, f) * (p[f].mean(1) - p.mean(0))).sum() > 0 else f[:, ::-1]
    out['bag'] = dict(p=p, t=tt, paint=6, W=PE(len(p)), kind='canvas')
    fl = q + n * 0.052 + u * np.linspace(0.092, -0.01, 8)[:, None]
    fl += n * (np.array([-0.018, -0.003, 0.002, 0.003, 0.002, 0.001, 0.0, -0.001]))[:, None]
    p, t = slab(fl, np.tile(s, (8, 1)), np.tile(n, (8, 1)), 0.086, 0.003)
    out['bag_flap'] = dict(p=p, t=t, paint=6, W=PE(len(p)), kind='canvas')
    # --- belt, buckle and pouches: today's, kept (they fit), softened
    L = T.L
    an = np.linspace(-np.pi, np.pi, 73)
    R = []
    for z in (1.034, 1.045, 1.055, 1.065, 1.076):
        d = np.stack([np.cos(an), np.sin(an), 0 * an], 1)
        q, n = on.hit(np.array([0, 0, z]) + d * 0.6, -d)
        R.append(np.hypot(q[:, 0], q[:, 1]))
    r = np.min(R, 0) * 0.5 + np.median(R, 0) * 0.5
    r[0] = r[-1] = (r[0] + r[-1]) / 2
    r = np.r_[r[-9:-1], r, r[1:9]]
    for _ in range(4):
        r[1:-1] = 0.25 * r[:-2] + 0.5 * r[1:-1] + 0.25 * r[2:]
    r = r[8:-8] + 0.0035
    d = np.stack([np.cos(an), np.sin(an), 0 * an], 1)
    m = d * r[:, None] + [0, 0, 1.055]
    tg = np.gradient(m, axis=0)
    tg[0] = tg[-1] = tg[0] + tg[-1]
    nn = np.cross(tg, [0, 0, 1.0])
    nn /= np.linalg.norm(nn, axis=1, keepdims=True)
    nn *= np.sign((nn * d).sum(1, keepdims=True))
    BW = np.tile(np.eye(T.nb)[T.man.names.index('spine_01')], (1, 1))
    BO = lambda n: PE(n) * 0.5 + np.tile(BW, (n, 1)) * 0.5
    p, t = slab(m - nn * 0.001, np.tile([0, 0, 1.0], (73, 1)), nn, 0.0225, 0.0035)
    out['belt'] = dict(p=p, t=t, paint=4, W=BO(len(p)), kind='leather')
    i = 36
    q = m[i] + nn[i] * 0.0035
    import guns as _g

    bx = []
    for lo, hi in (
        ((-0.0225, 0.019), (0.0225, 0.0255)),
        ((-0.0225, -0.0255), (0.0225, -0.019)),
        ((-0.0255, -0.0255), (-0.019, 0.0255)),
        ((0.019, -0.0255), (0.0255, 0.0255)),
        ((-0.021, -0.0025), (0.008, 0.0025)),
    ):
        v, f = _g.block((0, lo[0], lo[1]), (0.004, hi[0], hi[1]))
        bx.append((v, f))
    k = 0
    V = []
    F = []
    for v, f in bx:
        V.append(v)
        F.append(f + k)
        k += len(v)
    out['buckle'] = dict(p=np.vstack(V) + q, t=np.vstack(F), paint=9, W=BO(k), kind='steel')
    for i, f in enumerate((6686, 6695, 6696, 6708)):
        tt = old_piece(T, f)
        p, t = weld(L['points'], tt)
        p, t = compact(p, t)
        c = p.mean(0)
        c[2] = 1.050
        d = c * [1, 1, 0]
        d /= np.linalg.norm(d)
        p, t = pouch(on, c, d)
        out[f'pouch{i}'] = dict(p=p, t=t, paint=4, W=BO(len(p)), kind='leather')
    if which == 'roll':
        tt = old_piece(T, 7476)
        p, t = weld(L['points'], tt)
        p, t = compact(p, t)
        W = near(p)
        q0 = p.copy()
        pp, t2 = subdiv(p, t, 2)
        d, i = cKDTree(q0).query(pp, k=4)
        w = 1 / (d + 1e-3) ** 2
        w /= w.sum(1, keepdims=True)
        ti = cKDTree(L['points'][np.unique(tt)]).query(q0)[1]
        Wq = T.W[np.unique(tt)][ti]
        W = np.einsum('nk,nkj->nj', w, Wq[i])
        arm = [j for j, n in enumerate(T.man.names) if any(x in n for x in ('arm', 'hand', 'finger', 'thumb'))]
        W[:, arm] *= 0.0
        W /= np.maximum(W.sum(1, keepdims=True), 1e-6)
        W = smooth_on(t2, len(W), W, 25)
        out['roll'] = dict(p=pp, t=t2, paint=13, W=W, kind='wool')
    return out


def pouch(on, c, d):
    """a leather cartridge pouch on the belt: a box with rounded corners and a flap"""
    v = trimesh.creation.icosphere(2).vertices
    f = trimesh.creation.icosphere(2).faces
    u = np.array([0, 0, 1.0])
    s = np.cross(d, u)
    q, n = on.hit([c * [0, 0, 1] + d * 0.6], -d)
    m = q[0] + d * 0.022
    b = np.sign(v) * np.abs(v) ** 0.40
    b /= np.maximum(np.abs(b).max(1, keepdims=True) ** 0.3, 1e-6)
    p = m + s * b[:, :1] * 0.040 + u * b[:, 2:] * 0.038 + d * b[:, 1:2] * 0.020
    lid = b[:, 2] > 0.05
    p[lid] += d * 0.0022
    return p, (f if (tri_n(p, f) * (p[f].mean(1) - p.mean(0))).sum() > 0 else f[:, ::-1])


if __name__ == '__main__':
    T = Tailor('SOV')
    GX, o = pickle.load(open('sov_sim.pkl', 'rb'))
    out, on, near = make(o, T)
    out.update(kit(T, on, near, 'roll'))
    import extras
    from types import SimpleNamespace as NS
    from dress import head_size

    c = head_size(NS(T=T, names=T.man.names))
    out.update(extras.sidecap(T, c['cx'], c['front'], c['back'], c['side'], c['z'], 1.800, tilt=0.16, lean=0.06))
    out.update(extras.duffel(T, on, near, noise3))
    pickle.dump((GX, out), open('sov_dress.pkl', 'wb'))
    print({k: (len(v['p']), len(v['t'])) for k, v in out.items()})
