"""What some of them carry and others don't: the side cap, the duffel, the bayonet"""

import numpy as np

from cloth import tri_n
from parts import grid_tris, slab, tube


def sidecap(T, cx, front, back, side, z0, top, tilt=0.12, lean=0.10):
    """a folded cap: an upturned boat, with its turn-up round it"""
    hd = np.eye(T.nb)[T.man.names.index('head')]
    out = {}
    n = 26
    u = np.linspace(-1, 1, n)
    X = np.where(u > 0, cx + (front - cx) * u, cx + (cx - back) * u)
    w = side * np.sqrt(np.clip(1 - np.abs(u) ** 2.5, 0, 1))
    w[[0, -1]] = 0.0004
    base = z0 + 0.030 * u * 0.6
    ridge = top - 0.012 * u**2 - 0.020 * np.clip(np.abs(u) - 0.75, 0, 1) / 0.25 + 0.006 * np.cos(u * 3)
    prof = [(1, 0), (1.01, 0.25), (0.97, 0.5), (0.80, 0.75), (0.45, 0.94), (0.10, 1.0), (0, 0.955)]
    prof = prof + [(-a, b) for a, b in prof[-2::-1]]

    def shell(off, upto, k=1.0):
        P = []
        for a, b in prof:
            P.append(np.stack([X + off * np.sign(u) * np.abs(u) ** 6 * 1.5, a * (w + off), base + (ridge - base) * b], 1))
        return np.stack(P, 1).reshape(-1, 3)

    p = shell(0, None)
    m = len(prof)
    t = grid_tris(n, m)
    c = np.array([cx, 0, z0])
    t = t if (tri_n(p, t) * (p[t].mean(1) - c)).sum() > 0 else t[:, ::-1]
    out['cap'] = (p, t)
    a = np.linspace(-np.pi, np.pi, 49)
    q = []
    ca = np.cos(a)
    us = np.sign(ca) * np.abs(ca) ** 0.9
    xs = np.where(us > 0, cx + (front - cx) * us, cx + (cx - back) * us)
    ws = side * np.sqrt(np.clip(1 - np.abs(us) ** 2.5, 0, 1))
    ys = np.sign(np.sin(a)) * np.maximum(ws, 0.0004)
    zb = z0 + 0.018 * us
    h = 0.052 + 0.018 * np.clip(us - 0.55, 0, 1) / 0.45 + 0.006 * np.clip(-us - 0.6, 0, 1) / 0.4
    d = np.stack([xs - cx, ys, 0 * xs], 1)
    d /= np.linalg.norm(d, axis=1, keepdims=True)
    for off, f in ((0.0015, 0), (0.0055, -0.02), (0.0065, 0.4), (0.0060, 0.8), (0.0050, 1.0), (0.0020, 1.0), (0.0010, 0.8)):
        q.append(np.stack([xs, ys * (1 - 0.10 * max(f, 0)), zb + h * f], 1) + d * off)
    q = [q[0] - d * 0.016 + [0, 0, 0.030], q[0] - d * 0.014 + [0, 0, 0.004]] + q
    p2 = np.stack(q, 1).reshape(-1, 3)
    m = 9
    t2 = grid_tris(49, m)
    s = (tri_n(p2, t2) * np.repeat(d, m, 0)[t2[:, 0]])[np.isin(t2[:, 0] % m, (3, 4, 5))].sum()
    out['cap_turnup'] = (p2, t2 if s > 0 else t2[:, ::-1])
    b = star(np.array([front + 0.0068, 0, zb.max() + 0.040]), 0.0145, 0.0036)
    out['cap_star'] = b
    R = np.array([[np.cos(lean), 0, np.sin(lean)], [0, 1, 0], [-np.sin(lean), 0, np.cos(lean)]])
    r = np.array([[1, 0, 0], [0, np.cos(tilt), -np.sin(tilt)], [0, np.sin(tilt), np.cos(tilt)]])
    c = np.array([cx, 0, z0 + 0.02])
    paint = dict(cap=0, cap_turnup=0, cap_star='star')
    return {
        k: dict(
            p=(v[0] - c) @ (r @ R).T + c + [0, 0.004, 0],
            t=v[1],
            paint=paint[k],
            W=np.tile(hd, (len(v[0]), 1)),
            kind='cloth' if k != 'cap_star' else 'steel',
        )
        for k, v in out.items()
    }


def star(c, r, h):
    """a small enamel star facing forward, raised to its middle"""
    a = np.pi / 2 + np.arange(10) * np.pi / 5
    q = np.where(np.arange(10) % 2 == 0, r, r * 0.42)
    e = c + np.stack([0 * a, q * np.cos(a), q * np.sin(a)], 1)
    p = np.vstack([e, e - [0.003, 0, 0], [c + [h, 0, 0]]])
    i = np.arange(10)
    j = (i + 1) % 10
    t = np.vstack([np.c_[i, j, 0 * i + 20], np.c_[i, i + 10, j], np.c_[j, i + 10, j + 10]])
    return p, (t if tri_n(p, t[:10])[:, 0].sum() > 0 else t[:, [0, 2, 1]])


