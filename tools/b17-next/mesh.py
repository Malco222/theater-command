"""Small mesh kit: every piece is triangles with their own corners (place, normal, uv, two paint coordinates), a material
and the game part it belongs to."""
import numpy as np
import shape as S

PX = 360.0                      # texels in a metre at full size
ATLAS = 8192
M = ATLAS / PX                  # metres across an atlas


class Piece:
    def __init__(s, name, mat, part, P, N, T, uv=None, loc=None, kind=0, col=None):
        s.name, s.mat, s.part, s.kind = name, mat, part, kind
        s.P, s.N, s.T = np.asarray(P, float), np.asarray(N, float), np.asarray(T, int)
        s.uv = None if uv is None else np.asarray(uv, float)
        s.loc = None if loc is None else np.asarray(loc, float)
        s.col = col


class Kit:
    def __init__(s):
        s.pieces = []

    def add(s, *a, **k):
        p = Piece(*a, **k)
        s.pieces.append(p)
        return p


def quads(nu, nv, wrap=False):
    """Triangles of a grid of nu by nv points."""
    i = np.arange(nu - 1)[:, None]
    j = np.arange(nv if wrap else nv - 1)[None, :]
    a = i * nv + j
    b = (i + 1) * nv + j
    c = (i + 1) * nv + (j + 1) % nv
    d = i * nv + (j + 1) % nv
    return np.concatenate([np.stack([a, b, c], -1).reshape(-1, 3), np.stack([a, c, d], -1).reshape(-1, 3)])


def fix(P, N, T):
    """Turn each triangle so that its winding agrees with its corners' normals."""
    g = np.cross(P[T[:, 1]] - P[T[:, 0]], P[T[:, 2]] - P[T[:, 0]])
    keep = (g * (N[T[:, 0]] + N[T[:, 1]] + N[T[:, 2]])).sum(1) >= 0
    T = T.copy()
    T[~keep] = T[~keep][:, [0, 2, 1]]
    area = np.linalg.norm(g, axis=1)
    return T[area > 1e-10]


def grid_piece(kit, name, mat, part, P, N, uv=None, loc=None, wrap=False, kind=0):
    nu, nv = P.shape[:2]
    T = quads(nu, nv, wrap)
    p, n = P.reshape(-1, 3), N.reshape(-1, 3)
    return kit.add(name, mat, part, p, n, fix(p, n, T), None if uv is None else uv.reshape(-1, 2), None if loc is None else loc.reshape(-1, 2), kind)


def smooth_normals(P, T, crease=None):
    """Corner normals by area, splitting where faces meet at more than `crease` degrees. Returns new P, N, T."""
    P, T = np.asarray(P, float), np.asarray(T, int)
    key = np.round(P, 6)
    _, first, inv = np.unique(key, axis=0, return_index=True, return_inverse=True)
    inv = inv.reshape(-1)
    fn = np.cross(P[T[:, 1]] - P[T[:, 0]], P[T[:, 2]] - P[T[:, 0]])
    L = np.linalg.norm(fn, axis=1, keepdims=True)
    ok = L[:, 0] > 1e-14
    T, fn, L = T[ok], fn[ok], L[ok]
    un = fn / L
    Tw = inv[T]
    if crease is None:
        acc = np.zeros((len(first), 3))
        for k in range(3):
            np.add.at(acc, Tw[:, k], fn)
        acc /= np.maximum(np.linalg.norm(acc, axis=1, keepdims=True), 1e-14)
        return P[first], acc, Tw
    # corner by corner: average only the faces around the point that lie within the crease of this one
    cosc = np.cos(np.radians(crease))
    corner_v = Tw.reshape(-1)
    corner_f = np.repeat(np.arange(len(Tw)), 3)
    order = np.argsort(corner_v, kind="stable")
    v = corner_v[order]
    starts = np.flatnonzero(np.r_[True, v[1:] != v[:-1]])
    ends = np.r_[starts[1:], len(v)]
    N = np.zeros((len(corner_v), 3))
    for a, b in zip(starts, ends):
        idx = order[a:b]
        f = corner_f[idx]
        d = un[f] @ un[f].T
        n = (d > cosc).astype(float) @ fn[f]
        N[idx] = n
    N /= np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-14)
    PP = P[first][corner_v]
    q = np.concatenate([PP, N], 1).round(5)
    _, f2, inv2 = np.unique(q, axis=0, return_index=True, return_inverse=True)
    return PP[f2], N[f2], inv2.reshape(-1, 3)


# ---------------------------------------------------------------- plain solids, all as (P, T)
def join(*parts):
    P, T, o = [], [], 0
    for p, t in parts:
        P.append(np.asarray(p, float)); T.append(np.asarray(t, int) + o); o += len(p)
    return np.concatenate(P), np.concatenate(T)


