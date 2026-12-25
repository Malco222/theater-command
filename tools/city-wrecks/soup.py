"""Triangles and what the wrecks' maker does with them (make.py): plain numpy, and Blender's module (pip install bpy) for cutting one solid out of
another and for thinning. x forward, y left, z up, metres; the models' files have y right, so it is turned as they are read and written."""
import numpy as np

import bpy  # noqa: F401  (bpy before mathutils)
import bmesh
from mathutils import Vector
from mathutils.bvhtree import BVHTree


class Soup:
    """Points, triangles, and for each triangle what it is made of (Stuff's names)."""

    def __init__(self, P=None, T=None, S=None):
        self.P = np.zeros((0, 3)) if P is None else np.asarray(P, float).reshape(-1, 3)
        self.T = np.zeros((0, 3), int) if T is None else np.asarray(T, int).reshape(-1, 3)
        self.S = np.zeros(0, "U8") if S is None else np.asarray(S, "U8")

    def put(self, P, T, stuff=None):
        P, T = np.asarray(P, float).reshape(-1, 3), np.asarray(T, int).reshape(-1, 3)
        S = np.full(len(T), stuff, "U8") if isinstance(stuff, str) else np.asarray(stuff, "U8")
        self.T = np.vstack([self.T, T + len(self.P)])
        self.P = np.vstack([self.P, P])
        self.S = np.concatenate([self.S, S])
        return self

    def add(self, other):
        return self.put(other.P, other.T, other.S)

    def keep(self, mask):
        return Soup(self.P, self.T[mask], self.S[mask]).tidy()

    def tidy(self):
        used, at = np.unique(self.T, return_inverse=True)
        return Soup(self.P[used], at.reshape(-1, 3), self.S)

    def only(self, *stuffs):
        return self.keep(np.isin(self.S, stuffs))

    def less(self, *stuffs):
        return self.keep(~np.isin(self.S, stuffs))

    def mids(self):
        return self.P[self.T].mean(1)

    def weld(self, near=1e-4):
        """Points of one place made one, triangles gone to nothing or laid twice dropped."""
        key = np.round(self.P / near).astype(np.int64)
        _, first, at = np.unique(key, axis=0, return_index=True, return_inverse=True)
        T = at.ravel()[self.T]
        ok = (T[:, 0] != T[:, 1]) & (T[:, 1] != T[:, 2]) & (T[:, 0] != T[:, 2])
        s = Soup(self.P[first], T[ok], self.S[ok])
        _, once = np.unique(np.sort(s.T, axis=1), axis=0, return_index=True)
        return s.keep(np.isin(np.arange(len(s.T)), once))


def turned(yaw=0.0, pitch=0.0, roll=0.0):
    """Degrees: yaw to the left, pitch nose down, roll onto the right side."""
    a, b, c = np.radians([yaw, pitch, roll])
    Z = np.array([[np.cos(a), -np.sin(a), 0], [np.sin(a), np.cos(a), 0], [0, 0, 1]])
    Y = np.array([[np.cos(b), 0, np.sin(b)], [0, 1, 0], [-np.sin(b), 0, np.cos(b)]])
    X = np.array([[1, 0, 0], [0, np.cos(c), -np.sin(c)], [0, np.sin(c), np.cos(c)]])
    return Z @ Y @ X


def moved(s, at=(0, 0, 0), about=(0, 0, 0), **turn):
    about = np.asarray(about, float)
    return Soup((s.P - about) @ turned(**turn).T + about + np.asarray(at, float), s.T, s.S)


# ---------------------------------------------------------------- solids

def box(lo, hi, stuff):
    lo, hi = np.minimum(lo, hi), np.maximum(lo, hi)
    P = np.array([[(lo, hi)[i][0], (lo, hi)[j][1], (lo, hi)[k][2]] for k in (0, 1) for j in (0, 1) for i in (0, 1)])
    T = [(0, 2, 1), (1, 2, 3), (4, 5, 6), (5, 7, 6), (0, 1, 4), (1, 5, 4), (2, 6, 3), (3, 6, 7), (0, 4, 2), (2, 4, 6), (1, 3, 5), (3, 7, 5)]
    return Soup().put(P, T, stuff)


