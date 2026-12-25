"""An army's rifleman in his finished uniform: edges turned in, collar, pockets, buttons, belt and kit, all at rest.
Usage: python3 dress.py ARMY   (reads <army>_sim.pkl, writes <army>_dress.pkl)"""

import pickle
import sys
import numpy as np
import trimesh
import sailors
from armies import BELT, body, spec
from extras import duffel, sidecap, star
from garment import Tailor, loops, smooth_on, st
from parts import On, dome, grid_tris, slab, tube
from sim import shell_of
from tailor_parts import UP, Bench, cushion, facing_out, joined, noise3, smoothed, turned_in, unit
from cloth import tri_n

NECK_C, NECK_X, NECK_Y = np.array([0.012, 0, 0]), 0.066, 0.071
LR = ((-1, 'l'), (1, 'r'))


# ---------------------------------------------------------------- the uniform itself
def garments(b, o, felt=False):
    """each garment with its open edges turned in"""
    kinds = dict(
        tunic=(0, 'cloth'),
        trousers=(1, 'cloth'),
        boots=('felt', 'wool') if felt else (2, 'kirza'),
        gaiters=(3, 'canvas'),
    )
    for k, (paint, kind) in kinds.items():
        if k not in o:
            continue
        p, t, r, _, W = o[k]
        q, tt, c0, WW = r, t, p, W
        for l in loops(t):
            if len(l) < 25:
                continue
            l = np.array(l)[::-1]
            inward = unit(r[l].mean(0) - r[l])
            d = unit((smooth_on(t, len(r), r, 2)[l] - r[l]).mean(0))
            q, tt = turned_in(q, tt, l, inward, d * 0.022 + inward * 0.006)
            c0, WW = np.vstack([c0, p[l], p[l]]), np.vstack([WW, W[l], W[l]])
        b.put(k, (q, tt), paint, WW, kind, c0=c0)


def neck_base(cut, a):
    ang = np.stack([np.cos(a), np.sin(a), 0 * a], 1)
    base = NECK_C + ang * [NECK_X, NECK_Y, 0]
    base[:, 2] += cut['neck'] + 0.008 - 0.17 * (base[:, 0] - NECK_C[0])
    return ang, base


def collar_weights(b, c, neck=0.55):
    return (1 - neck) * b.near(c) + neck * b.bone(len(c), neck=1.0)


def collar(b, cut):
    """a collar that stands up round his neck and folds down over itself to two points in front"""
    g = cut.get('open', 0.09)
    n = 61
    a = np.linspace(g, 2 * np.pi - g, n)
    ang, base = neck_base(cut, a)
    front = np.minimum(a - g, 2 * np.pi - g - a)
    tall = 0.034 - 0.006 * np.exp(-((front / 0.5) ** 2))
    fall = 0.046 + 0.030 * np.exp(-((front / 0.30) ** 2))
    top = base + ang * -0.003 + UP * tall[:, None]
    reach = base + ang * (0.010 + 0.50 * fall)[:, None]
    # the points lean outwards along his chest
    lean = np.exp(-((front / 0.22) ** 2)) * 0.012 * np.where(a < np.pi, 1, -1)
    reach[:, 1] += lean
    low = top[:, 2] - fall * 0.95
    q, _ = b.on.hit(reach + UP * 0.2, -UP)
    ground = np.where(np.isfinite(q[:, 2]), q[:, 2], low)
    reach[:, 2] = np.maximum(low, ground + 0.0045)
    crest = top + ang * 0.0045 + UP * 0.003
    out1 = crest * 0.62 + reach * 0.38 + ang * 0.0030
    out2 = crest * 0.25 + reach * 0.75 + ang * 0.0022
    P = [
        base - UP * 0.012 + ang * -0.001,
        top * 0.5 + base * 0.5 + ang * -0.0015,
        top,
        crest,
        out1,
        out2,
        reach,
        reach - ang * 0.0012 - UP * 0.0028,
        out1 - ang * 0.004 - UP * 0.0015,
        top + ang * 0.003 - UP * 0.006,
        base + ang * 0.0012 - UP * 0.012,
    ]
    m = len(P)
    p = np.stack(P, 1)
    for k in range(3, 7):
        p[:, k] = smoothed(p[:, k], 2)
    p = p.reshape(-1, 3)
    t = grid_tris(n, m)
    ends = [(i * m, i * m + j + (i == 0), i * m + j + (i > 0)) for i in (0, n - 1) for j in range(1, m - 1)]
    t = np.vstack([t, ends])
    on = np.isin(t[:, 0] % m, (4, 5)) & (t[:, 0] < (n - 1) * m)
    if (tri_n(p, t[on]) * np.repeat(ang, m, 0)[t[on, 0]]).sum() < 0:
        t = t[:, ::-1]
    b.put('collar', (p, t), 0, collar_weights(b, p, 0.40), 'cloth')
    if cut.get('tabs'):
        for sg, nm in LR:
            i = 5 if sg > 0 else n - 6
            c, d = (p.reshape(n, m, 3)[k, 5] * 0.55 + p.reshape(n, m, 3)[k, 4] * 0.45 for k in (i, i + (4 if sg > 0 else -4)))
            f = unit(ang[i] * [1, 1, 0] + UP * 0.75)
            mid = c + (d - c) * np.linspace(-0.35, 1.1, 4)[:, None] + f * 0.0022
            s = unit(np.cross(unit(d - c), f))
            q = slab(mid, np.tile(s, (4, 1)), np.tile(f, (4, 1)), 0.0085, 0.0012)
            b.put('tab_' + nm, q, 'tabs', collar_weights(b, q[0], 0.40), 'board')


def collar_stand(b, cut):
    """a padded collar that stands up round his neck, hooked in front"""
    n, tall, thick = 64, cut['tall'], 0.0042
    ang, base = neck_base(cut, np.arange(n) / n * 2 * np.pi)
    top = base + ang * -0.004 + UP * tall
    # up its outside and down its inside: (how high, how far out)
    P = [base - UP * 0.012 + ang * 0.001]
    for f, off in ((0.02, 0.7), (0.25, 1.0), (0.5, 1.05), (0.75, 1.0), (0.94, 0.6), (1, 0), (0.94, -0.6), (0.6, -0.9), (0.1, -0.9)):
        P.append(base + (top - base) * f + ang * thick * off)
    m = len(P)
    p, t = np.stack(P, 1).reshape(-1, 3), grid_tris(n, m, close_u=True)
    outer = t[np.isin(t[:, 0] % m, (2, 3))]
    if (tri_n(p, outer) * np.repeat(ang, m, 0)[outer[:, 0]]).sum() < 0:
        t = t[:, ::-1]
    b.put('collar', (p, t), 0, collar_weights(b, p), 'cloth')


def shoulder_straps(b, cut):
    """a strap of his own cloth on each shoulder (or a stiff board with piping), buttoned at the collar"""
    board = cut['straps'] == 'board'
    a = np.array((-1, -1, -0.92, -0.5, 0, 0.5, 0.92, 1, 1))
    k = np.array((-0.6, 0.75, 1, 1.05, 1.08, 1.05, 1, 0.75, -0.6))
    m = len(a)
    for sg, nm in LR:
        y = np.linspace(0.082, 0.194, 12)
        w = np.full(12, 0.0245 if board else 0.0225)
        w[:3] = np.array([0.35, 0.78, 0.97]) * w[4]
        lift = 0.0075

        def lay(w, h):
            q = np.stack([np.stack([0.014 + w * x, sg * y, 1.62 + 0 * y], 1) for x in a], 1).reshape(-1, 3)
            s, n = b.on.hit(q, -UP)
            s, n = s.reshape(12, m, 3), n.reshape(12, m, 3)
            for _ in range(3):
                for v in (s, n):
                    v[1:-1] = 0.25 * v[:-2] + 0.5 * v[1:-1] + 0.25 * v[2:]
                    v[:, 1:-1] = 0.25 * v[:, :-2] + 0.5 * v[:, 1:-1] + 0.25 * v[:, 2:]
            n = unit(n)
            p = (s + n * (k * h + lift)[None, :, None]).reshape(-1, 3)
            t = np.vstack(
                [
                    grid_tris(12, m),
                    [(0, j, j + 1) for j in range(1, m - 1)],
                    [(11 * m, 11 * m + j + 1, 11 * m + j) for j in range(1, m - 1)],
                ]
            )
            f = t[: 2 * 11 * (m - 1)]
            return p, (t if (tri_n(p, f) * n.reshape(-1, 3)[f[:, 0]]).sum() > 0 else t[:, ::-1]), s, n

        p, t, s, n = lay(w, 0.0034 if board else 0.0026)
        b.put('board_' + nm, (p, t), 0, b.near(p), 'board', rides=True)
        if board:
            q = lay(w + 0.0024, 0.0018)
            b.put('pipe_' + nm, q[:2], 'piping', b.near(q[0]), 'board', rides=True)
        q = dome(s[1, 4] + n[1, 4] * (lift + 0.0025), n[1, 4], 0.0075, 0.004)
        b.put('btn_' + nm, q, 9, b.near(q[0]), 'steel', rides=True)


