"""A looser uniform over a soldier's own body shell: made at rest, simulated in the pose he runs in, brought back to rest."""

import time

import fast_simplification as fs
import numpy as np
from skimage.measure import marching_cubes

from cloth import Field, edges, opposite, run, sample, tri_n, vert_n
from man import Man

st = lambda e0, e1, x: (lambda t: t * t * (3 - 2 * t))(np.clip((x - e0) / (e1 - e0), 0, 1))


def smooth_on(t, n, v, its, lam=0.5, keep=None):
    e = edges(t)
    v = v.copy()
    deg = np.bincount(e.ravel(), minlength=n).clip(1)
    sh = (n,) + (1,) * (v.ndim - 1)
    for _ in range(its):
        o = np.zeros_like(v)
        np.add.at(o, e[:, 0], v[e[:, 1]])
        np.add.at(o, e[:, 1], v[e[:, 0]])
        w = v + lam * (o / deg.reshape(sh) - v)
        if keep is not None:
            w[keep] = v[keep]
        v = w
    return v


def compact(p, t, *more):
    u, i = np.unique(t, return_inverse=True)
    return (p[u], i.reshape(-1, 3)) + tuple(m[u] for m in more)


def biggest(p, t, least=0.05):
    from scipy.sparse import coo_matrix
    from scipy.sparse.csgraph import connected_components

    e = edges(t)
    _, l = connected_components(coo_matrix((np.ones(len(e)), (e[:, 0], e[:, 1])), shape=(len(p),) * 2), directed=False)
    c = np.bincount(l[t[:, 0]])
    return t[c[l[t[:, 0]]] > least * c.max()]


def borders(t):
    e = np.vstack([t[:, [0, 1]], t[:, [1, 2]], t[:, [2, 0]]])
    s = np.sort(e, 1)
    u, c = np.unique(s, axis=0, return_counts=True)
    k = {tuple(x) for x in u[c == 1]}
    return [tuple(x) for x in e if tuple(sorted(x)) in k]


def loops(t):
    b = borders(t)
    nx = dict(b)
    out = []
    while nx:
        a, c = nx.popitem()
        l = [a]
        while c in nx:
            l.append(c)
            c = nx.pop(c)
        out.append(l)
    return sorted(out, key=len, reverse=True)


def clip(p, t, val, snap=0.0025):
    """keep where val>0, the triangles split along 0 for a clean edge (val in metres)"""
    v = val(p).copy()
    near = np.abs(v) < snap
    if near.any():
        h = 1e-4
        g = np.stack([(val(p[near] + np.eye(3)[k] * h) - v[near]) / h for k in range(3)], 1)
        p = p.copy()
        p[near] -= (v[near] / np.maximum((g * g).sum(1), 1e-6))[:, None] * g
        v[near] = 0
    s = np.sign(v)[t]
    whole = (s >= 0).all(1) & (s > 0).any(1)
    cross = (s > 0).any(1) & (s < 0).any(1)
    out = [t[whole]]
    P = [p]
    n = len(p)
    mem = {}
    new = []

    def mid(a, b):
        nonlocal n
        k = (min(a, b), max(a, b))
        if k not in mem:
            f = v[a] / (v[a] - v[b])
            P.append((p[a] + (p[b] - p[a]) * f)[None])
            mem[k] = n
            n += 1
        return mem[k]

    for a, b, c in t[cross]:
        q = [a, b, c]
        poly = []
        for i in range(3):
            x, y = q[i], q[(i + 1) % 3]
            if v[x] >= 0:
                poly.append(x)
            if v[x] * v[y] < 0:
                poly.append(mid(x, y))
        for i in range(1, len(poly) - 1):
            new.append((poly[0], poly[i], poly[i + 1]))
    if new:
        out.append(np.array(new))
    return compact(np.vstack(P), np.vstack(out))