def bar(a, b, wide, thick, stuff, up=(0, 0, 1)):
    """A bar of a rectangular section from a to b."""
    a, b = np.asarray(a, float), np.asarray(b, float)
    d = b - a
    long = np.linalg.norm(d)
    d = d / long
    side = np.cross(up, d)
    side = side / np.linalg.norm(side) if np.linalg.norm(side) > 1e-6 else np.array([0.0, 1.0, 0.0])
    top = np.cross(d, side)
    s = box((0, -0.5 * wide, -0.5 * thick), (long, 0.5 * wide, 0.5 * thick), stuff)
    return Soup(a + s.P[:, :1] * d + s.P[:, 1:2] * side + s.P[:, 2:3] * top, s.T, s.S)


def tube(line, r, stuff, sides=5, closed=False, caps=True):
    """A round bar bent along a line of points."""
    L = np.asarray(line, float)
    n = len(L)
    way = np.roll(L, -1, 0) - np.roll(L, 1, 0) if closed else np.gradient(L, axis=0)
    way /= np.maximum(np.linalg.norm(way, axis=1, keepdims=True), 1e-9)
    P = []
    side = None
    for k in range(n):
        if side is None:
            side = np.cross(way[k], (0.0, 0.0, 1.0))
            if np.linalg.norm(side) < 0.1:
                side = np.cross(way[k], (1.0, 0.0, 0.0))
        side = side - way[k] * side.dot(way[k])
        side /= np.linalg.norm(side)
        up = np.cross(side, way[k])
        for j in range(sides):
            a = 2 * np.pi * j / sides
            P.append(L[k] + r * (np.cos(a) * side + np.sin(a) * up))
    T = []
    for k in range(n if closed else n - 1):
        for j in range(sides):
            a, b = k * sides + j, k * sides + (j + 1) % sides
            c, d = ((k + 1) % n) * sides + j, ((k + 1) % n) * sides + (j + 1) % sides
            T += [(a, c, b), (b, c, d)]
    if caps and not closed:
        T += [(0, j, j + 1) for j in range(1, sides - 1)]
        e = (n - 1) * sides
        T += [(e, e + j + 1, e + j) for j in range(1, sides - 1)]
    return outward(Soup().put(P, T, stuff))


def ring(at, r, thin, stuff, axis=1, around=18, sides=3, wob=0.0, seed=0):
    rng = np.random.default_rng(seed)
    a = np.linspace(0, 2 * np.pi, around, endpoint=False)
    u, v = [k for k in range(3) if k != axis]
    L = np.zeros((around, 3))
    rr = r * (1 + wob * np.convolve(np.tile(rng.normal(size=around), 3), np.ones(4) / 4, "same")[around:2 * around])
    L[:, u], L[:, v] = rr * np.cos(a), rr * np.sin(a)
    L[:, axis] = wob * r * np.convolve(np.tile(rng.normal(size=around), 3), np.ones(5) / 5, "same")[around:2 * around]
    return tube(L + np.asarray(at, float), thin, stuff, sides, closed=True)


def sheet(grid, thick, stuff):
    """A plate over a grid of points (rows, columns, 3), as thick as said, closed round its edge."""
    G = np.asarray(grid, float)
    n, m = G.shape[:2]
    du, dv = np.gradient(G, axis=0), np.gradient(G, axis=1)
    N = np.cross(du, dv)
    N /= np.maximum(np.linalg.norm(N, axis=2, keepdims=True), 1e-9)
    P = np.vstack([(G + 0.5 * thick * N).reshape(-1, 3), (G - 0.5 * thick * N).reshape(-1, 3)])
    T = []
    q = n * m
    for i in range(n - 1):
        for j in range(m - 1):
            a, b, c, d = i * m + j, i * m + j + 1, (i + 1) * m + j, (i + 1) * m + j + 1
            T += [(a, c, b), (b, c, d), (q + a, q + b, q + c), (q + b, q + d, q + c)]
    edge = [(0, j) for j in range(m)] + [(i, m - 1) for i in range(1, n)] + [(n - 1, j) for j in range(m - 2, -1, -1)] + [(i, 0) for i in range(n - 2, 0, -1)]
    e = [i * m + j for i, j in edge]
    for a, b in zip(e, e[1:] + e[:1]):
        T += [(a, b, q + a), (b, q + b, q + a)]
    return outward(Soup().put(P, T, stuff))