def buttons(b, cut):
    for i, z in enumerate(cut['front']):
        q, n = b.on.hit([[0.4, 0.0, z]], [-1, 0, 0])
        if np.isfinite(q[0, 0]):
            c = dome(q[0] + n[0] * (0.0040 if cut['quilt'] else 0.0005), n[0], 0.0085, 0.004)
            b.put(f'btn{i}', c, 9, b.near(c[0]), 'steel', rides=True)


def pockets(b, cut):
    for i, k in enumerate(cut['pockets']):
        for sg, nm in LR:
            o = np.array([0.4, sg * k['y'], k['z'] + k['h']])
            d = np.array([-1, -sg * (0.12 if k['z'] > 1.1 else 0.45), 0.0])
            q, n = b.on.hit([o - unit(d) * 0 + [0, sg * (0.05 if k['z'] < 1.1 else 0.02), 0]], unit(d))
            if not np.isfinite(q[0, 0]):
                continue
            n = unit(n[0] * [1, 1, 0.5])
            pleat = (lambda u: 0.0016 * st(0.30, 0.24, np.abs(u))) if k['pleat'] else (lambda u: 0 * u)
            pt, _, _, own = b.sheet(
                q[0],
                n,
                k['w'],
                2 * k['h'],
                lambda u, v: 0.0022 + pleat(u) + 0.0050 * (1 - u**2) * np.sin(np.pi * np.clip(v, 0, 1)) ** 0.7,
                m=9,
                k=8,
                on=b.on,
            )
            b.put(f'pocket{i}_{nm}', pt, 0, b.near(pt[0]), 'cloth', rides=True, c0=own)
            pt, a, f, own = b.sheet(
                q[0] + UP * 0.006,
                n,
                k['w'] + 0.003,
                k['flap'] * 1.35,
                lambda u, v: 0.0058 + pleat(u) * 0.6 + 0.0050 * (1 - u**2) * v * 0.8,
                m=9,
                k=5,
                on=b.on,
                foot=lambda u: 0.80 + 0.34 * (1 - np.abs(u)),
            )
            b.put(f'flap{i}_{nm}', pt, 0, b.near(pt[0]), 'cloth', rides=True, c0=own)
            if cut.get('pocket_buttons', True):
                c = dome(a[4, 3] + f[4, 3] * 0.0095, f[4, 3], 0.0075, 0.0035)
                b.put(f'btn_p{i}_{nm}', c, 9, b.near(c[0]), 'steel', rides=True)
    if cut.get('map_pocket'):
        q, n = b.legs.hit([[0.5, -0.115, 0.79]], [-1, 0, 0])
        W = b.bone(1, thigh_l=1.0)
        pt, _, _, own = b.sheet(
            q[0],
            unit(n[0] * [1, 1, 0]),
            0.070,
            0.165,
            lambda u, v: 0.003 + 0.008 * (1 - u**2) * np.sin(np.pi * v),
            m=8,
            k=8,
            on=b.legs,
        )
        b.put('map_pocket', pt, 1, np.tile(W, (len(pt[0]), 1)), 'cloth', c0=own)
        pt, _, _, own = b.sheet(
            q[0] + UP * 0.006,
            unit(n[0] * [1, 1, 0]),
            0.073,
            0.050,
            lambda u, v: 0.007 + 0.006 * (1 - u**2) * v,
            m=8,
            k=5,
            on=b.legs,
            foot=lambda u: 0.85 + 0.3 * (1 - np.abs(u)),
        )
        b.put('map_flap', pt, 1, np.tile(W, (len(pt[0]), 1)), 'cloth', c0=own)


def soles(b, boots, felt=False):
    """a sole and heel under each boot, cut round its own foot; a thin flat one under felt"""
    heel, wide, top = (0.003, 0.0015, 0.021) if felt else (0.012, 0.004, 0.032)
    for sg, nm in LR:
        foot, ball = b.H['foot_' + nm], b.H['ball_' + nm]
        f = boots[(boots[:, 1] * sg > 0) & (boots[:, 2] < 0.055)][:, :2]
        ax = unit((ball - foot)[:2])
        sd = np.array([-ax[1], ax[0]])
        c = f.mean(0)
        u, v = (f - c) @ ax, (f - c) @ sd
        us = np.linspace(u.min() + 0.002, u.max() - 0.001, 20)
        hi, lo = (smoothed(np.array([g(v[np.abs(u - x) < 0.012]) for x in us])[:, None], 3)[:, 0] for g in (np.max, np.min))
        mid = (hi + lo) / 2
        hi[[0, -1]], lo[[0, -1]] = mid[[0, -1]] + 0.012, mid[[0, -1]] - 0.012
        ring = np.vstack([np.stack([us, hi + wide], 1), np.stack([us, lo - wide], 1)[::-1]])
        ring[[0, -1], 0] -= wide
        ring[[19, 20], 0] += wide
        R = c + ring[:, :1] * ax + ring[:, 1:] * sd
        n = len(R)
        p = np.vstack(
            [
                np.c_[R, np.full(n, top)],
                np.c_[R + (c - R) * 0.02, np.full(n, top * 0.75)],
                np.c_[R, np.where(ring[:, 0] < -0.045, 0.0, heel)],
            ]
        )
        i = np.arange(n)
        j = (i + 1) % n
        t = [np.c_[i, j, n + i], np.c_[j, n + j, n + i], np.c_[n + i, n + j, 2 * n + i], np.c_[n + j, 2 * n + j, 2 * n + i]]
        e = np.arange(19)
        A, B, C, D = e, e + 1, n - 1 - e, n - 2 - e
        t += [np.c_[2 * n + A, 2 * n + B, 2 * n + C], np.c_[2 * n + B, 2 * n + D, 2 * n + C], np.c_[A, C, B], np.c_[B, C, D]]
        m = trimesh.Trimesh(p, np.vstack(t), process=False)
        trimesh.repair.fix_normals(m)
        t = np.asarray(m.faces)
        w = (st(-0.01, 0.03, (p[:, :2] - ball[:2]) @ ax) * 0.95)[:, None]
        b.put(
            'sole_' + nm,
            (p, t if m.volume > 0 else t[:, ::-1]),
            12,
            b.bone(len(p), **{'foot_' + nm: 1.0}) * (1 - w) + b.bone(len(p), **{'ball_' + nm: 1.0}) * w,
            'sole',
        )


def cuffs(b, o, wrist=0.58):
    """a band sewn round each sleeve's end; wrist: how far in its lining goes, a share of the cuff"""
    p, t, r, _, W = o['tunic']
    for sg, nm in LR:
        a, c = b.H['lowerarm_' + nm], b.H['hand_' + nm]
        x = unit(c - a)
        on = [l for l in loops(t) if len(l) > 15 and r[l][:, 1].mean() * sg > 0.3][0]
        o0 = r[on].mean(0)
        e1 = unit(np.cross(x, UP))
        e2 = np.cross(e1, x)
        q = r[(r[:, 1] * sg > 0.25)] - o0
        s, u, v = q @ x, q @ e1, q @ e2
        n, end = 28, np.median((r[on] - o0) @ x)
        an = np.arange(n) / n * 2 * np.pi
        th = np.arctan2(v, u)
        rings = []
        for back in (0.007, -0.012, -0.030, -0.050):
            w = (np.abs(s - end - min(back, -0.004)) < 0.010) & (np.hypot(u, v) < 0.09)
            R = np.array([np.hypot(u[w], v[w])[np.abs(np.angle(np.exp(1j * (th[w] - k)))) < 0.35].max(initial=0) for k in an])
            R[R == 0] = np.median(R[R > 0])
            rings.append((end + back, smoothed(R[:, None], 3, True)[:, 0]))
        rows = []
        for (at, R), extra in zip(rings, (0.0012, 0.0024, 0.0026, 0.0026)):
            rows.append(o0 + x * at + ((R + extra) * np.cos(an))[:, None] * e1 + ((R + extra) * np.sin(an))[:, None] * e2)
        first, last = rows[0], rows[-1]
        mid = lambda z, k: o0 + x * (np.mean((z - o0) @ x)) + (z - o0 - x * ((z - o0) @ x)[:, None]) * k
        P = np.stack([mid(first, wrist) - x * 0.004, mid(first, 0.93) - x * 0.001] + rows + [mid(last, 0.93) - x * 0.001], 1)
        m = P.shape[1]
        P = P.reshape(-1, 3)
        F = grid_tris(n, m, close_u=True)
        f = F[np.isin(F[:, 0] % m, (3, 4))]
        if (tri_n(P, f) * (P[f].mean(1) - o0 - ((P[f].mean(1) - o0) @ x)[:, None] * x)).sum() < 0:
            F = F[:, ::-1]
        b.put('cuff_' + nm, (P, F), 0, b.near(P), 'cloth')