class Tailor:
    def __init__(s, name, shell=None, kit_paints=(3, 4, 6, 10, 11, 12, 13), army=None):
        s.man = Man(name)
        s.L = L = s.man.lod()
        s.army = army or name
        P, T = L['points'], L['triangles']
        s.nb = len(s.man.bones)
        s.shell = shell if shell is not None else T[:2793]
        s.W = np.zeros((len(P), s.nb))
        i = np.arange(len(P))
        s.W[i, L['part']] += 1 - L['w2']
        s.W[i, L['part2']] += L['w2']
        s.f = Field(P, s.shell, L['facings'], cell=0.006, near=0.07, pad=0.075)
        S = s.shell
        pc = L['paints'][S]
        m3 = np.where(pc[:, 1] == pc[:, 2], pc[:, 1], pc[:, 0])
        u = np.unique(S)
        s.paint_of = np.where(s.f.src >= 0, m3[np.maximum(s.f.src, 0)], 0)
        s.paint_of[len(s.f.src) - len(u) :] = L['paints'][u]
        s.H = dict(zip(s.man.names, s.man.head))

    def weights(s, p, t, k=24, its=12, sig=0.012):
        d, i = s.f.tree.query(p, k=k, workers=4)
        # (the shell's own samples: nearest points' weights)
        if not hasattr(s, 'Wq'):
            S = s.shell
            T, b = sample(s.L['points'], S, 0.004)
            s.Wq = np.vstack([np.einsum('nk,nkj->nj', b, s.W[S[T]]), s.W[np.unique(S)]])
        w = np.exp(-((d - d[:, :1]) ** 2) / (2 * sig**2))
        W = np.einsum('nk,nkj->nj', w / w.sum(1, keepdims=True), s.Wq[i])
        return smooth_on(t, len(p), W, its)

    def two(s, W):
        o = np.argsort(-W, 1)[:, :2]
        a = np.take_along_axis(W, o, 1)
        w = a[:, 1] / a.sum(1)
        return o[:, 0], o[:, 1], np.minimum(w, 0.5)

    def mats(s, W, GX):
        G, X = GX
        A = np.einsum('nb,bij->nij', W, G)
        c = X - np.einsum('bij,bj->bi', G, s.man.head)
        return A, W @ c

    def arm(s, p, side):
        a, b, c = s.H['upperarm_' + side], s.H['lowerarm_' + side], s.H['hand_' + side]
        u = ((p - a) @ (b - a)) / ((b - a) @ (b - a))
        v = ((p - b) @ (c - b)) / ((c - b) @ (c - b))
        return np.where(v > 0, 1 + v, np.minimum(u, 1))

    def cut(s, offset, keep, cell_target, clips=(), field=None):
        """the surface `offset` (metres, by place) outside the shell, where keep() says; even triangles"""
        f = field or s.f
        g = np.stack(np.meshgrid(*[f.lo[k] + np.arange(f.dim[k]) * f.cell for k in range(3)], indexing='ij'), -1).reshape(-1, 3)
        from scipy.ndimage import gaussian_filter

        D = gaussian_filter(f.d, 1.2)
        v = D - offset(g).reshape(f.dim)
        p, t, _, _ = marching_cubes(v, 0, spacing=(f.cell,) * 3)
        p = p + f.lo
        area = np.linalg.norm(tri_n(p, t), axis=1).sum() / 2
        want = int(area / (cell_target**2 * 0.433))
        if want < len(t) * 0.95:
            q, tt = fs.simplify(p.astype('f4'), t.astype('i4'), target_count=want, agg=2)
            p, t = q.astype(float), tt.astype(int)
        ks = keep(p)
        t = t[ks[t].all(1)]
        t = biggest(p, t)
        p, t = compact(p, t)
        for _ in range(12):  # (even it out along the surface)
            q = smooth_on(t, len(p), p, 1, 0.5)
            n = vert_n(p, t)
            q -= ((q - p) * n).sum(1, keepdims=True) * n
            p = q
        for c in clips:
            p, t = clip(p, t, c)
        t = biggest(p, t)
        p, t = compact(p, t)
        if (tri_n(p, t) * f.m[f.tree.query(p[t].mean(1))[1]]).sum() < 0:
            t = t[:, ::-1]
        return p, t

    def sew(
        s,
        p,
        t,
        GX,
        pin,
        grow,
        gap,
        steps=160,
        iters=12,
        cb=2e-6,
        selfr=0.005,
        bw=None,
        ceil=None,
        other=None,
        grav=9.8,
        fric=0.25,
        seed=0,
        log='',
        wob=0.0015,
        body=None,
        kit=None,
        wsmooth=None,
        collide_smooth=None,
        solid=None,
        ride=None,
    ):
        W = s.weights(p, t)
        if ride is not None:
            W = ride(p, W)
        a, b, w = s.two(W)
        W2 = np.zeros_like(W)
        i = np.arange(len(p))
        W2[i, a] += 1 - w
        W2[i, b] += w
        W2 = smooth_on(t, len(p), W2, 4)
        if wsmooth is not None:
            W2 = smooth_on(t, len(p), W2, wsmooth[1], keep=~wsmooth[0](p))
        A, c = s.mats(W2, GX)
        goal = np.einsum('nij,nj->ni', A, p) + c
        E = edges(t)
        B = opposite(t)
        rng = np.random.default_rng(seed)
        E = E[rng.permutation(len(E))]
        B = B[rng.permutation(len(B))]
        LE = np.linalg.norm(grow(p, p[E[:, 0]], p[E[:, 1]]), axis=1)
        LB = np.linalg.norm(grow(p, p[B[:, 0]], p[B[:, 1]]), axis=1)
        PP, PN = s.man.skin(s.L['points'], s.L['facings'], s.L['part'], s.L['part2'], s.L['w2'], GX)
        if collide_smooth is not None:
            u, inv = np.unique(np.round(s.L['points'], 5), axis=0, return_inverse=True)
            inv = inv.ravel()
            ts = inv[s.shell]
            Wu = np.zeros((len(u), s.nb))
            cnt = np.bincount(inv)
            np.add.at(Wu, inv, s.W)
            Wu /= cnt[:, None]
            on = collide_smooth(u)
            Wu = smooth_on(ts, len(u), Wu, 60, keep=~on)
            A2, c2_ = s.mats(Wu[inv], GX)
            q = np.einsum('nij,nj->ni', A2, s.L['points']) + c2_
            o = on[inv]
            o &= np.isin(np.arange(len(o)), np.unique(s.shell))
            PP = np.where(o[:, None], q, PP)
            nn = vert_n(PP[np.unique(inv, return_index=True)[1]], ts)
            nn *= np.sign((nn[inv][np.unique(s.shell)] * PN[np.unique(s.shell)]).sum())
            PN = np.where(o[:, None], nn[inv], PN)
        key = (id(GX), None if body is None else len(body)) if solid is None else id(solid[0])
        if not hasattr(s, '_pf'):
            s._pf = {}
        if key not in s._pf:
            F = (
                Field(PP, s.shell if body is None else body, PN, cell=0.006, near=0.05)
                if solid is None
                else Field(*solid, cell=0.006, near=0.05)
            )
            C = np.full(F.d.shape, 9.0)
            if kit is not None:
                import trimesh

                k = trimesh.Trimesh(PP, kit, process=False)
                o = F.q + F.m * -0.004
                hit, ray, _ = k.ray.intersects_location(o, F.m, multiple_hits=False)
                h = np.full(len(F.q), 9.0)
                h[ray] = ((hit - o[ray]) * F.m[ray]).sum(1) - 0.004
                h[h > 0.045] = 9
                i = F.tree.query(F.q, k=12, workers=4)[1]
                h = np.where(h < 9, h, h[i].min(1) + 0.004)
                h = np.maximum(h - 0.0025, 0.001)
                s.kit_h = h
                C = np.where(F.idx >= 0, h[np.maximum(F.idx, 0)], 9.0)
            s._pf[key] = (F, C)
        s.pf, Cg = s._pf[key]
        x = goal + vert_n(goal, t) * (rng.random((len(p), 1)) - 0.5) * wob * 2
        pw = pin(p)
        D2, lo2, c2, g2 = (np.zeros((2, 2, 2)), np.zeros(3), 1.0, 0.0) if other is None else other
        T0 = time.time()
        x = run(
            x,
            E,
            LE,
            B,
            LB,
            pw,
            goal,
            s.pf.d,
            Cg,
            s.pf.lo,
            s.pf.cell,
            gap(p),
            steps,
            iters,
            1 / 120,
            1e-9,
            cb,
            grav,
            0.985,
            fric,
            selfr,
            p,
            np.ones(len(p)) if bw is None else bw,
            D2,
            lo2,
            c2,
            g2,
            1.0,
        )
        r = np.linalg.solve(A, (x - c)[..., None])[..., 0]
        # where taking him back to rest has torn the folds apart, ease them toward the cloth as cut
        e = edges(t)
        q = np.linalg.norm(r[e[:, 0]] - r[e[:, 1]], axis=1) / np.maximum(np.linalg.norm(p[e[:, 0]] - p[e[:, 1]], axis=1), 1e-6)
        bad = np.zeros(len(p))
        np.maximum.at(bad, e[:, 0], q)
        np.maximum.at(bad, e[:, 1], q)
        bad = smooth_on(t, len(p), st(1.25, 2.0, bad), 6)
        d = r - p
        r = p + d * (1 - np.clip(bad * 1.6, 0, 1))[:, None] + smooth_on(t, len(p), d, 30) * np.clip(bad * 1.6, 0, 1)[:, None]
        d = r - p
        dd = smooth_on(t, len(p), d, 2)
        r = p + dd
        print(
            log,
            'points',
            len(p),
            'triangles',
            len(t),
            'sim %.1fs' % (time.time() - T0),
            'moved mm',
            (np.linalg.norm(r - p, axis=1) * 1000).mean().round(1),
            flush=True,
        )
        return r, x, W2, goal


def mean_pose(man, clips=('run', 'run_b', 'run_c', 'advance'), n=12, sym=True, flex=True):
    """the pose he spends his time in: the mean of his running and advancing"""
    N = len(man.bones)
    Q = np.zeros((N, 3, 3))
    Mv = np.zeros((N, 3))
    c = 0
    for k in clips:
        for j in range(n):
            G, X = man.pose(k, man.d['clips'][k]['long'] * j / n)
            for i in range(N):
                p = man.parent[i]
                Q[i] += (np.eye(3) if p is None else G[p]).T @ G[i]
                if p is not None:
                    Mv[i] += G[p].T @ (X[i] - X[p]) - (man.head[i] - man.head[p])
            c += 1
    G = []
    X = []
    for i in range(N):
        u, _, v = np.linalg.svd(Q[i])
        q = u @ np.diag([1, 1, np.linalg.det(u @ v)]) @ v
        p = man.parent[i]
        if p is None:
            G.append(q)
            X.append(man.head[i] * 1.0)
            continue
        G.append(G[p] @ q)
        X.append(X[p] + G[p] @ (man.head[i] - man.head[p] + Mv[i] / c * (man.names[i] in ('pelvis', 'weapon'))))
    return np.array(G), np.array(X)