def outward(s):
    """A closed solid's triangles turned to face out."""
    a, b, c = (s.P[s.T[:, k]] for k in range(3))
    if (a * np.cross(b, c)).sum() < 0.0:
        s.T = s.T[:, [0, 2, 1]]
    return s


def hull(points, stuff):
    bm = bmesh.new()
    for p in points:
        bm.verts.new(p)
    bmesh.ops.convex_hull(bm, input=bm.verts)
    bmesh.ops.triangulate(bm, faces=bm.faces)
    s = _from_bm(bm, stuff)
    return outward(s.tidy())


# ---------------------------------------------------------------- through Blender

def _to_me(s, name="s"):
    me = bpy.data.meshes.new(name)
    me.from_pydata(s.P.tolist(), [], s.T.tolist())
    me.update()
    return me


def _from_bm(bm, stuff):
    bm.verts.index_update()
    s = Soup().put([v.co[:] for v in bm.verts], [[v.index for v in f.verts] for f in bm.faces], stuff)
    bm.free()
    return s


def _run(s, set_up):
    ob = bpy.data.objects.new("s", _to_me(s))
    bpy.context.scene.collection.objects.link(ob)
    extra = set_up(ob) or []
    out = bpy.data.meshes.new_from_object(ob.evaluated_get(bpy.context.evaluated_depsgraph_get()))
    bm = bmesh.new()
    bm.from_mesh(out)
    bmesh.ops.triangulate(bm, faces=bm.faces)
    r = _from_bm(bm, str(s.S[0]))
    for o in [ob] + extra:
        me = o.data
        bpy.data.objects.remove(o)
        bpy.data.meshes.remove(me)
    bpy.data.meshes.remove(out)
    return r


def cut(s, *knives):
    """A closed solid less others."""
    def set_up(ob):
        extra = []
        for k in knives:
            o = bpy.data.objects.new("k", _to_me(k))
            bpy.context.scene.collection.objects.link(o)
            o.hide_render = True
            m = ob.modifiers.new("cut", "BOOLEAN")
            m.operation, m.solver, m.object = "DIFFERENCE", "EXACT", o
            extra.append(o)
        return extra
    return _run(s, set_up)


def pieces(s):
    """The connected pieces of a soup, each of one stuff."""
    out = []
    for stuff in np.unique(s.S):
        w = s.only(stuff).weld()
        up = list(range(len(w.P)))

        def top(a):
            while up[a] != a:
                up[a] = up[up[a]]
                a = up[a]
            return a
        for a, b, c in w.T.tolist():
            r = top(a)
            up[top(b)] = r
            up[top(c)] = r
        lab = np.array([top(a) for a in w.T[:, 0].tolist()])
        order = np.argsort(lab, kind="stable")
        for run in np.split(order, np.flatnonzero(np.diff(lab[order])) + 1):
            out.append(Soup(w.P, w.T[run], w.S[run]).tidy())
    return out


def thinned(s, most, small=0.0, spare=("rod",), least=48):
    """Piece by piece: what is smaller than `small` metres goes (bolts), what has `least` triangles or fewer and the stuffs spared stay as they are
    (a rod thinned is a ribbon), the rest gives each the same share, to about `most` triangles in all of the rest."""
    all_ = [q for q in pieces(s) if np.ptp(q.P, axis=0).max() >= small]
    fixed = [q for q in all_ if len(q.T) <= least or q.S[0] in spare]
    rest = [q for q in all_ if not (len(q.T) <= least or q.S[0] in spare)]
    out = Soup()
    for q in fixed:
        out.add(q)
    have = sum(len(q.T) for q in rest)
    share = most / max(have, 1)
    for q in rest:
        if share < 1.0:
            def set_up(ob, n=len(q.T)):
                m = ob.modifiers.new("thin", "DECIMATE")
                m.ratio, m.use_collapse_triangulate = float(max(share, 0.02, min(1.0, 20.0 / n))), True
            q = _run(q, set_up)
        out.add(q)
    return out