def cuffs_calm(b, o, T):
    """his bent wrists would leave the cuffs torn at rest: they lie smooth there"""
    p, t, r, x, W = o['tunic']
    k = np.zeros(len(p))
    for sd, sg in (('l', -1), ('r', 1)):
        on = p[:, 1] * sg > 0.3
        k[on] = st(1.42, 1.64, T.arm(p[on], sd))
    d = r - p
    dd = smooth_on(t, len(p), d, 60)
    r = p + d * (1 - k[:, None]) + dd * k[:, None] * 0.22
    # and what is left of the dents of his old painted front
    f = st(0.085, 0.050, np.abs(p[:, 1])) * st(1.29, 1.33, p[:, 2]) * st(1.47, 1.44, p[:, 2]) * (p[:, 0] > 0.05)
    r += (smooth_on(t, len(p), r, 160) - r) * f[:, None]
    o['tunic'] = (p, t, r, x, W)


# ---------------------------------------------------------------- the belt and what hangs from it
def belt(b, k):
    z0 = sum(BELT) / 2
    hw = k['hw']
    an, r = b.ring((z0 - 0.021, z0 - 0.010, z0, z0 + 0.010, z0 + 0.021))
    d = np.stack([np.cos(an), np.sin(an), 0 * an], 1)
    m = d * (r + 0.0035 + k.get('over', 0))[:, None] + UP * z0
    tg = np.gradient(m, axis=0)
    tg[0] = tg[-1] = tg[0] + tg[-1]
    n = unit(np.cross(tg, UP))
    n *= np.sign((n * d).sum(1, keepdims=True))
    paint = {'straps': 4, 'leather': 12}[k['paint']]
    b.put('belt', slab(m - n * 0.001, np.tile(UP, (len(m), 1)), n, hw, 0.0035), paint, b.waist, k['kind'])
    b.belt, b.belt_n, b.belt_z = m, n, z0
    i = len(m) // 2
    q, f = m[i] + n[i] * 0.0035, n[i]
    s = unit(np.cross(UP, f))

    def bar(y0, y1, z_0, z_1, h=0.004):
        mid = q + f * h / 2 + s * (y0 + y1) / 2 + UP * (z_0 + z_1) / 2
        g = trimesh.creation.box((abs(y1 - y0), h, z_1 - z_0))
        return mid + np.array(g.vertices) @ np.array([s, f, UP]), facing_out(
            mid + np.array(g.vertices) @ np.array([s, f, UP]), np.array(g.faces)
        )

    w = hw + 0.003
    if k['buckle'] == 'plate':
        disc = dome(q + f * 0.003, f, 0.017, 0.003, seg=16)
        v = joined(bar(-0.030, 0.030, -w, w, 0.003), disc)
    elif k['buckle'] == 'frame':
        v = joined(
            bar(-0.026, 0.026, w - 0.006, w),
            bar(-0.026, 0.026, -w, -w + 0.006),
            bar(-0.026, -0.020, -w, w),
            bar(0.020, 0.026, -w, w),
            bar(-0.022, 0.004, -0.002, 0.002),
        )
    else:
        v = joined(
            bar(-0.016, 0.016, w - 0.004, w),
            bar(-0.016, 0.016, -w, -w + 0.004),
            bar(-0.016, -0.012, -w, w),
            bar(0.012, 0.016, -w, w),
        )
    b.put('buckle', v, 9, b.waist, 'steel')


def on_belt(b, deg, out=0.0, z=0.0):
    """(place, facing, side) on the belt at an angle from straight ahead, his right positive"""
    an = np.radians(deg)
    i = np.interp(an, np.linspace(-np.pi, np.pi, len(b.belt)), np.arange(len(b.belt)))
    j, f = int(i), i % 1
    q = b.belt[j] * (1 - f) + b.belt[min(j + 1, len(b.belt) - 1)] * f
    n = unit(np.array([np.cos(an), np.sin(an), 0]) * 0.6 + b.belt_n[j] * 0.4)
    n = unit(n * [1, 1, 0])
    return q + n * out + UP * z, n, unit(np.cross(UP, n))


def pouch(b, deg, half, drop=0.0, lid=0.35, pw=0.36):
    """a cartridge pouch: a stiff box with a lid that stands a little proud"""
    q, n, s = on_belt(b, deg, half[1] + 0.003, drop)
    p, t = cushion(q, (s, n, UP), half, pw=pw, sub=2)
    top = (p - q) @ UP > half[2] * (1 - 2 * lid)
    p[top] += n * 0.0022
    return p, t


def pouches(b, name, degs, half, paint, kind, **k):
    b.put(name, joined(*[pouch(b, d, half, **k) for d in degs]), paint, b.waist, kind)


def gear_pouches3(b, k):
    """three small leather pouches each side of the buckle"""
    for sg, nm in LR:
        pouches(b, 'pouches_' + nm, [sg * d for d in (19, 36, 53)], np.array([0.0290, 0.0175, 0.034]), belt_paint(k), k['kind'])


def gear_pouches2(b, k):
    for sg, nm in LR:
        pouches(b, 'pouches_' + nm, [sg * 32], np.array([0.047, 0.021, 0.036]), belt_paint(k), k['kind'])


def gear_clips10(b, k):
    """the rifle belt's ten small pockets"""
    for sg, nm in LR:
        pouches(
            b, 'pouches_' + nm, [sg * d for d in (13, 28, 43, 60, 82)], np.array([0.0205, 0.0135, 0.033]), 4, 'canvas', pw=0.5
        )


def gear_pouches_big(b, k):
    """two big webbing pouches on his chest, for magazines and grenades"""
    for sg, nm in LR:
        q, n = b.side(1.0, sg * 0.60, 1.135)
        s = unit(np.cross(UP, n))
        c = q + n * 0.030
        p, t = cushion(c, (s, n, UP), (0.044, 0.030, 0.092), pw=0.34, sub=3, lump=0.004, seed=5 + sg)
        top = (p - c) @ UP > 0.030
        p[top] += n * 0.0025
        b.put('pouches_' + nm, (p, t), 4, b.bone(len(p), spine_01=0.4, spine_02=0.6), 'canvas')


def belt_paint(k):
    return {'straps': 4, 'leather': 12}[k['paint']]


def gear_packstraps(b, k):
    """the pack's own straps, where he wears no braces"""
    gear_braces(b, {**k, 'braces': 'h'}, 'haversack2')


def gear_braces(b, k, kit=None):
    """straps from the belt over his shoulders, joined on his back"""
    kind, how = k['kind'], k.get('braces', 'y')
    w = 0.0125 if kind == 'leather' else 0.0155 if how == 'h' else 0.0125
    if how == 'x':
        w = 0.0250
    ys = {
        'y': {-62: 0.085, 0: 0.098, 60: 0.100, 90: 0.098, 130: 0.080, 170: 0.030, 185: 0.012, 195: 0.010, 240: 0.009},
        'h': {-62: 0.080, 0: 0.094, 60: 0.102, 90: 0.100, 130: 0.085, 180: 0.068, 240: 0.070},
        'x': {-62: 0.080, 0: 0.095, 60: 0.100, 90: 0.096, 130: 0.060, 165: 0.0, 200: -0.055, 240: -0.080},
    }[how]
    for sg, nm in LR:
        q, m = b.over({d: sg * y for d, y in ys.items()})
        end, n, _ = on_belt(b, np.degrees(np.arctan2(q[0, 1], q[0, 0])), 0.003)
        q[0] = end + UP * 0.012
        p, t = b.strap(q, m, w, 0.0030, lift=0.0030 + 0.0012 * (how != 'h' and sg > 0))
        b.put('brace_' + nm, (p, t), belt_paint(k), b.near(p, arms=False), kind, kit, rides=True)


def hang(b, x, y, z):
    q, n = b.side(x, y, z)
    return q, n, unit(np.cross(n, UP))


