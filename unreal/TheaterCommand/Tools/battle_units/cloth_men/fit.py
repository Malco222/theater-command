"""From the dressed man to what the game draws near: his mesh and one picture atlas (relief, weave, open sky; tone, wear,
roughness). python3 fit.py ARMY writes <army>_fit.pkl and <army>_N.png, <army>_M.png."""

import pickle
import sys
import time

import cloths
import numpy as np
import xatlas
from PIL import Image

from bake import closest, raster, rays_ao
from cloth import vert_n
from fewer import fewer, helmet, sewn
from gunview import hard
from man import paints
from outfit import Outfit, budget

N = 2048
WANT = {}
SHARP = {'steel', 'wood', 'sole', 'board', 'leather', 'canvas'}
DENS = dict(
    cloth=1.0,
    kirza=0.8,
    sole=0.55,
    wool=0.8,
    fur=0.95,
    wood=1.05,
    steel=0.9,
    leather=1.0,
    canvas=1.0,
    felt=0.9,
    board=1.3,
    skin=1.0,
    face=1.55,
    kapok=0.9,
    helmet=0.85,
    flat=0.5,
)


def one(d):
    """fewer triangles for one piece; what each new point is on the fine one"""
    want = WANT.get(d['name']) or len(d['t'])
    p, t = sewn(d['p'], d['t']) if d['name'] in ('cap', 'cap_turnup') and want < 100 else (d['p'], d['t'])
    p, t = (helmet if d['name'] == 'helmet' else fewer)(p, t, want)
    hn = d['n'] if 'n' in d else vert_n(d['p'], d['t'])
    if d['kind'] in SHARP:
        q, T, n = hard(p, t)
    else:
        q, T = apart(p, t) if want < len(d['t']) else (p, t)
        n = vert_n(q, T)
    return q, T, n, hn


def apart(p, t):
    """thinned flat, a finger or a crest has its two sides on the same points, which then face nowhere and are drawn
    black: there each triangle gets points of its own"""
    lost = (np.linalg.norm(vert_n(p, t), axis=1) < 0.5)[t]
    t = t.copy()
    q = np.r_[p, p[t[lost]]]
    t[lost] = len(p) + np.arange(lost.sum())
    used, k = np.unique(t, return_inverse=True)
    return q[used], k.reshape(-1, 3)


def near_on(q, nq, d, hn, k=8):
    from scipy.spatial import cKDTree

    t = d['t']
    o = np.argsort(t.ravel(), kind='stable')
    st = np.zeros(len(d['p']) + 1, np.int64)
    np.add.at(st, t.ravel() + 1, 1)
    st = np.cumsum(st)
    inc = o // 3
    if '_kd' not in d:
        d['_kd'] = cKDTree(d['p'])
    _, c = d['_kd'].query(q, k=min(k, len(d['p'])), workers=4)
    T, B = closest(q, nq, d['p'], t, hn, c.reshape(len(q), -1), st, inc)
    bad = T < 0
    if bad.any():
        T[bad] = inc[st[c.reshape(len(q), -1)[bad, 0]]]
        B[bad] = 1 / 3
    return T, B


def flatter(e, c0):
    """the shape a garment's picture is cut from: half as sewn, half as worn (as sewn alone, a triangle can have no width, and gets no place)"""
    return (np.einsum('nk,nkj->nj', e['B'], c0[e['d']['t'][e['T']]]) + e['p']) / 2


def unwrap(parts):
    """parts: (shape for the cut, t, scale); one atlas. Gives uv per new point, which old point it was, triangles"""
    at = xatlas.Atlas()
    for p, t, n in parts:
        at.add_mesh(p.astype('f4'), t.astype('u4'), n.astype('f4'))
    co = xatlas.ChartOptions()
    co.max_cost = 3.2
    co.max_iterations = 2
    co.normal_seam_weight = 1.0
    co.straightness_weight = 4.0
    po = xatlas.PackOptions()
    po.padding = 3
    po.resolution = N
    po.bilinear = True
    po.create_image = False
    at.generate(co, po)
    return at