def rounded(lo, hi, r, axis):
    """A box with the four edges along an axis rounded: a knife for a window."""
    lo, hi = np.asarray(lo, float), np.asarray(hi, float)
    u, v = [k for k in range(3) if k != axis]
    pts = []
    for su, sv, a0 in ((1, 1, 0), (0, 1, 90), (0, 0, 180), (1, 0, 270)):
        for a in np.radians([a0, a0 + 30, a0 + 60, a0 + 90]):
            for e in (lo[axis], hi[axis]):
                p = np.zeros(3)
                p[u] = (hi[u] - r if su else lo[u] + r) + r * np.cos(a)
                p[v] = (hi[v] - r if sv else lo[v] + r) + r * np.sin(a)
                p[axis] = e
                pts.append(p)
    return hull(pts, "knife")


# ---------------------------------------------------------------- shaping

def parted(s, axis, at):
    """Every triangle that crosses the plane cut along it."""
    side = s.P[:, axis] - at
    side[np.abs(side) < 1e-5] = 0.0
    P, T, S, made = list(s.P), [], [], {}

    def on(a, b):
        k = (min(a, b), max(a, b))
        if k not in made:
            t = side[a] / (side[a] - side[b])
            made[k] = len(P)
            P.append(s.P[a] + t * (s.P[b] - s.P[a]))
        return made[k]
    for t, stuff in zip(s.T, s.S):
        g = np.sign(side[t])
        if g.max() <= 0 or g.min() >= 0:
            T.append(tuple(t))
            S.append(stuff)
            continue
        poly = {1: [], -1: []}
        for k in range(3):
            a, b = t[k], t[(k + 1) % 3]
            if g[k] >= 0:
                poly[1].append(a)
            if g[k] <= 0:
                poly[-1].append(a)
            if g[k] * g[(k + 1) % 3] < 0:
                m = on(a, b)
                poly[1].append(m)
                poly[-1].append(m)
        for q in poly.values():
            for k in range(1, len(q) - 1):
                T.append((q[0], q[k], q[k + 1]))
                S.append(stuff)
    return Soup(np.array(P), np.array(T), np.array(S, "U8"))


def split(s, lo, hi):
    """What lies inside a box, and the rest: the triangles cut along its sides."""
    for axis in range(3):
        for at in (lo[axis], hi[axis]):
            if np.isfinite(at):
                s = parted(s, axis, at)
    m = s.mids()
    inside = np.all((m > np.asarray(lo)) & (m < np.asarray(hi)), axis=1)
    return s.keep(inside), s.keep(~inside)