def gear_spade(b, k, x=-0.45, y=-0.85):
    """his short spade in its cover, handle down, behind his left hip"""
    q, n, s = hang(b, x, y, 0.93)
    m = q + n * 0.012
    zs = np.linspace(-0.095, 0.09, 9)
    w = 0.072 * np.array([0.55, 0.86, 0.97, 1, 1, 1, 1, 0.99, 0.95])
    kind = k['kind']
    b.put(
        'spade_cover',
        slab(m + zs[:, None] * UP, np.tile(s, (9, 1)), np.tile(n, (9, 1)), w, 0.020),
        belt_paint(k),
        b.hip,
        kind,
        'spade',
    )
    path = m + n * 0.012 + np.linspace(-0.05, -0.335, 10)[:, None] * UP
    b.put(
        'spade_handle',
        tube(path, [0.017, 0.0165, 0.0155, 0.015, 0.015, 0.015, 0.015, 0.0155, 0.019, 0.016], 12, n),
        8,
        b.hip,
        'wood',
        'spade',
    )
    S = []
    for dz in (0.03, -0.06):
        mid = m + n * 0.021 + s * np.linspace(-0.074, 0.074, 7)[:, None] + UP * dz
        mid[[0, -1]] -= n * 0.008
        S.append(slab(mid, np.tile(UP, (7, 1)), np.tile(n, (7, 1)), 0.008, 0.003))
    b.put('spade_straps', joined(*S), 12, b.hip, 'leather', 'spade')


def gear_bottle(b, k, x=-0.50, y=0.78):
    """a water bottle in its cover, on his right hip"""
    q, n, s = hang(b, x, y, 0.93)
    m = q + n * 0.034
    z = np.array([-0.095, -0.09, -0.075, -0.03, 0.02, 0.055, 0.075, 0.085, 0.09, 0.112])
    r = np.array([0.028, 0.045, 0.052, 0.055, 0.055, 0.050, 0.036, 0.020, 0.0135, 0.0135])
    canvas = k['kind'] == 'canvas'
    b.put(
        'bottle',
        tube(m + z[:, None] * UP, r * (1.08 if canvas else 1), 20, n, squash=0.66),
        k.get('bottle', 13),
        b.hip,
        'canvas' if canvas else 'felt',
        'bottle',
    )
    b.put(
        'bottle_cap',
        tube(m + np.array([0.108, 0.112, 0.128, 0.131])[:, None] * UP, [0.0145, 0.0155, 0.0155, 0.012], 12, n),
        9,
        b.hip,
        'steel',
        'bottle',
    )
    a = np.linspace(-np.pi, np.pi, 29)
    S = []
    for dz, rad in ((0.035, 0.0545), (-0.04, 0.0555)):
        rad = rad * (1.08 if canvas else 1)
        ring = m + UP * dz + s * np.cos(a)[:, None] * rad + n * np.sin(a)[:, None] * rad * 0.66
        nn = unit(s * np.cos(a)[:, None] * 0.66 + n * np.sin(a)[:, None])
        S.append(slab(ring - nn * 0.0005, np.tile(UP, (29, 1)), nn, 0.009, 0.0028))
    b.put('bottle_straps', joined(*S), 4, b.hip, 'canvas', 'bottle')


def lid(at, n, h):
    """a thin sheet on a grid of places, its edge turned down into what it lies on"""
    r, c = at.shape[:2]
    p = (at + n * h).reshape(-1, 3)
    t = grid_tris(r, c)
    if (tri_n(p, t) * n.reshape(-1, 3)[t[:, 0]]).sum() < 0:
        t = t[:, ::-1]
    ring = np.r_[np.arange(c), np.arange(1, r) * c + c - 1, (r - 1) * c + np.arange(c - 2, -1, -1), np.arange(r - 2, 0, -1) * c]
    low = (at - n * 0.003).reshape(-1, 3)[ring]
    j = np.arange(len(ring))
    k = (j + 1) % len(ring)
    q = np.vstack([p, low])
    side = np.vstack([np.c_[ring[j], len(p) + j, ring[k]], np.c_[ring[k], len(p) + j, len(p) + k]])
    if (tri_n(q, side) * (q[side].mean(1) - at.reshape(-1, 3).mean(0))).sum() < 0:
        side = side[:, ::-1]
    return q, np.vstack([t, side])


def pack_box(b, name, kit, q, n, half, paint, W, lump=0.006, seed=3, flap=0.55, buckles=2, pw=0.42, kind='canvas'):
    """a canvas bag with its flap and two buckled straps"""
    s = unit(np.cross(n, UP))
    up = unit(np.cross(s, n))
    c = q + n * half[1] * 0.92
    b.put(name, cushion(c, (s, n, up), half, pw=pw, lump=lump, seed=seed), paint, W, kind, kit)
    hx, hy, hz = half
    # the flap lies on the bag: over its top and down its front
    bag = On(b.out[name]['p'], b.out[name]['t'])
    f = np.array([-0.55, 0.0, 0.45, 0.92, 1.03, 1.05, 1.05, 1.04])
    g = np.array([1.02, 1.05, 1.04, 0.98, 0.80, 0.55, 0.25, 1 - 2 * flap])
    ray = unit(n * (hy * f)[:, None] + up * (hz * g)[:, None])
    u = np.array([-0.93, -0.86, -0.5, 0, 0.5, 0.86, 0.93])
    at, m = bag.hit((c + ray[:, None] * 0.4 + s * (u * hx)[None, :, None]).reshape(-1, 3), -np.repeat(ray, len(u), 0))
    at, m = at.reshape(len(f), len(u), 3), m.reshape(len(f), len(u), 3)
    for i in (2, 1, 0, 4, 5, 6):  # (past the bag's round corner: as the place beside it)
        j = i + (1 if i < 3 else -1)
        gone = ~np.isfinite(at[:, i, 0])
        at[gone, i], m[gone, i] = at[gone, j] + s * (u[i] - u[j]) * hx * 0.3, m[gone, j]
    for v in (at, m):
        v[1:-1] = 0.25 * v[:-2] + 0.5 * v[1:-1] + 0.25 * v[2:]
    b.put(name + '_flap', lid(at, unit(m), 0.0035), paint, W, kind, kit)
    if buckles:
        S = []
        for y in ((-0.5, 0.5) if buckles == 2 else (0,)):
            f2 = np.array([1.10, 1.11, 1.10, 1.06, 0.96])
            g2 = np.array([0.55, 0.20, 1 - 2 * flap - 0.06, -0.45, -0.80])
            v = c + s * y * hx + n * (hy * f2)[:, None] + up * (hz * g2)[:, None]
            S.append(slab(v, np.tile(s, (5, 1)), np.tile(n, (5, 1)), 0.0085, 0.0025))
        b.put(name + '_straps', joined(*S), 12 if paint == 12 else 4, W, 'canvas', kit)
    return c, s, up


def gear_bag(b, k, x=-0.15, y=0.95):
    """the bread bag beside his hip"""
    q, n, s = hang(b, x, y, 0.90)
    pack_box(b, 'bag', 'bag', q, n, np.array([0.085, 0.030, 0.092]), 6, b.hip, buckles=1, flap=0.60)


def gear_satchel(b, k):
    """a satchel at his left side on a strap over the other shoulder"""
    q, n, s = hang(b, -0.30, -0.92, 0.915)
    pack_box(
        b, 'satchel', 'satchel', q, n, np.array([0.110, 0.034, 0.092]), k.get('satchel', 6), b.hip, seed=8, buckles=1, flap=0.55
    )
    q, m = b.sash(1, hip=(0.17, 0.985))
    p, t = b.strap(q, m, 0.0125, 0.0025, lift=0.0045, closed=True)
    b.put('satchel_strap', (p, t), 4, strap_weights(b, p), 'canvas', 'satchel', rides=True)


def strap_weights(b, p):
    """on his chest as the cloth goes; at his hip as the bag"""
    w = st(1.08, 1.0, p[:, 2])[:, None]
    return b.near(p, arms=False) * (1 - w) + b.hip(len(p)) * w


def gear_aid(b, k):
    """a first-aid pouch and a folded pair of wire cutters' case on the belt"""
    q, n, s = on_belt(b, 112, 0.016, -0.045)
    b.put('aid', cushion(q, (s, n, UP), (0.040, 0.017, 0.034), pw=0.4, sub=2, lump=0.003), 4, b.hip, 'canvas', 'aid')


def gear_can(b, k):
    """the ribbed gas mask tin slung across the small of his back"""
    q, n = b.side(-1.0, 0.10, 1.128)
    s = unit(np.cross(n, UP))
    ax = unit(s + UP * 0.33)
    c = q + n * 0.056
    x = np.array([-0.130, -0.127, -0.112, -0.110, 0.100, 0.101, 0.104, 0.128, 0.131])
    r = np.array([0.046, 0.054, 0.054, 0.050, 0.050, 0.056, 0.057, 0.057, 0.050])
    a = np.arange(28) / 28 * 2 * np.pi
    rib = np.where((x > -0.111)[:, None] & (x < 0.1005)[:, None], 0.022 * np.sign(np.cos(a * 14)), 0)
    b.put('can', tube(c + x[:, None] * ax, r, 28, n, wob=rib), 'can', b.waist, 'steel', 'can')
    q, m = b.sash(-1, hip=(0.165, 1.055))
    p, t = b.strap(q, m, 0.0100, 0.0022, lift=0.0065, closed=True)
    b.put('can_strap', (p, t), 4, strap_weights(b, p), 'canvas', 'can', rides=True)