def duffel(T, on, near, noise3):
    """the soldier's sack: a bag drawn together at the neck by its own strap, both ends over his shoulders"""
    out = {}
    ch = T.man.names.index('chest')
    sp = T.man.names.index('spine_02')
    W0 = np.eye(T.nb)[ch] * 0.8 + np.eye(T.nb)[sp] * 0.2
    import trimesh

    m = trimesh.creation.icosphere(4)
    v = np.array(m.vertices)
    f = np.array(m.faces)
    q, n = on.hit([[-0.6, 0, 1.27]], [1, 0, 0])
    bx = q[0, 0]
    z = v[:, 2]
    r = np.interp(z, [-1, -0.85, -0.4, 0.2, 0.55, 0.8, 0.92, 1.0], [0.35, 0.80, 1.02, 1.0, 0.80, 0.40, 0.17, 0.20]) / np.maximum(
        np.sqrt(1 - np.clip(z, -1, 1) ** 2), 0.12
    )
    r = np.minimum(r, 2.2)
    y = v[:, 1] * r * 0.150
    x = v[:, 0] * r * 0.092
    zz = 1.265 + z * np.where(z > 0, 0.205, 0.165)
    x = np.where(x > 0, x * 0.62, x)
    an = np.arctan2(v[:, 1], v[:, 0])
    pl = np.cos(an * 13 + 2 * noise3(v, 0.6, 4)) * np.clip((z - 0.35) / 0.5, 0, 1) * 0.010
    dr = np.stack([v[:, 0], v[:, 1], 0 * z], 1)
    dr /= np.maximum(np.linalg.norm(dr, axis=1, keepdims=True), 1e-6)
    p = (
        np.stack([bx - 0.058 + x, y, zz], 1)
        + dr * pl[:, None]
        + v * (noise3(p_ := v * 0.12, 0.045, 6) * 0.011 + noise3(p_, 0.02, 8) * 0.004)[:, None]
    )
    p[:, 2] -= 0.012 * np.abs(np.cos(an)) * np.clip(-z, 0, 1)
    f = f if (tri_n(p, f) * (p[f].mean(1) - p.mean(0))).sum() > 0 else f[:, ::-1]
    out['duffel'] = dict(p=p, t=f, paint=6, W=np.tile(W0, (len(p), 1)), kind='canvas')
    nk = np.array([bx - 0.050, 0, 1.262 + 0.165])
    a = np.linspace(-np.pi, np.pi, 15)
    rg = nk + np.stack([0.021 * np.cos(a), 0.024 * np.sin(a), 0.004 * np.sin(2 * a)], 1)
    pr, tr = tube(rg, np.full(15, 0.0065), 8, [0, 0, 1.0], cap=False)
    out['duffel_tie'] = dict(p=pr, t=tr, paint=6, W=np.tile(W0, (len(pr), 1)), kind='canvas')
    for sg, nm in ((-1, 'l'), (1, 'r')):
        # over the shoulder, down the chest's side, back under the arm
        th = np.linspace(np.radians(118), np.radians(-128), 34)
        c = np.array([-0.005, sg * 0.115, 1.335])
        o = c + np.stack([0.5 * np.sin(np.pi / 2 - th) * -1 * -1 * 0 + 0.5 * np.cos(th), 0 * th, 0.5 * np.sin(th)], 1)
        y = sg * np.interp(np.degrees(th), [-128, -70, -20, 40, 95, 118], [0.150, 0.172, 0.165, 0.135, 0.115, 0.070])
        o = np.stack([c[0] + 0.45 * np.cos(th), y, c[2] + 0.45 * np.sin(th) * 0.9], 1)
        dd = np.stack([-np.cos(th), 0 * th, -np.sin(th) * 0.9], 1)
        dd /= np.linalg.norm(dd, axis=1, keepdims=True)
        q, n = on.hit(o, dd)
        ok = np.isfinite(q[:, 0])
        q, n = q[ok], n[ok]
        for _ in range(3):
            q[1:-1] = 0.25 * q[:-2] + 0.5 * q[1:-1] + 0.25 * q[2:]
            n[1:-1] = 0.25 * n[:-2] + 0.5 * n[1:-1] + 0.25 * n[2:]
        q = np.vstack([nk + [0, sg * 0.02, 0.0], q, [bx - 0.05, sg * 0.120, 1.135]])
        n = np.vstack([n[:1], n, n[-1:]])
        n /= np.linalg.norm(n, axis=1, keepdims=True)
        d = np.gradient(q, axis=0)
        d /= np.linalg.norm(d, axis=1, keepdims=True)
        s = np.cross(d, n)
        s /= np.linalg.norm(s, axis=1, keepdims=True)
        pp, tt = slab(q + n * 0.003, s, n, 0.0165, 0.0035)
        W = near(pp)
        arm = [j for j, k in enumerate(T.man.names) if any(x in k for x in ('lowerarm', 'hand', 'finger', 'thumb'))]
        W[:, arm] = 0
        W /= W.sum(1, keepdims=True)
        out['duffel_strap_' + nm] = dict(p=pp, t=tt, paint=6, W=W, kind='canvas')
    return out


def bayonet():
    import guns

    y = guns.Y + 0.0165
    xs = np.linspace(1.150, 1.615, 8)
    r = np.interp(xs, [1.150, 1.19, 1.45, 1.615], [0.0042, 0.0072, 0.0058, 0.0012])
    return {
        'bay_spike': (9, *tube(np.c_[xs, 0 * xs + y, 0 * xs + guns.Z], r, 6, [0, 0, 1.0])),
        'bay_socket': (9, *guns.rod(1.118, 1.176, 0.0122, seg=12)),
        'bay_arm': (9, *guns.block((1.146, guns.Y + 0.006, guns.Z - 0.005), (1.160, y + 0.003, guns.Z + 0.005))),
    }