def diced(s, long, where=None):
    """Every edge longer than `long` halved, again and again, neighbours together (no gaps)."""
    s = s.weld()
    for _ in range(12):
        E = np.sort(np.stack([s.T[:, [0, 1]], s.T[:, [1, 2]], s.T[:, [2, 0]]], 1), axis=2)
        L = np.linalg.norm(s.P[E[..., 0]] - s.P[E[..., 1]], axis=2)
        if where is not None:
            L = L * where(s)[:, None]
        worst = L.argmax(1)
        big = L[np.arange(len(L)), worst] > long
        if not big.any():
            break
        key = E[..., 0].astype(np.int64) * len(s.P) + E[..., 1]
        marks = np.unique(key[np.arange(len(L)), worst][big])
        ends = np.stack([marks // len(s.P), marks % len(s.P)], 1)
        mid = 0.5 * (s.P[ends[:, 0]] + s.P[ends[:, 1]])
        at = np.searchsorted(marks, key)
        at = np.where((at < len(marks)) & (marks[np.minimum(at, len(marks) - 1)] == key), at + len(s.P), -1)
        T, S = [], []
        for t, m, stuff in zip(s.T, at, s.S):
            n = (m >= 0).sum()
            if n == 0:
                new = [tuple(t)]
            else:
                k = int(np.argmax(m >= 0)) if n == 1 else (int(np.argmax(m < 0)) + 1) % 3 if n == 2 else 0
                a, b, c = t[k], t[(k + 1) % 3], t[(k + 2) % 3]
                p, q, r = m[k], m[(k + 1) % 3], m[(k + 2) % 3]
                new = [(a, p, c), (p, b, c)] if n == 1 else [(p, b, q), (a, p, q), (a, q, c)] if n == 2 else [(a, p, r), (p, b, q), (r, q, c), (p, q, r)]
            T += new
            S += [stuff] * len(new)
        s = Soup(np.vstack([s.P, mid]), T, S)
    return s


def noise(P, scale, seed=0):
    """Smooth noise in space, about -1 to 1: the same at the same place."""
    Q = np.asarray(P, float) / scale + 100.0 + 17.31 * seed
    I = np.floor(Q).astype(np.int64)
    F = Q - I
    F = F * F * (3 - 2 * F)
    out = np.zeros(len(Q))
    for c in range(8):
        d = np.array([c & 1, c >> 1 & 1, c >> 2 & 1])
        J = I + d
        h = (J[:, 0] * 73856093 ^ J[:, 1] * 19349663 ^ J[:, 2] * 83492791 ^ (seed + 1) * 2654435761) & 0xFFFFFFFF
        h = ((h ^ h >> 15) * 2246822519) & 0xFFFFFFFF
        h = ((h ^ h >> 13) * 3266489917) & 0xFFFFFFFF
        out += ((h ^ h >> 16) & 0xFFFF) / 32767.5 * np.prod(np.where(d == 1, F, 1 - F), axis=1)
    return out - 1.0


def warped(s, much, scale, seed=0):
    """Sheet metal buckled by heat: every point moved a little, the same at the same place."""
    s.P = s.P + much * np.stack([noise(s.P, scale, seed + k) for k in range(3)], 1)
    return s


def dent(s, at, r, push, power=2.0):
    d = np.linalg.norm((s.P - np.asarray(at, float)) / np.asarray(r, float), axis=1)
    s.P = s.P + np.exp(-d ** power)[:, None] * np.asarray(push, float)
    return s


# ---------------------------------------------------------------- facings and shade

def corners(s, crease=38.0):
    """The points told apart where the surface breaks: (points, facings, triangles, which triangle's stuff each point has)."""
    s = s.weld()
    e1, e2 = s.P[s.T[:, 1]] - s.P[s.T[:, 0]], s.P[s.T[:, 2]] - s.P[s.T[:, 0]]
    A = np.cross(e1, e2)
    area = np.linalg.norm(A, axis=1)
    ok = area > 1e-10
    s = Soup(s.P, s.T[ok], s.S[ok])
    A, area = A[ok], area[ok]
    F = A / area[:, None]
    round_it = [[] for _ in range(len(s.P))]
    for k, t in enumerate(s.T):
        for c in t:
            round_it[c].append(k)
    lim = np.cos(np.radians(crease))
    P, N, S, T, have = [], [], [], [], {}
    for k, t in enumerate(s.T):
        new = []
        for c in t:
            near = [j for j in round_it[c] if F[j].dot(F[k]) > lim and s.S[j] == s.S[k]]
            n = A[near].sum(0)
            n = n / max(np.linalg.norm(n), 1e-12)
            key = (int(c), str(s.S[k]), *np.round(n * 50).astype(int).tolist())
            if key not in have:
                have[key] = len(P)
                P.append(s.P[c])
                N.append(n)
                S.append(s.S[k])
            new.append(have[key])
        T.append(new)
    return np.array(P), np.array(N), np.array(T), np.array(S, "U8")


def open_sky(P, N, T, rays=48, far=2.5, seed=1):
    """How much of what each point faces is open, 0 to 1, the ground under it counted."""
    tree = BVHTree.FromPolygons([Vector(p) for p in P], T.tolist())
    rng = np.random.default_rng(seed)
    d = rng.normal(size=(rays, 3))
    d /= np.linalg.norm(d, axis=1, keepdims=True)
    out = np.zeros(len(P))
    for k in range(len(P)):
        w = d @ N[k]
        D = np.where(w[:, None] < 0, -d, d)
        w = np.abs(w)
        got = 0.0
        o = P[k] + 0.012 * N[k]
        for q, share in zip(D, w):
            down = q[2] < -1e-3 and o[2] > 0 and -o[2] / q[2] < 1.2
            hit = None if down else tree.ray_cast(Vector(o), Vector(q), far)[3]
            got += share * (0.35 if down else 1.0 if hit is None else min(1.0, hit / far) ** 1.5)
        out[k] = got / w.sum()
    return out