def gear_shelter(b, k):
    """a rolled shelter sheet under his shoulder blades with the mess tin above it"""
    q, n = b.side(-1.0, 0, 1.268)
    s = unit(np.cross(n, UP))
    c = q + n * 0.050
    x = np.linspace(-0.155, 0.155, 15)
    path = c + x[:, None] * s - UP * (0.010 * (x / 0.155) ** 2)[:, None]
    a = np.arange(18) / 18 * 2 * np.pi
    lump = (
        noise3(np.stack([np.repeat(x, 18), np.tile(np.cos(a) * 0.05, 15), np.tile(np.sin(a) * 0.05, 15)], 1), 0.04, 9).reshape(
            15, 18
        )
        * 0.06
    )
    b.put(
        'shelter',
        tube(path, 0.048 * np.array([0.80, 0.95, 1, 1, 1, 0.93, 1, 1, 1, 0.93, 1, 1, 1, 0.95, 0.80]), 18, n, wob=lump),
        'shelter',
        b.back,
        'canvas',
        'shelter',
    )
    S = []
    a = np.linspace(-np.pi, np.pi, 21)
    for y in (-0.062, 0.062):
        nn = n * np.cos(a)[:, None] + UP * np.sin(a)[:, None]
        S.append(slab(c + s * y + nn * 0.0465, np.tile(s, (21, 1)), nn, 0.008, 0.003))
    b.put('shelter_straps', joined(*S), belt_paint(k), b.back, k['kind'], 'shelter')
    q, n = b.side(-1.0, 0, 1.375)
    c = q + n * 0.034 + UP * 0.006
    b.put('tin', cushion(c, (s, n, UP), (0.066, 0.032, 0.058), pw=0.40, sub=3), 'can', b.back, 'steel', 'shelter')
    b.put(
        'tin_strap',
        slab(
            c + n * np.array([0.026, 0.034, 0.034, 0.026])[:, None] + UP * np.array([0.058, 0.045, -0.045, -0.056])[:, None],
            np.tile(s, (4, 1)),
            np.tile(n, (4, 1)),
            0.008,
            0.003,
        ),
        belt_paint(k),
        b.back,
        k['kind'],
        'shelter',
    )


def gear_haversack(b, k):
    """the long pack high on his back, his mess tin's pouch on it and a small shovel hung below"""
    q, n = b.side(-1.0, 0, 1.290)
    c, s, up = pack_box(
        b, 'haversack', 'haversack', q, n, np.array([0.098, 0.046, 0.148]), 6, b.back, seed=11, flap=0.62, lump=0.008
    )
    d = c + n * 0.058 + UP * 0.070
    b.put(
        'tin_pouch',
        cushion(d, (s, n, UP), (0.062, 0.022, 0.055), pw=0.42, sub=3, lump=0.004, seed=2),
        6,
        b.back,
        'canvas',
        'haversack',
    )
    z = np.linspace(-0.10, 0.055, 7)
    m = c + n * 0.050 - UP * 0.080
    b.put(
        'shovel_cover',
        slab(
            m + z[:, None] * UP, np.tile(s, (7, 1)), np.tile(n, (7, 1)), 0.052 * np.array([0.45, 0.85, 1, 1, 1, 1, 0.96]), 0.012
        ),
        4,
        b.back,
        'canvas',
        'haversack',
    )
    h = m + n * 0.010 + UP * np.linspace(-0.06, -0.255, 7)[:, None]
    v = tube(h, [0.0125] * 7, 10, n)
    w = tube(h[-1] + s * np.linspace(-0.036, 0.036, 5)[:, None], [0.010, 0.0125, 0.0125, 0.0125, 0.010], 10, n)
    b.put('shovel_handle', joined(v, w), 8, b.back, 'wood', 'haversack')


def gear_smallpack(b, k):
    """the square webbing pack high on his back, a rolled gas cape on top and a tin mug hung from it"""
    q, n = b.side(-1.0, 0, 1.330)
    c, s, up = pack_box(
        b, 'smallpack', 'smallpack', q, n, np.array([0.128, 0.050, 0.130]), 4, b.back, seed=12, flap=0.60, lump=0.006, pw=0.36
    )
    x = np.linspace(-0.125, 0.125, 11)
    a = np.arange(14) / 14 * 2 * np.pi
    b.put(
        'cape',
        tube(
            c + x[:, None] * s + UP * 0.150 - n * 0.006,
            0.030 * np.array([0.8, 1, 1, 0.92, 1, 1, 1, 0.92, 1, 1, 0.8]),
            14,
            n,
            wob=np.cos(a * 3)[None] * 0.05,
        ),
        'shelter',
        b.back,
        'canvas',
        'smallpack',
    )
    m = c + n * 0.070 - UP * 0.095 + s * 0.085
    b.put(
        'mug',
        tube(m + np.array([0.0, 0.002, 0.064, 0.067])[:, None] * UP, [0.031, 0.036, 0.036, 0.038], 14, n),
        'enamel',
        b.back,
        'steel',
        'smallpack',
    )


