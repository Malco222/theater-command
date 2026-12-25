"""An army's clothes cut from his body and dropped on him by simulation, in the pose he spends his time in.
Usage: python3 sim.py ARMY [cell] [piece,piece]   (writes <army>_sim.pkl)"""

import copy, os, pickle, sys
import numpy as np
import trimesh
from scipy.interpolate import RegularGridInterpolator
from skimage.measure import marching_cubes
from scipy.spatial import ConvexHull
import sailors
from armies import BELT, body, spec
from garment import Field, Tailor, biggest, clip, compact, loops, mean_pose, smooth_on, st, vert_n


def together(jobs, tag):
    """each piece in a process of its own"""
    for k, f in jobs.items():
        if os.fork() == 0:
            try:
                pickle.dump(f(), open(f'/tmp/piece_{tag}_{k}.pkl', 'wb'))
                os._exit(0)
            except BaseException:
                import traceback

                traceback.print_exc()
                os._exit(1)
    for _ in jobs:
        if os.wait()[1]:
            raise SystemExit('a piece failed')
    return {k: pickle.load(open(f'/tmp/piece_{tag}_{k}.pkl', 'rb')) for k in jobs}


def shell_of(man):
    """the triangles of his body as his file has it: clothes and boots painted on, no hands, no head, no kit"""
    L = man.lod()
    t = L['triangles']
    pc = L['paints'][t]
    skin = np.isin(pc, (7, 46, 47)).any(1)
    first = int(np.nonzero(skin)[0][0])
    return t[:first]