def frame(d, up=(0, 0, 1)):
    d = np.asarray(d, float); d = d / np.linalg.norm(d)
    up = np.asarray(up, float)
    if abs(d @ up) > 0.95:
        up = np.array([1.0, 0, 0]) if abs(d[0]) < 0.9 else np.array([0, 1.0, 0])
    a = np.cross(up, d); a /= np.linalg.norm(a)
    b = np.cross(d, a)
    return a, b, d


def lathe(prof, at=(0, 0, 0), axis=(1, 0, 0), n=32, caps=False, squash=None):
    """prof: (distance along the axis, radius) from one end to the other."""
    a, b, d = frame(axis)
    prof = np.asarray(prof, float)
    th = np.linspace(0, 2 * np.pi, n, endpoint=False)
    sx, sy = squash or (1, 1)
    P = np.asarray(at, float) + prof[:, 0, None, None] * d + prof[:, 1, None, None] * (np.cos(th)[None, :, None] * a * sx + np.sin(th)[None, :, None] * b * sy)
    T = quads(len(prof), n, True)
    P = P.reshape(-1, 3)
    # (turn outward: with a, b, d right-handed and the profile going along d, this winding faces out when flipped)
    T = T[:, [0, 2, 1]]
    if caps:
        k = len(P)
        P = np.concatenate([P, [np.asarray(at) + prof[0, 0] * d], [np.asarray(at) + prof[-1, 0] * d]])
        i = np.arange(n); j = (i + 1) % n
        T = np.concatenate([T, np.stack([np.full(n, k), j, i], 1), np.stack([np.full(n, k + 1), (len(prof) - 1) * n + i, (len(prof) - 1) * n + j], 1)])
    return P, T


def rod(p0, p1, r0, r1=None, n=12):
    p0, p1 = np.asarray(p0, float), np.asarray(p1, float)
    L = np.linalg.norm(p1 - p0)
    return lathe([(0, r0), (L, r0 if r1 is None else r1)], p0, p1 - p0, n, True)


def tube(path, r, n=10, closed=False):
    """A round pipe along a path."""
    path = np.asarray(path, float)
    k = len(path)
    r = np.broadcast_to(np.asarray(r, float), (k,))
    tan = np.gradient(path, axis=0) if not closed else np.roll(path, -1, 0) - np.roll(path, 1, 0)
    tan /= np.linalg.norm(tan, axis=1, keepdims=True)
    a, _, _ = frame(tan[0])
    P = []
    th = np.linspace(0, 2 * np.pi, n, endpoint=False)
    for i in range(k):
        a = a - tan[i] * (a @ tan[i]); a /= np.linalg.norm(a)
        b = np.cross(tan[i], a)
        P.append(path[i] + r[i] * (np.cos(th)[:, None] * a + np.sin(th)[:, None] * b))
    P = np.concatenate(P)
    if closed:
        P = np.concatenate([P, P[:n]])
        k += 1
    T = quads(k, n, True)[:, [0, 2, 1]]
    if not closed:
        m = len(P)
        P = np.concatenate([P, path[:1], path[-1:]])
        i = np.arange(n); j = (i + 1) % n
        T = np.concatenate([T, np.stack([np.full(n, m), j, i], 1), np.stack([np.full(n, m + 1), (k - 1) * n + i, (k - 1) * n + j], 1)])
    return P, T


def box(c, size, axes=None, bevel=0.0):
    c = np.asarray(c, float); h = np.asarray(size, float) / 2
    A = np.eye(3) if axes is None else np.asarray(axes, float)
    if bevel <= 0:
        v = np.array([[x, y, z] for x in (-1, 1) for y in (-1, 1) for z in (-1, 1)], float) * h
        f = [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)]
        T = [t for q in f for t in ((q[0], q[1], q[2]), (q[0], q[2], q[3]))]
        return c + v @ A, np.array(T)
    from scipy.spatial import ConvexHull
    b = min(bevel, h.min() * 0.95)
    v = []
    for x in (-1, 1):
        for y in (-1, 1):
            for z in (-1, 1):
                s = np.array([x, y, z], float)
                for k in range(3):
                    q = h - b; q = q.copy(); q[k] = h[k]
                    v.append(s * q)
    v = np.array(v)
    H = ConvexHull(v)
    T = H.simplices.copy()
    g = np.cross(v[T[:, 1]] - v[T[:, 0]], v[T[:, 2]] - v[T[:, 0]])
    fl = (g * H.equations[:, :3]).sum(1) < 0
    T[fl] = T[fl][:, [0, 2, 1]]
    return c + v @ A, T


def ball(c, r, n=24, m=14, scale=(1, 1, 1)):
    th = np.linspace(0, np.pi, m)
    P, T = lathe(np.stack([-np.cos(th), np.maximum(np.sin(th), 1e-6)], 1), n=n)
    return np.asarray(c, float) + P * r * np.asarray(scale, float), T


def solid(kit, name, mat, part, PT, crease=40, kind=0, col=None):
    P, N, T = smooth_normals(PT[0], PT[1], crease)
    return kit.add(name, mat, part, P, N, T, kind=kind, col=col)