def gear_haversack2(b, k):
    """a square pack with a blanket rolled over its top and down its sides"""
    q, n = b.side(-1.0, 0, 1.275)
    half = np.array([0.128, 0.050, 0.142])
    c, s, up = pack_box(
        b,
        'haversack',
        'haversack2',
        q,
        n,
        half,
        k.get('pack', 6),
        b.back,
        seed=13,
        flap=0.58,
        lump=0.006,
        kind=k.get('pack_kind', 'canvas'),
    )
    w, h, r = half[0] + 0.026, half[2] + 0.024, 0.052
    path = [(-w, -0.10)] + [(-w, z) for z in np.linspace(-0.04, h - r, 4)]
    path += [(-w + r - r * np.cos(a), h - r + r * np.sin(a)) for a in np.linspace(0.3, 1.3, 4)]
    path += [(x, h) for x in np.linspace(-w + r, w - r, 7)]
    path += [(w - r + r * np.sin(a), h - r + r * np.cos(a)) for a in np.linspace(0.3, 1.3, 4)]
    path += [(w, z) for z in np.linspace(h - r, -0.04, 4)] + [(w, -0.10)]
    path = np.array(path)
    line = c + path[:, :1] * s + path[:, 1:] * UP - n * 0.004
    m = len(line)
    rad = np.full(m, 0.031)
    rad[[0, -1]] = 0.024
    a = np.arange(14) / 14 * 2 * np.pi
    b.put(
        'pack_roll',
        tube(line, rad, 14, n, wob=np.cos(a[None] * 2 + np.arange(m)[:, None] * 0.7) * 0.06),
        13,
        b.back,
        'wool',
        'haversack2',
    )
    S = []
    a = np.linspace(-np.pi, np.pi, 17)
    for i in (3, m // 2, m - 4):
        d = unit(line[min(i + 1, m - 1)] - line[i - 1])
        e = unit(np.cross(d, n))
        nn = n * np.cos(a)[:, None] + e * np.sin(a)[:, None]
        S.append(slab(line[i] + nn * 0.031, np.tile(d, (17, 1)), nn, 0.0075, 0.0028))
    b.put('pack_ties', joined(*S), belt_paint(k) if k['kind'] == 'leather' else 4, b.back, 'leather', 'haversack2')


def soft_roll(b, name, kit, paint, kind, rad, shoulder=-1, hip=(0.175, 1.00), seed=6, ties=2):
    """a blanket (or a sock of rice) rolled long and worn over one shoulder, its ends tied at the other hip"""
    n = 56
    q, m = b.sash(shoulder, top=(0.112, 1.482), hip=hip, n=n)
    r = rad * (
        1
        + 0.10
        * noise3(
            np.stack([np.cos(np.arange(n) / n * 6.283), np.sin(np.arange(n) / n * 6.283), 0 * np.arange(n)], 1) * 0.25, 0.06, seed
        )
    )
    gap = 2  # (the ends come together at the hip)
    r[:gap] *= np.linspace(0.55, 0.92, gap)
    r[-gap:] *= np.linspace(0.92, 0.55, gap)
    path = smoothed(q + m * (r * 0.92)[:, None], 2, True)
    a = np.arange(16) / 16 * 2 * np.pi
    f = np.stack(
        [
            np.repeat(np.cos(np.arange(n) / n * 6.283), 16) * 0.3,
            np.repeat(np.sin(np.arange(n) / n * 6.283), 16) * 0.3,
            np.tile(np.cos(a) * 0.04, n),
        ],
        1,
    )
    wob = noise3(f, 0.035, seed + 1).reshape(n, 16) * 0.07 + (
        np.cos(a[None] * 3 + np.arange(n)[:, None] * 0.25) * 0.035 if kind == 'wool' else 0
    )
    p, t = tube(path, r, 16, m, squash=0.90, wob=wob)
    b.put(name, (p, t), paint, strap_weights(b, p), kind, kit, rides=False)
    S = []
    a = np.linspace(-np.pi, np.pi, 17)
    for i in [3, n - 4] + ([n // 4, 3 * n // 4] if ties > 2 else []):
        d = unit(path[(i + 1) % n] - path[i - 1])
        e = unit(np.cross(d, m[i]))
        nn = m[i] * np.cos(a)[:, None] * 0.9 + e * np.sin(a)[:, None]
        S.append(slab(path[i] + nn * (r[i] * 1.03), np.tile(d, (17, 1)), unit(nn), 0.006, 0.0025))
    p, t = joined(*S)
    b.put(name + '_ties', (p, t), 4, strap_weights(b, p), 'canvas', kit)


def gear_roll(b, k):
    soft_roll(b, 'roll', 'roll', k.get('roll', 13), 'wool', 0.044)


def gear_ricebag(b, k):
    """his rice in a long cloth sock"""
    soft_roll(b, 'ricebag', 'ricebag', 'rice', 'canvas', 0.034, seed=21, ties=4)


def gear_duffel(b, k):
    """the soldier's sack drawn together at the neck, on his back"""
    out = duffel(b.T, b.on, b.near, noise3)
    for name, d in out.items():
        b.put(name, (d['p'], d['t']), d['paint'], d['W'], d['kind'], 'duffel', rides=name.startswith('duffel_strap'))


def gear_bandolier(b, k):
    """cartridges in a cloth bandolier across his chest"""
    q, m = b.sash(1, top=(0.100, 1.475), hip=(0.160, 1.06))
    p, t = b.strap(q, m, 0.024, 0.0030, lift=0.0045, closed=True)
    b.put('bandolier', (p, t), 4, b.near(p, arms=False), 'canvas', 'bandolier', rides=True)
    V = []
    for i in range(5, 34, 4):
        d = unit(q[i + 1] - q[i - 1])
        V.append(
            cushion(
                q[i] + m[i] * 0.015, (unit(np.cross(d, m[i])), m[i], d), (0.026, 0.012, 0.021), pw=0.5, sub=2, lump=0.003, seed=i
            )
        )
    p, t = joined(*V)
    b.put('bandolier_pockets', (p, t), 4, b.near(p, arms=False), 'canvas', 'bandolier')


def gear_bayonet(b, k):
    """a blade fixed under the muzzle (the scabbard hangs empty at his left hip)"""
    q, n, s = hang(b, 0.10, -0.95, 0.925)
    m = q + n * 0.012
    z = np.array([-0.170, -0.165, -0.05, 0.07, 0.105, 0.11])
    b.put(
        'scabbard',
        slab(
            m + UP * z[:, None] - s * (z * 0.10)[:, None],
            np.tile(s, (6, 1)),
            np.tile(n, (6, 1)),
            [0.006, 0.0115, 0.013, 0.014, 0.018, 0.018],
            0.011,
        ),
        12,
        b.hip,
        'leather',
    )


GEAR = {k[5:]: v for k, v in {**globals(), **vars(sailors)}.items() if k.startswith('gear_')}


# ---------------------------------------------------------------- hats
def head(b, name, pt, paint, kind, kit):
    b.put(name, pt, paint, lambda n: b.bone(n, head=1.0), kind, kit)


def tipped(pt, c, tilt=0.0, lean=0.0):
    """turned about his head: tilt to one side, lean back"""
    A = np.array([[np.cos(lean), 0, np.sin(lean)], [0, 1, 0], [-np.sin(lean), 0, np.cos(lean)]])
    B = np.array([[1, 0, 0], [0, np.cos(tilt), -np.sin(tilt)], [0, np.sin(tilt), np.cos(tilt)]])
    return (np.asarray(pt[0]) - c) @ (B @ A).T + c, pt[1]


def head_size(b):
    """where his cap sits: his own skull measured just over the ears"""
    L = b.T.L
    p = L['points'][(L['part'] == b.names.index('head')) & (L['paints'] == 7)]
    q = p[np.abs(p[:, 2] - 1.684) < 0.014]
    lo, hi = q[:, 0].min(), q[:, 0].max()
    return dict(cx=(lo + hi) / 2, front=hi + 0.008, back=lo - 0.008, side=np.abs(q[:, 1]).max() + 0.008, z=1.666)


def hat_sidecap(b, h):
    c = b.crown
    out = sidecap(
        b.T, c['cx'], c['front'], c['back'], c['side'], c['z'], 1.800, tilt=h.get('tilt', 0.10), lean=h.get('lean', 0.06)
    )
    for k in ('cap', 'cap_turnup'):
        head(b, k, (out[k]['p'], out[k]['t']), h.get('paint', 0), 'cloth', 'cap')
    if h.get('badge'):
        q = out['cap_star']['p']
        m = q.mean(0) + [0.002, 0, 0]
        pt = dome(m, np.array([1, 0, 0.12]), 0.0085, 0.003, seg=10)
        head(b, 'badge', pt, 'badge', 'steel', 'cap')


def crown(c, shape, n=40):
    """the cloth of a cap: rings from its band to the middle of its top"""
    a, z0 = np.arange(n) / n * 2 * np.pi, c['z']
    ca, sa = np.cos(a), np.sin(a)
    rx = np.where(ca > 0, c['front'] - c['cx'], c['cx'] - c['back']) + 0.004
    base = np.stack(
        [
            c['cx'] + rx * np.sign(ca) * np.abs(ca) ** 0.92,
            (c['side'] + 0.003) * np.sign(sa) * np.abs(sa) ** 0.92,
            z0 + 0.014 * ca,
        ],
        1,
    )
    mid = np.array([c['cx'] + 0.012, 0, 0])
    if shape == 'four':  # a square top, its corners fore, aft and to each side
        sq = 0.088 / (np.abs(np.cos(a)) ** 1.25 + np.abs(np.sin(a)) ** 1.25) ** (1 / 1.25) * 1.18
        flat = np.stack([mid[0] + sq * ca, sq * sa, np.full(n, z0 + 0.088) + 0.010 * np.abs(np.cos(2 * a)) ** 6], 1)
        rings = [
            base,
            base + [0, 0, 0.030],
            base * 0.45 + flat * 0.55 + [0, 0, 0.004],
            flat,
            flat * [0.97, 0.97, 1] + [0.001, 0, 0.002],
        ]
        k = (0.6, 0.25)
    elif shape == 'knit':
        rings = [
            base,
            base + [0, 0, 0.030],
            mid + (base - mid) * [0.97, 0.97, 0] + UP * (z0 + 0.060),
            mid + (base - mid) * [0.80, 0.80, 0] + UP * (z0 + 0.092),
            mid + (base - mid) * [0.50, 0.50, 0] + UP * (z0 + 0.110),
        ]
        k = (0.22,)
    else:  # a soft field cap: up, a little out, and over
        rings = [
            base,
            base + [0, 0, 0.034],
            mid + (base - mid) * [1.0, 1.0, 0] + UP * (z0 + 0.066),
            mid + (base - mid) * [0.90, 0.90, 0] + UP * (z0 + 0.088),
            mid + (base - mid) * [0.66, 0.66, 0] + UP * (z0 + 0.098),
        ]
        k = (0.33,)
    last = rings[-1]
    top = last[:, 2].max()
    rings += [
        mid * [1, 1, 0]
        + (last - mid) * [q / 0.66, q / 0.66, 0] * (0.66 if shape != 'knit' else 0.8)
        + UP * (top + 0.003 * i + (0.006 if shape == 'knit' else 0))
        for i, q in enumerate(k, 1)
    ]
    P = np.vstack(rings + [np.array([[mid[0], 0, rings[-1][:, 2].max() + 0.002]])])
    m = len(rings)
    t = np.vstack([grid_tris(m, n, close_v=True), [((m - 1) * n + j, (m - 1) * n + (j + 1) % n, m * n) for j in range(n)]])
    P[: m * n] += (unit((P[: m * n] - [mid[0], 0, z0 + 0.03])) * (noise3(P[: m * n], 0.035, 4) * 0.0035)[:, None]) * (
        np.repeat(np.arange(m), n) > 1
    )[:, None]
    # the band's edge is turned in
    low = base + (mid + UP * z0 - base) * [0.05, 0.05, 0]
    k0 = len(P)
    P = np.vstack([P, low, low + UP * 0.02])
    i = np.arange(n)
    j = (i + 1) % n
    t = np.vstack(
        [
            t,
            np.c_[i, k0 + i, j],
            np.c_[j, k0 + i, k0 + j],
            np.c_[k0 + i, k0 + n + i, k0 + j],
            np.c_[k0 + j, k0 + n + i, k0 + n + j],
        ]
    )
    tm = trimesh.Trimesh(P, t, process=False)
    trimesh.repair.fix_winding(tm)
    t = np.asarray(tm.faces)
    return P, facing_out(P, t), base


def visor(c, long=0.052, wide=1.02, drop=0.36, k=11):
    """the peak: a stiff crescent over his eyes"""
    a, z0 = np.linspace(-wide, wide, k), c['z']
    rx = c['front'] - c['cx'] + 0.004
    e = np.stack([c['cx'] + rx * np.cos(a), (c['side'] + 0.003) * np.sin(a), z0 + 0.004 + 0.014 * np.cos(a)], 1)
    out = np.cos(a / wide * np.pi / 2) ** 0.55 * long
    d = unit(np.stack([np.cos(a) * 1.6, np.sin(a) * 0.55, 0 * a], 1))
    rows = [
        e - UP * 0.0,
        e + d * (out * 0.5)[:, None] - UP * (out * drop * 0.42)[:, None],
        e + d * out[:, None] - UP * (out * drop)[:, None],
    ]
    top = np.stack(rows, 1)
    p = np.concatenate([top, (top - UP * 0.003)[:, ::-1]], 1).reshape(-1, 3)
    t = grid_tris(k, 6, close_v=True)
    if tri_n(p, t[(t[:, 0] % 6) == 0])[:, 2].sum() < 0:
        t = t[:, ::-1]
    return p, t


def hat_cap(b, h):
    """a cap with a peak: soft, four-cornered or knitted"""
    w, z0 = b.crown, b.crown['z']
    c = np.array([w['cx'], 0, z0])
    tilt, lean = h.get('tilt', 0.03), h.get('lean', 0.03)
    p, t, base = crown(w, h['shape'])
    head(b, 'cap', tipped((p, t), c, tilt, lean), h.get('paint', 0), 'wool' if h['shape'] == 'knit' else 'cloth', 'cap')
    knit = h['shape'] == 'knit'
    head(
        b,
        'cap_peak',
        tipped(visor(w, 0.040 if knit else 0.052), c, tilt, lean),
        h.get('peak', h.get('paint', 0)),
        h.get('peak_kind', 'cloth'),
        'cap',
    )
    if h.get('flapped') or knit:  # ear flaps buttoned up round it, or the knitted band
        n = len(base)
        q = np.vstack([base[np.arange(n)], base[:1]])
        d = unit((q - [w['cx'], 0, 0]) * [1, 1, 0])
        tall = 0.040 if knit else 0.046
        v = np.stack(
            [
                q + d * 0.0010,
                q + d * 0.0050 + UP * 0.002,
                q + d * 0.0055 + UP * tall * 0.5,
                q + d * 0.0050 + UP * tall,
                q + d * 0.0020 + UP * tall,
            ],
            1,
        )
        P = v.reshape(-1, 3)
        T = grid_tris(n + 1, 5)
        f = T[np.isin(T[:, 0] % 5, (1, 2))]
        if (tri_n(P, f) * np.repeat(d, 5, 0)[f[:, 0]]).sum() < 0:
            T = T[:, ::-1]
        head(b, 'cap_band', tipped((P, T), c, tilt, lean), h.get('paint', 0), 'wool' if knit else 'cloth', 'cap')
    if h.get('badge'):
        q = np.array([w['front'] + 0.008, 0, z0 + 0.050])
        pt = star(q, 0.0125, 0.003) if h['badge'] == 'star' else dome(q, np.array([1, 0, 0.15]), 0.0085, 0.003, seg=10)
        head(b, 'badge', tipped(pt, c, tilt, lean), 'badge', 'steel', 'cap')
    if h.get('neck_flaps'):
        F = []
        for g in (105, 150, 210, 255):
            an = np.radians(g)
            o = np.array([w['cx'] + 0.098 * np.cos(an), 0.084 * np.sin(an), z0 + 0.012])
            n = np.array([np.cos(an), np.sin(an), 0])
            s = np.cross(UP, n)
            z = np.linspace(0, 1, 6)
            m = o + n * (0.004 + 0.028 * z**1.3 + 0.004 * np.sin(z * 7 + g))[:, None] - UP * (0.165 * z)[:, None]
            F.append(slab(m, np.tile(s, (6, 1)), np.tile(n, (6, 1)), 0.044 * (1 + 0.12 * z), 0.0025))
        head(b, 'neck_flaps', tipped(joined(*F), c, tilt, lean), h.get('paint', 0), 'cloth', 'flaps')


def hat_dome(b, h):
    """a plain round steel helmet of our own cut, with its cloth tapes"""
    n = 40
    a = np.arange(n) / n * 2 * np.pi
    c, z0 = np.array([b.crown['cx'] - 0.004, 0, 0]), 1.640
    out = [
        (1.10, 0, 0.0),
        (1.02, 0.012, 0),
        (1.0, 0.030, 0),
        (0.975, 0.055, 0),
        (0.90, 0.085, 0),
        (0.76, 0.112, 0),
        (0.55, 0.130, 0),
        (0.28, 0.140, 0),
    ]
    ell = np.stack([0.128 * np.cos(a), 0.106 * np.sin(a), 0 * a], 1)
    rings = [c + ell * k + UP * (z0 + dz + 0.006 * np.cos(a)[:, None] * (k > 0.9)) for k, dz, _ in out]
    P = np.vstack(rings + [[c + UP * (z0 + 0.143)]])
    m = len(rings)
    t = np.vstack([grid_tris(m, n, close_v=True), [((m - 1) * n + j, (m - 1) * n + (j + 1) % n, m * n) for j in range(n)]])
    k0 = len(P)
    P = np.vstack([P, rings[0] - ell * 0.02 - UP * 0.001, rings[2] - ell * 0.06, rings[4] - ell * 0.06 - UP * 0.004])
    i = np.arange(n)
    j = (i + 1) % n
    t = np.vstack(
        [t, np.c_[i, k0 + i, j], np.c_[j, k0 + i, k0 + j]]
        + [
            x
            for r in (0, n)
            for x in (np.c_[k0 + r + i, k0 + r + n + i, k0 + r + j], np.c_[k0 + r + j, k0 + r + n + i, k0 + r + n + j])
        ]
    )
    tm = trimesh.Trimesh(P, t, process=False)
    trimesh.repair.fix_winding(tm)
    head(b, 'helmet', (P, facing_out(P, np.asarray(tm.faces))), 5, 'helmet', 'helmet')
    if h.get('badge') == 'star':
        q = star(np.array([c[0] + 0.1285, 0, z0 + 0.045]), 0.0135, 0.003)
        head(b, 'helmet_star', q, 'badge', 'steel', 'helmet')
    S = []
    for sg in (-1, 1):
        q = np.array(
            [[0.045, 0.102, 1.655], [0.062, 0.094, 1.61], [0.085, 0.072, 1.555], [0.104, 0.040, 1.532], [0.110, 0, 1.526]]
        ) * [1, sg, 1]
        nn = unit((q - [0.02, 0, 1.60]) * [1, 1, 0.6])
        d = unit(np.gradient(q, axis=0))
        S.append(slab(q, unit(np.cross(d, nn)), nn, 0.0065, 0.002))
    head(b, 'tapes', joined(*S), 4, 'canvas', 'helmet')


# ---- the fur cap: a round cloth crown, a turned-up flap of pile over his brow, and one round his ears and neck that he
# wears tied up on top or let down
BROW = 62  # degrees each side of straight ahead that the front flap goes round


def cap_edge(c, a):
    """(a cap's edge at angles from straight ahead: over his brow, his ears and low on his nape; which way is out there)"""
    ca, sa = np.cos(a), np.sin(a)
    rx = np.where(ca > 0, c['front'] - c['cx'], c['cx'] - c['back']) + 0.004
    z = np.interp(np.abs(np.degrees(a)), [0, 45, 75, 100, 140, 180], [1.690, 1.686, 1.670, 1.660, 1.640, 1.634])
    d = unit(np.stack([ca / rx, sa / (c['side'] + 0.004), 0 * a], 1))
    return np.stack([c['cx'] + rx * ca, (c['side'] + 0.004) * sa, z], 1), d


def pile(c, a, lift, drop, thick, seed, lean=0.0, flare=0.0):
    """a thick strip of pile round his head at angles a: from `lift` over the cap's edge up by `drop` (down, if less than
    nothing), its edges and ends round; lean, flare: how far its far edge comes out"""
    e, d = cap_edge(c, a)
    # once round its section: (along the strip, off the cap), both 0 to 1
    ring = [(0.05, 0.02), (0.0, 0.45), (0.05, 0.85), (0.25, 1.0), (0.5, 1.04), (0.75, 1.0), (0.93, 0.85), (1.0, 0.5), (0.94, 0.08), (0.5, 0.0)]
    n, m = len(a), len(ring)
    end = np.clip(np.minimum(np.arange(n), np.arange(n)[::-1]) / 2.0, 0, 1)
    end = 0.25 + 0.75 * np.sqrt(1 - (1 - end) ** 2)
    P = []
    for v, u in ring:
        off = 0.002 + thick * (0.5 + (u - 0.5) * end) + lean * v + flare * v**2
        P.append(e + d * off[:, None] + UP * (lift + drop * (0.5 + (v - 0.5) * (0.55 + 0.45 * end)))[:, None])
    p = np.stack(P, 1).reshape(-1, 3)
    t = grid_tris(n, m, close_v=True)
    t = np.vstack([t] + [[(k, k + j, k + j + 1) if k == 0 else (k, k + j + 1, k + j) for j in range(1, m - 1)] for k in (0, (n - 1) * m)])
    f = t[np.isin(t[:, 0] % m, (3, 4)) & (t[:, 0] < (n - 1) * m)]
    out = np.repeat(d, m, 0)
    side = (tri_n(p, f) * out[f[:, 0]]).sum() > 0
    q = unit(p - np.repeat(p.reshape(n, m, 3).mean(1), m, 0))
    p = p + q * (noise3(p, 0.011, seed) * 0.0022 + noise3(p, 0.030, seed + 1) * 0.0025)[:, None]
    tm = trimesh.Trimesh(p, t if side else t[:, ::-1], process=False)
    trimesh.repair.fix_winding(tm)
    t = np.asarray(tm.faces)
    return p, t if (tri_n(p, t) * q[t].mean(1)).sum() > 0 else t[:, ::-1]


def cord(path, r=0.0022):
    path = np.asarray(path, float)
    return tube(path, np.full(len(path), r), 6, [0.3, 0.2, 1.0])


def hat_fur(b, h):
    """a round cloth cap faced with pile: ear flaps tied up over its crown (kit helmet) or let down (kit cap)"""
    c, n = b.crown, 44
    a = np.arange(n) / n * 2 * np.pi
    e, d = cap_edge(c, np.angle(np.exp(1j * a)))
    mid = np.array([c['cx'], 0, 0])
    r = (e - mid) * [1, 1, 0]
    rings = [e - UP * 0.004 - d * 0.004, e]
    rings += [mid + r * k + UP * z for k, z in ((1.01, 1.715), (1.0, 1.742), (0.955, 1.766), (0.84, 1.785), (0.62, 1.797), (0.32, 1.803))]
    P, m = np.vstack(rings + [[mid + UP * 1.804]]), len(rings)
    t = np.vstack([grid_tris(m, n, close_v=True), [((m - 1) * n + j, (m - 1) * n + (j + 1) % n, m * n) for j in range(n)]])
    P[2 * n :] += (unit(P[2 * n :] - [c['cx'], 0, 1.70]) * noise3(P[2 * n :], 0.034, 8)[:, None]) * 0.0035
    tm = trimesh.Trimesh(P, t, process=False)
    trimesh.repair.fix_winding(tm)
    head(b, 'fur_crown', (P, facing_out(P, np.asarray(tm.faces))), 0, 'cloth', None)
    w = np.radians(BROW)
    front = pile(c, np.linspace(-w, w, 34), 0.0, 0.074, 0.017, 31, lean=0.002)
    head(b, 'fur_front', front, 'fur', 'fur', None)
    q, f = b.out['fur_front']['p'], np.array([1, 0, 0.08])
    at = q[(np.abs(q[:, 1]) < 0.012) & (np.abs(q[:, 2] - 1.728) < 0.012)][:, 0].max()
    if h.get('badge'):
        head(b, 'cap_star', star(np.array([at - 0.001, 0, 1.728]), 0.0165, 0.0035), 'star', 'steel', 'star')
    # tied up: higher over his ears, where the two flaps meet on the crown
    g = np.linspace(w + 0.02, 2 * np.pi - w - 0.02, 62)
    deg = np.abs(np.degrees(np.angle(np.exp(1j * g))))
    high = np.interp(deg, [60, 72, 90, 112, 135, 180], [0.074, 0.098, 0.112, 0.108, 0.088, 0.080])
    head(b, 'fur_sides', pile(c, g, 0.0, high, 0.018, 41, lean=-0.004), 'fur', 'fur', 'helmet')
    y = np.linspace(-0.066, 0.066, 11)
    bow = [cord(np.stack([0 * y + c['cx'] + 0.004, y, 1.778 + 0.031 * np.cos(y / 0.066 * 1.35)], 1))]
    for sg in (-1, 1):
        s = np.linspace(0, 1, 7)
        bow.append(cord(np.stack([c['cx'] + 0.004 + 0.020 * s, sg * 0.030 * np.sin(s * 2.2), 1.812 - 0.010 * s], 1)))
    head(b, 'fur_ties', joined(*bow), 0, 'cloth', 'helmet')
    # let down: over his ears to the jaw, shorter on his neck
    low = np.interp(deg, [60, 70, 82, 100, 125, 180], [0.052, 0.112, 0.140, 0.140, 0.098, 0.092])
    out = np.interp(deg, [60, 90, 130, 180], [-0.004, -0.006, 0.004, 0.022])
    P, t = pile(c, g, 0.008, -low, 0.013, 51, flare=out)
    head(b, 'fur_down', (P, t), 'fur', 'fur', 'cap')
    # its cloth outside, sewn on along the crown, the pile showing round the edge
    e, d = cap_edge(c, np.angle(np.exp(1j * g)))
    v = np.array([-0.26, -0.18, -0.08, 0.05, 0.25, 0.45, 0.68, 0.90])
    off = np.interp(v, [-0.26, -0.18, -0.08, 0.05, 0.25], [0.0005, 0.0030, 0.0105, 0.0155, 0.0165])
    k = slice(1, -1)
    near = np.interp(np.minimum(np.arange(len(g)), np.arange(len(g))[::-1]), [1, 5], [0.62, 1])  # (closer at its two ends)
    at = np.stack([e + d * (o * near + out * max(x, 0) ** 2)[:, None] + UP * (0.008 - low * x)[:, None] for x, o in zip(v, off)], 1)[k]
    head(b, 'fur_cloth', lid(at, np.repeat(d[k][:, None], len(v), 1), 0.0015), 0, 'cloth', 'cap')
    S = []
    for sg in (-1, 1):
        q = b.out['fur_down']['p']
        q = q[(q[:, 1] * sg > 0.05) & (q[:, 0] > c['cx'] - 0.02)]
        q = q[q[:, 2].argmin()]
        s = np.linspace(0, 1, 7)
        S.append(cord(q + np.stack([0.006 * np.sin(s * 3), sg * 0.004 * s, 0.004 - 0.075 * s], 1)))
    head(b, 'fur_cords', joined(*S), 0, 'cloth', 'cap')


def hats(b, k):
    b.crown = head_size(b)
    for h in k['hats']:
        dict(sidecap=hat_sidecap, cap=hat_cap, dome=hat_dome, fur=hat_fur, **sailors.HATS)[h['kind']](b, h)


def dress(army, T, o):
    k = spec(army)
    cut = k['cut']
    cuffs_calm(None, o, T)
    b = Bench(T, o['tunic'], o['trousers'])
    garments(b, o, cut['felt'])
    collar_stand(b, cut) if cut['collar'] == 'stand' else collar(b, cut)
    cuffs(b, o, 0.25 if cut['quilt'] else 0.58)
    if cut['straps']:
        shoulder_straps(b, cut)
    buttons(b, cut)
    pockets(b, cut)
    b.wear([k for k in b.out if k.startswith(('pocket', 'flap'))])
    soles(b, o['boots'][2], cut['felt'])
    if k['belt']:
        belt(b, k['belt'])
    for g in k['gear']:
        GEAR[g](b, {**(k['belt'] or {}), **k.get('gear_of', {})})
    if cut['vest']:
        sailors.eased(b)
        if 'waistband' not in k['gear']:
            sailors.lining(b)
        sailors.life_jacket(b, cut['vest'])
        sailors.life_ties(b, cut['vest'])
    hats(b, k)
    return b.out


if __name__ == '__main__':
    army = sys.argv[1]
    from man import Man

    T = Tailor(body(army), shell=shell_of(Man(body(army))))
    GX, o = pickle.load(open(f'{army.lower()}_sim.pkl', 'rb'))
    out = dress(army, T, o)
    pickle.dump((GX, out), open(f'{army.lower()}_dress.pkl', 'wb'))
    print(
        army,
        sum(len(v['t']) for v in out.values()),
        {k: len(v['t']) for k, v in out.items() if k not in ('tunic', 'trousers', 'boots', 'gaiters')},
    )