class Dresser:
    def __init__(s, army, cell=0.009, steps=160):
        s.army, s.cell, s.steps, s.cut = army, cell, steps, spec(army)['cut']
        from man import Man

        s.T = T = Tailor(body(army), shell=shell_of(Man(body(army))))
        s.GX = mean_pose(T.man)
        s.S, s.L, s.H, s.f = T.shell, T.L, T.H, T.f
        s.pc = T.L['paints'][s.S]
        z = T.L['points'][s.S].mean(1)[:, 2]
        s.coat = np.isin(s.pc, (0, 1)).all(1) & ((s.pc == 0).any(1) | (z > 1.3))
        s.legs = s.S[(z < 0.83) & ~s.coat | (s.pc == 1).all(1) & (z < 0.83)]
        s.HEM, s.BT = s.cut['hem'], s.cut['leg_top']

    def paint_near(s, p):
        return s.T.paint_of[s.f.tree.query(p, workers=4)[1]]

    def arms(s, p):
        """how much of an arm each point is of, and how far down it"""
        a, u = np.zeros(len(p)), np.zeros(len(p))
        for sd, sg in (('l', -1), ('r', 1)):
            on = p[:, 1] * sg > 0
            k = st(0.15, 0.22, p[:, 1] * sg + (p[:, 2] - 1.35) * 0.25)
            a, u = np.where(on, k, a), np.where(on, s.T.arm(p, sd), u)
        return a, u

    def jacket(s):
        T, L, HEM, cell, blouse = s.T, s.L, s.HEM, s.cell, s.cut['blouse']
        NECK, z0 = s.cut['neck'], (HEM if blouse else BELT[0] - 0.010)
        loose = s.cut['loose']  # (a jumper outside his trousers: nothing holds it in at the waist)

        def off(p):
            a, u = s.arms(p)
            z = p[:, 2]
            full = 0.017 if blouse else 0.012
            waist = 1 if loose else st(BELT[1] + 0.005, BELT[1] + 0.05, z)
            body = 0.004 + 0.006 * st(1.46, 1.36, z) + full * st(1.30, 1.16, z) * waist
            low = 0.001 + 0.018 * st(BELT[0] - 0.002, min(HEM, 0.80) + 0.02, z) * (not blouse)
            body = np.where(
                (z < BELT[1] + 0.05) & (not loose),
                np.where(z > BELT[0] - 0.004, 0.001 + (body - 0.001) * st(BELT[1] + 0.004, BELT[1] + 0.05, z), low),
                body,
            )
            sleeve = 0.005 + 0.010 * st(0.15, 0.7, u) + 0.005 * st(0.8, 1.2, u) - 0.017 * st(1.70, 1.92, u)
            return body * (1 - a) + sleeve * a

        def keep(p):
            _, u = s.arms(p)
            return (np.isin(s.paint_near(p), (0, 1)) | (p[:, 2] < 0.80)) & (p[:, 2] > max(HEM, 0.775) - 0.02) & (u < 1.99)

        def wrist(p):
            a, u = s.arms(p)
            return np.where(a > 0.5, (1.872 - u) * 0.25, 0.05)

        def neck(p):
            return np.where(
                np.abs(p[:, 1]) < 0.14,
                np.maximum(NECK - 0.10 * (p[:, 0] - 0.01) - p[:, 2], np.hypot(p[:, 0] - 0.012, p[:, 1]) - 0.075),
                0.05,
            )

        coat = s.S[s.coat]
        ft = Field(L['points'], coat, L['facings'], cell=0.006, near=0.07, lo=s.f.lo, hi=s.f.hi)
        far = np.abs(ft.d) >= 0.0699
        ft.d[far] = np.where(s.f.d[far] < 0, -0.07, 0.07)
        p, t = T.cut(off, keep, cell, field=ft, clips=(lambda q: q[:, 2] - 0.775, wrist, neck))
        p, t = compact(*clip(p, t, lambda q: np.where(s.arms(q)[0] < 0.5, q[:, 2] - z0, 0.05)))
        p, t = compact(p, biggest(p, t))
        if not blouse:
            p, t = s.skirt(p, t, z0)
        z_low = HEM + 0.012

        def pin(p):
            a, u = s.arms(p)
            z = p[:, 2]
            hold = np.where((z > BELT[0]) & (z < BELT[1]) & (a < 0.5) & (not loose), 1.0, 0)
            if loose:
                hold = np.maximum(hold, 0.25 * (z < z_low) * (a < 0.5))
            elif blouse:
                hold = np.maximum(hold, (z < z_low) * (a < 0.5) * 1.0)
            return np.maximum.reduce(
                [
                    hold,
                    st(1.80, 1.86, u) * (a > 0.5),
                    st(NECK - 0.030, NECK - 0.010, z) * (a < 0.6) * st(0.16, 0.13, np.abs(p[:, 1])),
                    0.012 * (z < BELT[0] - 0.02) * (a < 0.5),
                ]
            )

        def grow(p, A, B):
            e, m = B - A, (A + B) / 2
            a, u = s.arms(m)
            z, ax, H = m[:, 2], np.zeros_like(m), s.H
            for sd, sg in (('l', -1), ('r', 1)):
                on = m[:, 1] * sg > 0
                up, lo = H['lowerarm_' + sd] - H['upperarm_' + sd], H['hand_' + sd] - H['lowerarm_' + sd]
                k = st(0.85, 1.15, u)[:, None]
                ax[on] = ((1 - k) * up / np.linalg.norm(up) + k * lo / np.linalg.norm(lo))[on]
            ax = np.where(a[:, None] > 0.5, ax, np.array([0, 0, 1.0]))
            ax /= np.linalg.norm(ax, axis=1, keepdims=True)
            along = np.where(a > 0.5, 1.10 + 0.10 * st(0.5, 1.1, u), np.where(z > BELT[1], 1.12 if blouse else 1.07, 1.02))
            along = 1 + (along - 1) * s.cut['ease']
            across = np.where(a > 0.5, 1.03, np.where(z > BELT[1], 1.03, 1.05))
            across = 1 + (across - 1) * s.cut['ease']
            q = (e * ax).sum(1, keepdims=True) * ax
            return q * along[:, None] + (e - q) * across[:, None]

        def gap(p):
            return np.where((p[:, 2] < BELT[0] - 0.03) & (s.arms(p)[0] < 0.5) & (not loose), -1.0, 0.0025)

        def chest(q):
            """his old painted clothes have dents and buttons there: the cloth is to lie on a plain chest"""
            return (np.abs(q[:, 1]) < 0.155) & (q[:, 2] > 1.12) & (q[:, 2] < 1.475)

        def hips(q, W):
            # (a hem that hangs free goes with his hips alone: his thighs and his hands beside it would tear it)
            pelvis = np.zeros_like(W)
            pelvis[:, s.T.man.names.index('pelvis')] = 1
            k = (st(1.10, 1.00, q[:, 2]) * (s.arms(q)[0] < 0.5))[:, None]
            return W * (1 - k) + pelvis * k

        r, x, W, _ = T.sew(
            p,
            t,
            s.GX,
            pin,
            grow,
            gap,
            steps=s.steps,
            cb=s.cut['stiff'],
            log='jacket',
            body=s.S[s.coat],
            kit=None,
            wsmooth=(lambda q: (q[:, 2] < BELT[0] + 0.01) & (s.arms(q)[0] < 0.5), 80),
            collide_smooth=chest,
            ride=hips if loose else None,
        )
        if loose:
            r = sailors.calmed(t, r, p, 0.88 * st(1.15, 1.01, p[:, 2]) * (s.arms(p)[0] < 0.5))
        return p, t, r, x, W

    def skirt(s, p, t, z0):
        """below the belt the cut is thrown away and the skirt swept down ring by ring as one cone: no holes, and it does
        not go into the hollow between his legs"""
        HEM, cell, L, cx = s.HEM, s.cell, s.L, 0.02
        sp = L['points'][np.unique(s.S[(s.pc == 0).all(1)])]
        sp = sp[(sp[:, 2] < BELT[1] + 0.02) & (np.abs(sp[:, 1]) < 0.30)]
        zs, th = np.linspace(min(HEM, 0.775), BELT[0], 9), np.linspace(-np.pi, np.pi, 121)
        R = []
        for z in zs:
            q = sp[np.abs(sp[:, 2] - z) < 0.04][:, :2] - [cx, 0]
            h = q[ConvexHull(q).vertices]
            d = np.stack([np.cos(th), np.sin(th)], 1)
            e = np.roll(h, -1, 0) - h
            n = np.stack([e[:, 1], -e[:, 0]], 1)
            n /= np.linalg.norm(n, axis=1, keepdims=True)
            o, k = (h * n).sum(1), d @ n.T
            R.append(np.where(k > 1e-3, o / np.maximum(k, 1e-3), 9).min(1))
        R = np.maximum.accumulate(np.array(R)[::-1], 0)[::-1]
        rf = RegularGridInterpolator((zs, th), R, bounds_error=False, fill_value=None)
        ring = np.array([l for l in loops(t) if abs(p[l][:, 2].mean() - z0) < 0.004 and len(l) > 40][0])
        v = p[ring][:, :2] - [cx, 0]
        an, r0, n = np.unwrap(np.arctan2(v[:, 1], v[:, 0])), np.hypot(*v.T), len(ring)
        K = int(round((z0 - HEM) / (cell * 0.95)))
        even = an[0] + np.sign(an[-1] - an[0]) * np.arange(n) / n * 2 * np.pi
        even += np.mean(an - even)
        rows, P, k0, f = [ring], [p], len(p), []
        for k in range(1, K + 1):
            z = z0 - (z0 - HEM) * k / K
            m = st(0, 12, float(k))
            g = an * (1 - m) + even * m
            w = rf(np.stack([np.full(n, z), np.angle(np.exp(1j * g))], 1)) + 0.004 + 0.016 * st(BELT[0], HEM, z)
            r = r0 + (w - r0) * st(BELT[0] + 0.002, BELT[0] - 0.05, z)
            P.append(np.stack([cx + r * np.cos(g), r * np.sin(g), np.full(n, z)], 1))
            rows.append(np.arange(n) + k0)
            k0 += n
        for a, b in zip(rows[:-1], rows[1:]):
            for i in range(n):
                j = (i + 1) % n
                f += [(a[j], a[i], b[i]), (a[j], b[i], b[j])] if i % 2 else [(a[j], a[i], b[j]), (a[i], b[i], b[j])]
        return np.vstack(P), np.vstack([t, np.array(f)])

    def hips(s):
        """his body's field with bare hips and calves: today's body has the coat's skirt there, one block to the knee"""
        f = copy.copy(s.f)
        x, y, z = (s.f.lo[k] + np.arange(s.f.dim[k]) * s.f.cell for k in range(3))
        k1 = int(np.searchsorted(z, 0.752))
        leg = s.f.d[:, :, k1]
        up = z > z[k1]
        X, Y, Z_ = np.meshgrid(x, y, z[up], indexing='ij')
        rx, ry, cx = (
            np.interp(Z_, [0.80, 0.87, 0.93, 0.98, 1.04], v)
            for v in (
                [0.100, 0.118, 0.130, 0.130, 0.128],
                [0.120, 0.150, 0.164, 0.163, 0.158],
                [-0.004, -0.006, -0.004, 0.004, 0.014],
            )
        )
        close = np.sqrt(np.clip(1 - np.clip((0.925 - Z_) / 0.118, 0, 1) ** 2, 1e-4, 1))
        r = np.hypot((X - cx) / (rx * close), Y / (ry * close))
        seat = (r - 1) * np.minimum(rx, ry) * close
        # each leg goes on up to its hip as it is over the knee, a little fuller
        rise = np.clip((Z_ - z[k1]) / 0.16, 0, 1)
        side = np.sign(Y) + (Y == 0)
        from scipy.ndimage import map_coordinates

        q = np.stack([(X - x[0] + 0.012 * rise) / s.f.cell, (Y - side * 0.006 * rise - y[0]) / s.f.cell])
        thigh = map_coordinates(leg, q.reshape(2, -1), order=1, mode='nearest').reshape(X.shape) + 0.046 * st(0.80, 1.02, Z_)
        a, b, k = thigh, seat, 0.018
        h = np.clip(0.5 + 0.5 * (b - a) / k, 0, 1)
        d = s.f.d.copy()
        d[:, :, up] = np.clip(b + (a - b) * h - k * h * (1 - h), -0.07, 0.07)
        # and plain calves, where his old puttees and buckles stand out
        zs = [0.14, 0.20, 0.26, 0.32, 0.38, 0.44, 0.50]
        low = (z > 0.125) & (z < 0.50)
        X, Y, Z_ = np.meshgrid(x, y, z[low], indexing='ij')
        lean = s.H['foot_r'][0] - 0.018
        cx, cy, r = (
            np.interp(Z_, zs, v)
            for v in (
                [0.015, 0.006, 0.000, -0.004, 0.000, 0.008, 0.018],
                [0.195, 0.190, 0.184, 0.178, 0.172, 0.162, 0.155],
                [0.0430, 0.0450, 0.0520, 0.0605, 0.0675, 0.0710, 0.0770],
            )
        )
        calf = np.hypot(X - cx - lean, np.abs(Y) - cy) - r
        k = st(0.125, 0.150, Z_) * st(0.50, 0.45, Z_)
        d[:, :, low] = np.clip(d[:, :, low] * (1 - k) + calf * k, -0.07, 0.07)
        f.d = d
        return f

    def solid(s, f, lo, hi):
        """what a field holds, as a body in the running pose for cloth to fall on: (points, triangles, facings)"""
        v, t, _, _ = marching_cubes(f.d, 0, spacing=(f.cell,) * 3)
        v = v + f.lo
        ok = (v[:, 2] > lo) & (v[:, 2] < hi) & (np.abs(v[:, 1]) < 0.30)
        v, t = compact(v, t[ok[t].all(1)])
        v, t = compact(v, biggest(v, t))
        n = vert_n(v, t)
        out = v + n * 0.01
        if f.d[tuple(np.clip(((out - f.lo) / f.cell).round().astype(int), 0, np.array(f.dim) - 1).T)].mean() < 0:
            t, n = t[:, ::-1], -n
        W = smooth_on(t, len(v), s.T.weights(v, t), 40, keep=v[:, 2] <= 0.70)
        A, c = s.T.mats(W, s.GX)
        P = np.einsum('nij,nj->ni', A, v) + c
        return P, t, vert_n(P, t)

    def trousers(s):
        T, HEM, BT, blouse, full = s.T, s.HEM, s.BT, s.cut['blouse'], s.cut['full']
        high = blouse or HEM > 0.80  # (a short jacket shows his seat: the trousers go up under it)
        top = 1.034 if blouse else HEM + 0.060 if high else HEM + 0.035
        hips = s.hips() if high or s.cut['leg'] != 'boots' else None

        def off(p):
            z = p[:, 2]
            seat = (
                0.001 + 0.010 * st(1.03, 0.96, z) - 0.004 * st(0.80, 0.76, z) - 0.006 * st(top - 0.05, top - 0.02, z)
                if high
                else 0.004 - 0.016 * st(top - 0.045, top - 0.025, z)
            )
            thigh = 0.014 * full * st(0.735, 0.64, z)
            calf = (
                -0.004 * st(BT + 0.148, BT + 0.048, z)
                + 0.010 * full * st(BT + 0.108, BT + 0.048, z)
                - (0.012 + 0.010 * full) * st(BT + 0.033, BT, z)
            )
            return seat + thigh + calf

        def keep(p):
            return (p[:, 2] < top + 0.03) & (p[:, 2] > BT - 0.025) & (np.abs(p[:, 1]) < 0.30)

        q, t = T.cut(off, keep, s.cell, (lambda p: top - p[:, 2], lambda p: p[:, 2] - BT + 0.006), field=hips)

        def pin(p):
            return np.maximum.reduce(
                [
                    st(top - 0.023, top - 0.009, p[:, 2]),
                    st(BT + 0.012, BT + 0.002, p[:, 2]),
                    0.02 * high * st(0.80, 0.90, p[:, 2]),
                ]
            )

        def grow(p, A, B):
            z = ((A + B) / 2)[:, 2]
            along = 1 + (0.05 + s.cut.get('bag', 0.17) * st(BT + 0.148, BT + 0.048, z)) * s.cut['ease']
            return (B - A) * np.stack([np.full(len(z), 1.05)] * 2 + [along], 1)

        r, x, W, _ = T.sew(
            q,
            t,
            s.GX,
            pin,
            grow,
            lambda p: np.full(len(p), 0.0025),
            steps=s.steps,
            cb=s.cut['stiff'],
            log='trousers',
            body=s.legs,
            wsmooth=(lambda p: p[:, 2] > 0.70, 40),
            solid=s.solid(hips, BT - 0.06, 1.06) if hips is not None else None,
        )
        return q, t, r, x, W

    def boots(s):
        """marching boots to the calf, or a shoe to over the ankle"""
        T, L = s.T, s.L
        high = s.cut['leg'] == 'boots'
        top = s.BT if high else 0.150
        z = L['points'][s.S].mean(1)[:, 2]
        low = s.S[(z < top + 0.06) & np.isin(s.pc, (1, 2, 3, 4)).all(1)]
        bf = Field(L['points'], low, L['facings'], cell=0.006, near=0.07, pad=0.05)
        in_ = 0.011 if s.cut['leg'] == 'slacks' else 0  # (a low shoe: what is over it stays inside his trousers)
        p, t = T.cut(
            lambda p: 0.001 + 0.006 * st(0.17, 0.30, p[:, 2]) - in_ * st(0.080, 0.120, p[:, 2]),
            lambda p: (p[:, 2] < top + 0.02) & (p[:, 2] > 0.02),
            s.cell * (0.8 if high else 0.66),
            field=bf,
            clips=(lambda p: top + 0.004 - p[:, 2], lambda p: p[:, 2] - 0.024),
        )

        def pin(p):
            return np.maximum(st(0.105, 0.075, p[:, 2]), st(top - 0.03, top - 0.012, p[:, 2]))

        def grow(p, A, B):
            z = ((A + B) / 2)[:, 2]
            along = 1.02 + 0.12 * st(0.26, 0.18, z) * st(0.08, 0.11, z) if high else np.full(len(z), 1.02)
            return (B - A) * np.stack([np.full(len(z), 1.01)] * 2 + [along], 1)

        r, x, W, _ = T.sew(
            p, t, s.GX, pin, grow, lambda p: np.full(len(p), 0.0025), steps=s.steps, cb=1e-8, log='boots', wob=0.001, body=low
        )
        return p, t, r, x, W

    def gaiters(s):
        """leggings, anklets or puttees: over the shoe's top and the trousers' ends"""
        T, BT, H = s.T, s.BT, s.H
        foot = H['foot_r']
        f = s.hips()
        wrap = s.cut['leg'] == 'puttees'
        bottom = 0.112 if wrap else 0.078

        def foot_line(p):
            return p[:, 2] - bottom - 0.30 * np.clip(p[:, 0] - foot[0] - 0.035, 0, 0.2)

        p, t = T.cut(
            lambda p: 0.0055 + 0.0015 * st(0.20, 0.30, p[:, 2]),
            lambda p: (p[:, 2] < BT + 0.035) & (p[:, 2] > bottom - 0.02) & (p[:, 0] < foot[0] + 0.13),
            s.cell * 0.75,
            field=f,
            clips=(lambda p: BT + 0.016 - p[:, 2], foot_line),
        )

        def pin(p):
            return np.maximum(0.5 * st(0.03, 0.008, foot_line(p)), st(BT - 0.012, BT + 0.006, p[:, 2]))

        def grow(p, A, B):
            z = ((A + B) / 2)[:, 2]
            return (B - A) * np.stack([np.full(len(z), 1.01)] * 2 + [1.015 + (0 if wrap else 0.05) * st(0.26, 0.18, z)], 1)

        r, x, W, _ = T.sew(
            p,
            t,
            s.GX,
            pin,
            grow,
            lambda p: np.full(len(p), 0.004),
            steps=s.steps,
            cb=1e-8,
            log='gaiters',
            wob=0.0008,
            solid=s.solid(f, 0.055, BT + 0.08),
        )
        return p, t, r, x, W

    def tuck(s, out):
        """the trousers' tops stay under the jacket"""
        if s.cut['blouse'] and not s.cut['loose']:
            return out  # (the blouse's band lies over them as it was cut)
        _, ot, o, _, _ = out['tunic']
        p, t, r, x, W = out['trousers']
        r = r.copy()
        lim = lambda q: q[:, 2] > s.HEM - 0.045
        for _ in range(3):
            M = trimesh.Trimesh(o, ot, process=False)
            n = vert_n(r, t)
            up = lim(r)
            src = r + n * 0.02
            h, ray, _f = M.ray.intersects_location(src[up], -n[up], multiple_hits=False)
            i = np.where(up)[0][ray]
            dd = ((src[i] - h) * n[i]).sum(1)
            near = dd < 0.055
            mv = np.zeros(len(r))
            mv[i[near]] = np.minimum(0, (0.02 - dd[near]) - 0.004) * -1
            mv = np.minimum(-mv, smooth_on(t, len(r), -mv, 3))
            r += n * mv[:, None]
        out['trousers'] = (p, t, r, x, W)
        return out

    def all(s, only=None):
        free = s.cut['leg'] == 'slacks'
        jobs = dict(tunic=s.jacket, trousers=(lambda: sailors.slacks(s)) if free else s.trousers, boots=s.boots)
        if s.cut['leg'] != 'boots' and not free:
            jobs['gaiters'] = s.gaiters
        if only:
            out = together({k: jobs[k] for k in only}, s.army)
            out.update({k: pickle.load(open(f'/tmp/piece_{s.army}_{k}.pkl', 'rb')) for k in jobs if k not in only})
        else:
            out = together(jobs, s.army)
        return s.tuck(out)


if __name__ == '__main__':
    army = sys.argv[1]
    d = Dresser(army, float(sys.argv[2]) if len(sys.argv) > 2 else 0.009)
    o = d.all(sys.argv[3].split(',') if len(sys.argv) > 3 else None)
    pickle.dump((d.GX, o), open(f'{army.lower()}_sim.pkl', 'wb'))
    print(army, {k: (len(v[0]), len(v[1])) for k, v in o.items()})