def calm(v, xs, ys, N, least, cell=4, size=11):
    """no blots: a small place much darker than all round it (a fold's inside, seen through) is lit nearly as they are"""
    from scipy.ndimage import median_filter, distance_transform_edt

    n = N // cell
    i = (ys // cell, xs // cell)
    a = np.zeros((n, n))
    k = np.zeros((n, n))
    np.add.at(a, i, v)
    np.add.at(k, i, 1)
    has = k > 0
    a[has] /= k[has]
    iy, ix = distance_transform_edt(~has, return_distances=False, return_indices=True)
    return np.maximum(v, median_filter(a[iy, ix], size)[i].astype(v.dtype) - least)


class Fit:
    def __init__(s, o):
        s.o = o
        s.man = o.man
        s.army = o.army
        s.L = o.L
        s.P = o.pieces
        s.Wo = o.bind
        s.old = [
            dict(name=k, ids=np.unique(s.L['triangles'][tr]), tr=np.asarray(tr), kind=kind) for k, (tr, kind, _) in o.keep.items()
        ]
        WANT.clear()
        WANT.update({d['name']: budget(d['name'])[0] for d in s.P})

    def low(s):
        """fewer points, then where the picture is cut"""
        t0 = time.time()
        s.new = []
        for d in s.P:
            q, T, n, hn = one(d)
            s.new.append(dict(d=d, p=q, t=T, n=n, hn=hn, kind=d['kind'], name=d['name']))
        for o in s.old:
            r = np.full(len(s.L['points']), -1)
            r[o['ids']] = np.arange(len(o['ids']))
            t = r[s.L['triangles'][o['tr']]][:, ::-1]
            s.new.append(
                dict(d=None, old=o, p=s.L['points'][o['ids']], t=t, n=s.L['facings'][o['ids']], kind=o['kind'], name=o['name'])
            )
        sh = []
        for e in s.new:
            if e['d'] is not None:
                e['T'], e['B'] = near_on(e['p'], e['n'], e['d'], e['hn'])
                c0 = e['d']['c0']
                q = flatter(e, c0) if e['name'] in ('tunic', 'trousers', 'boots') else e['p']
                cn = vert_n(q, e['t']) if e['name'] in ('tunic', 'trousers', 'boots') else e['n']
            else:
                q, cn = e['p'], e['n']
            k = DENS[e['kind']]
            sh.append((q * k, e['t'], cn))
        print('low', sum(len(e['t']) for e in s.new), round(time.time() - t0, 1))
        t0 = time.time()
        at = unwrap(sh)
        print(
            'cut',
            at.width,
            at.height,
            'used',
            round(at.utilization if not hasattr(at.utilization, '__len__') else at.utilization[0], 3),
            'charts',
            at.chart_count,
            'sheets',
            at.atlas_count,
            round(time.time() - t0, 1),
        )
        for i, e in enumerate(s.new):
            v, T, uv = at.get_mesh(i)
            v = v.astype(int)
            e['v'] = v
            e['t2'] = T.astype(int)
            e['uv'] = np.array(uv, float)
            e['p2'] = e['p'][v]
            e['n2'] = e['n'][v]
            if at.width != at.height:
                e['uv'] = e['uv'] * [at.width / max(at.width, at.height), at.height / max(at.width, at.height)]
        s.at = at

    A = None

    def choice(s, name):
        """what only some of them carry, and what is before his eyes, throws no baked shade on the rest"""
        name = name.split('#')[0]
        return name in ('eyes', 'sling') or s.o.kit_of(name) is not None

    def sky(s):
        """how much open sky each fine point sees, near and wide"""
        ms = [(e['d']['p'], e['d']['t']) if e['d'] is not None else (e['p'], e['t']) for e in s.new if not s.choice(e['name'])]
        jobs = [(e['d']['p'], e['hn']) if e['d'] is not None else (e['p'], e['n']) for e in s.new]
        import multiprocessing as mp

        def work(a):
            p, m = jobs[a]
            m = m / (np.linalg.norm(m, axis=1, keepdims=True) + 1e-12)
            return rays_ao(p, m, ms, 40, 0.26, a), rays_ao(p, m, ms, 24, 0.035, a + 99, 0)

        global _w
        _w = work
        with mp.get_context('fork').Pool(4) as pl:
            A = pl.map(_go, sorted(range(len(jobs)), key=lambda a: -len(jobs[a][0])), 1)
        A = dict(zip(sorted(range(len(jobs)), key=lambda a: -len(jobs[a][0])), A))
        return A

    def bake(s, N=N):
        """normal (rg), weave (b), sky (a); tone x2 (rgb), roughness (a)"""
        t0 = time.time()
        off = 0
        P = []
        NN = []
        UV = []
        T = []
        O = []
        for i, e in enumerate(s.new):
            P.append(e['p2'])
            NN.append(e['n2'])
            UV.append(e['uv'])
            T.append(e['t2'] + off)
            O.append(np.full(len(e['t2']), i))
            off += len(e['p2'])
        P, NN, UV, T, O = map(np.concatenate, (P, NN, UV, T, O))
        tid, bar = raster(UV, T, N)
        ys, xs = np.nonzero(tid >= 0)
        k = tid[ys, xs]
        b = bar[ys, xs].astype(float)
        q = np.einsum('nk,nkj->nj', b, P[T[k]])
        n = np.einsum('nk,nkj->nj', b, NN[T[k]])
        n /= np.linalg.norm(n, axis=1, keepdims=True) + 1e-12
        print('texels', len(q), round(len(q) / N / N, 3), round(time.time() - t0, 1))
        # the open sky at each fine point
        if s.A is not None:
            A = {i: s.A[e['name'].split('#')[0]] for i, e in enumerate(s.new)}
        else:
            A = s.sky()
        print('sky', round(time.time() - t0, 1))
        M = len(q)
        hn = n.copy()
        h = np.zeros(M, 'f4')
        c = np.ones(M, 'f4')
        r = np.full(M, 0.9, 'f4')
        w = np.zeros(M, 'f4')
        ao = np.ones(M, 'f4')
        cav = np.ones(M, 'f4')
        fade = np.zeros(M, 'f4')
        dirt = np.zeros(M, 'f4')
        o = O[k]
        for i, e in enumerate(s.new):
            m = np.nonzero(o == i)[0]
            if not len(m):
                continue
            a0, a1 = A[i]
            if e['d'] is not None:
                d = e['d']
                TT, B = near_on(q[m], n[m], d, e['hn'])
                F = d['t'][TT]
                g = np.einsum('nk,nkj->nj', B, e['hn'][F])
                g /= np.linalg.norm(g, axis=1, keepdims=True) + 1e-12
                if e['kind'] not in SHARP:
                    hn[m] = g
                c0 = np.einsum('nk,nkj->nj', B, d['c0'][F])
                ao[m] = np.maximum((B * a0[F]).sum(1), 0.34)
                cav[m] = np.maximum((B * a1[F]).sum(1), 0.55)
            else:
                F = T[k[m]] - (np.cumsum([0] + [len(x['p2']) for x in s.new]))[i]
                F = e['v'][F]
                c0 = q[m]
                ao[m] = (b[m] * a0[F]).sum(1)
                cav[m] = (b[m] * a1[F]).sum(1)
            if e['kind'] in ('cloth', 'canvas', 'wool'):
                ao[m], cav[m] = calm(ao[m], xs[m], ys[m], N, 0.10), calm(cav[m], xs[m], ys[m], N, 0.10)
            h[m], c[m], r[m], w[m] = cloths.detail(e['kind'], e['name'].split('#')[0], c0, n[m], s.man, s.o.cut)
            fade[m], dirt[m] = cloths.wear(e['kind'], e['name'].split('#')[0], q[m], hn[m], ao[m], cav[m], s.o.cut)
        print('detail', round(time.time() - t0, 1))
        # slope of the small heights, along the picture, inside each piece of it
        img = np.zeros((N, N), 'f4')
        img[ys, xs] = h
        own = np.full((N, N), -1, np.int32)
        own[ys, xs] = o

        def slope(ax):
            f = np.roll(img, -1, ax)
            g = np.roll(img, 1, ax)
            a = np.roll(own, -1, ax) == own
            bb = np.roll(own, 1, ax) == own
            return np.where(a & bb, (f - g) / 2, np.where(a, f - img, np.where(bb, img - g, 0)))[ys, xs] * N

        hu, hv = slope(1), slope(0)
        e1 = P[T[k, 1]] - P[T[k, 0]]
        e2 = P[T[k, 2]] - P[T[k, 0]]
        d1 = UV[T[k, 1]] - UV[T[k, 0]]
        d2 = UV[T[k, 2]] - UV[T[k, 0]]
        X1 = np.cross(e2, n)
        X2 = np.cross(n, e1)
        vol = (np.cross(e1, e2) * n).sum(1)
        sg = np.where(np.abs(vol) < 1e-14, 1e-14, vol)[:, None]
        TT = (X1 * d1[:, :1] + X2 * d2[:, :1]) / sg
        BB = (X1 * d1[:, 1:] + X2 * d2[:, 1:]) / sg  # true slopes of u and v
        lim = 0.9
        dv = TT * hu[:, None] + BB * hv[:, None]
        l = np.linalg.norm(dv, axis=1, keepdims=True)
        dv *= np.tanh(l / lim) * lim / np.maximum(l, 1e-9)
        g = hn - dv
        g /= np.linalg.norm(g, axis=1, keepdims=True)
        sc = 1 / np.sqrt(np.maximum((TT**2).sum(1), (BB**2).sum(1)))[:, None]
        Tn, Bn = TT * sc, BB * sc
        a = (g * n).sum(1)
        g = g + n * np.clip(0.18 - a, 0, None)[:, None]
        g /= np.linalg.norm(g, axis=1, keepdims=True)
        a = (g * n).sum(1)
        gt = (g * Tn).sum(1)
        gb = (g * Bn).sum(1)
        tt = (Tn * Tn).sum(1)
        tb = (Tn * Bn).sum(1)
        bb = (Bn * Bn).sum(1)
        de = tt * bb - tb * tb
        de = np.where(de < 1e-4, 1e-4, de)
        x = (gt * bb - gb * tb) / de
        y = (gb * tt - gt * tb) / de
        l = np.sqrt(x * x + y * y + a * a)
        x /= l
        y /= l
        x = np.clip(x, -0.98, 0.98)
        y = np.clip(y, -0.98, 0.98)
        cl = np.clip(ao, 0, 1)
        tone = c * (0.42 + 0.58 * np.clip(cl * 1.35, 0, 1)) * (0.80 + 0.24 * np.clip((cav - 0.55) / 0.45, 0, 1.0))
        s.N = np.zeros((N, N, 4), 'f4')
        s.M = np.zeros((N, N, 4), 'f4')
        s.N[..., :2] = 0.5
        s.M[...] = 0.5
        s.N[ys, xs] = np.stack([x * 0.5 + 0.5, y * 0.5 + 0.5, w, np.clip(ao, 0, 1)], 1)
        s.M[ys, xs] = np.stack([np.sqrt(np.clip(tone, 0, 4)) * 0.5, fade, dirt, r], 1)
        s.pad(tid >= 0)
        print('baked', round(time.time() - t0, 1))

    def colour(s, e):
        c = paints(s.army, s.man)
        return c[e['d']['paint']] if e['d'] is not None else c[int(np.bincount(s.L['paints'][e['old']['ids']]).argmax())]

    def pad(s, has):
        """carry each piece's edge outwards, so no seam shows when the picture is seen small"""
        from scipy.ndimage import distance_transform_edt as E

        _, (iy, ix) = E(~has, return_indices=True)
        s.N = s.N[iy, ix]
        s.M = s.M[iy, ix]

    def save(s, stem):
        for k in ('N', 'M'):
            Image.fromarray((getattr(s, k) * 255 + 0.5).astype('u1'), 'RGBA').save(f'{stem}_{k}.png', compress_level=1)


def _go(a):
    return _w(a)


if __name__ == '__main__':
    army = sys.argv[1]
    o = Outfit(army)
    f = Fit(o)
    f.low()
    f.bake()
    f.save(army.lower())
    for e in f.new:
        if e['d'] is not None:
            e['d'].pop('_kd', None)
    pickle.dump(f.new, open(f'{army.lower()}_fit.pkl', 'wb'))
