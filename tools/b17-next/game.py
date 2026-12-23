"""Makes the game's copy of her from the kit: lighter meshes at three distances, the shape the battle keeps for hits and
marks, and her painted sheets.

    python game.py mesh   KIT AO SHEETS GAME     (Content/Models/Hull/B17New.json and B17New.hull)
    python game.py sheets SHEETS SKY GAME        (Content/Models/Hull/B17New_*.png, from a bare paint run and bake.py's folder)

KIT and AO are the pickles of kit.py and web.py; SHEETS the folder of `paint.py --bare`; GAME unreal/TheaterCommand.
Her axes: x ahead, y to starboard, z up, metres. Every part name, pivot, gun, engine and crew place is today's B17Fine's,
taken by name, so the battle finds what it already looks for.
"""
import sys, os, ctypes, json, math, struct, pickle, time, zlib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import numpy as np
import meshoptimizer as mo
import meshoptimizer._loader as ml
import shape as S
from mesh import Kit, Piece, box, join, smooth_normals, rod

_f, _u, _n = ctypes.POINTER(ctypes.c_float), ctypes.POINTER(ctypes.c_uint), ctypes.c_size_t
# (this release of the package leaves this one call's arguments undeclared, and a whole number then goes over half filled)
ml.lib.meshopt_simplifyWithAttributes.argtypes = [_u, _u, _n, _f, _n, _n, _f, _n, _f, _n, ctypes.c_void_p, _n, ctypes.c_float, ctypes.c_uint, _f]
ml.lib.meshopt_simplifyWithAttributes.restype = _n
SIDE = 4096                                      # her sheets in the game, texels a side
# what each distance may be off by: metres, degrees of facing (as a length), texels, shade; then pieces under this many metres go
LODS = [dict(err=0.0016, dn=0.14, du=1.5, dc=0.06, prune=0), dict(err=0.007, dn=0.30, du=4, dc=0.12, prune=0.03), dict(err=0.022, dn=0.60, du=12, dc=0.25, prune=0.09)]
SECTIONS = ("A", "B", "glass")                   # sheet A; sheet B with a swatch for everything of one colour; glass
MOUNTS = ["turret.1", "turret.1.guns", "turret.2", "turret.2.guns", "turret.3", "turret.3.guns"] + [f"flexgun.{k}" for k in range(1, 7)]
BAY = dict(x0=-0.087, x1=2.428, y=0.5189)
SKIN = 0.03                                      # from her skin to her lining


def lin(h):
    c = np.array([int(h[i:i + 2], 16) / 255 for i in (0, 2, 4)])
    return np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4)


def srgb(c):
    c = np.clip(c, 0, 1)
    return np.where(c <= 0.0031308, c * 12.92, 1.055 * np.power(np.maximum(c, 1e-6), 1 / 2.4) - 0.055)


def unit(v):
    return v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-12)


# ------------------------------------------------------------------------------------------------ the pieces, with their paint
class Mesh:
    """Triangles with everything a corner carries: place P, facing N, sheet place UV, colour C (linear), a tangent X with its side."""
    KEYS = ("P", "N", "UV", "C", "X")

    def __init__(s, mat, part, name, T, **a):
        s.mat, s.part, s.name, s.T = mat, part, name, np.asarray(T, np.int64).reshape(-1, 3)
        for k in s.KEYS: setattr(s, k, np.asarray(a[k], float))

    def pick(s, T, **k):
        """these triangles of it alone"""
        u, i = np.unique(T, return_inverse=True)
        return Mesh(k.get("mat", s.mat), k.get("part", s.part), k.get("name", s.name), i.reshape(-1, 3), **{q: getattr(s, q)[u] for q in s.KEYS})


def tangents(P, N, UV, T):
    """along the sheet's right at each corner, and which side its downward runs (the game counts a sheet's v downward)"""
    e1, e2 = P[T[:, 1]] - P[T[:, 0]], P[T[:, 2]] - P[T[:, 0]]
    d1, d2 = UV[T[:, 1]] - UV[T[:, 0]], UV[T[:, 2]] - UV[T[:, 0]]
    det = d1[:, 0] * d2[:, 1] - d1[:, 1] * d2[:, 0]
    k = np.where(np.abs(det) > 1e-16, np.sign(det), 0)[:, None]
    du = (e1 * d2[:, 1:] - e2 * d1[:, 1:]) * k; dv = (e2 * d1[:, :1] - e1 * d2[:, :1]) * k
    a, b = np.zeros_like(P), np.zeros_like(P)
    for i in range(3):
        np.add.at(a, T[:, i], du); np.add.at(b, T[:, i], dv)
    a -= N * (a * N).sum(1, keepdims=True)
    bad = np.linalg.norm(a, axis=1) < 1e-12
    a[bad] = np.cross(N[bad], [0.0, 0.0, 1.0]) + [1e-6, 0, 0]
    a = unit(a)
    side = np.where((np.cross(N, a) * -b).sum(1) < 0, -1.0, 1.0)
    return np.c_[a, side]


def plain(mat, part, name, PT, colour=1.0, crease=35):
    P, N, T = smooth_normals(PT[0], PT[1], crease)
    n = len(P)
    return Mesh(mat, part, name, T, P=P, N=N, UV=np.zeros((n, 2)), C=np.full((n, 3), colour), X=np.tile([1.0, 0, 0, 1], (n, 1)))


def pieces(kit, ao):
    """the kit's pieces, each with the open sky its corners see laid into its colour"""
    at, out = {}, []
    for p in kit.pieces:
        k = (p.mat, p.part if p.part.startswith("prop") else "all")
        o = at.get(k, 0); at[k] = o + len(p.P)
        a = np.clip(ao[k][o:o + len(p.P)], 0, 1) ** (1.0 if p.mat.startswith("skin") else 0.85)
        assert len(a) == len(p.P), (p.name, p.mat)
        C = np.broadcast_to(np.asarray(p.col if p.col is not None else (1, 1, 1), float), (len(p.P), 3)) * a[:, None]
        N = unit(p.N); N[~np.isfinite(N).all(1) | (np.linalg.norm(N, axis=1) < .5)] = [0, 0, 1]
        uv = p.uv if p.mat.startswith("skin") else np.zeros((len(p.P), 2))
        X = tangents(p.P, N, uv, p.T) if p.mat.startswith("skin") else np.tile([1.0, 0, 0, 1], (len(p.P), 1))
        out.append(Mesh(p.mat, p.part, p.name, p.T, P=p.P, N=N, UV=uv, C=C, X=X))
    for k, n in at.items(): assert n == len(ao[k]), k
    return out


# ------------------------------------------------------------------------------------------------ the bomb doors
def split(m, axis, at, near):
    """cut every triangle of `near` that crosses the plane, so that none does"""
    P, T = m.P, m.T
    s = P[:, axis] - at; s[np.abs(s) < 1e-6] = 0
    q = s[T]; cross = near & (q.max(1) > 0) & (q.min(1) < 0)
    if not cross.any(): return m, near
    new, key = {k: [] for k in m.KEYS}, {}
    n = len(P)
    def mid(a, b):
        e = (min(a, b), max(a, b))
        if e not in key:
            a, b = e; t = s[a] / (s[a] - s[b])
            for k in m.KEYS:
                v = getattr(m, k); new[k].append(v[a] * (1 - t) + v[b] * t)
            new["P"][-1][axis] = at
            new["X"][-1][3] = m.X[a, 3]
            key[e] = n + len(key)
        return key[e]
    more = []
    for t in T[cross]:
        z = s[t]
        if (z == 0).any():
            i = int(np.flatnonzero(z == 0)[0]); a, b, c = t[i], t[(i + 1) % 3], t[(i + 2) % 3]
            d = mid(b, c); more += [(a, b, d), (a, d, c)]
        else:
            i = int(np.flatnonzero(np.sign(z) == -np.sign(z.sum() if (np.sign(z) > 0).sum() == 2 else -1))[0]) if False else next(i for i in range(3) if np.sign(z[i]) != np.sign(z[(i + 1) % 3]) and np.sign(z[i]) != np.sign(z[(i + 2) % 3]))
            a, b, c = t[i], t[(i + 1) % 3], t[(i + 2) % 3]
            d, e = mid(a, b), mid(a, c)
            more += [(a, d, e), (d, b, c), (d, c, e)]
    a = {k: np.concatenate([getattr(m, k), np.array(new[k])]) for k in m.KEYS}
    a["N"], a["X"][:, :3] = unit(a["N"]), unit(a["X"][:, :3])
    return Mesh(m.mat, m.part, m.name, np.concatenate([T[~cross], more]), **a), np.r_[near[~cross], np.ones(len(more), bool)]


def rim(m, inward, flip):
    """the thickness along the cut edge of a sheet: from its skin to its lining"""
    E = np.concatenate([m.T[:, [0, 1]], m.T[:, [1, 2]], m.T[:, [2, 0]]])
    key = np.round(m.P, 5); _, w = np.unique(key, axis=0, return_inverse=True); w = w.reshape(-1)
    W = np.sort(w[E], 1); _, i, c = np.unique(W, axis=0, return_index=True, return_counts=True)
    E = E[i[c == 1]]
    on = lambda v: (np.abs(v[:, 0] - BAY["x0"]) < 1e-4) | (np.abs(v[:, 0] - BAY["x1"]) < 1e-4) | (np.abs(np.abs(v[:, 1]) - BAY["y"]) < 1e-4) | (np.abs(v[:, 1]) < 1e-4)
    a, b = m.P[E[:, 0]], m.P[E[:, 1]]
    k = on(a) & on(b) & (np.maximum(np.abs(a[:, 1]), np.abs(b[:, 1])) < BAY["y"] + 1e-3); E = E[k]; a, b = a[k], b[k]
    na, nb = m.N[E[:, 0]], m.N[E[:, 1]]
    P = np.concatenate([a, b, a - na * inward, b - nb * inward]); n = len(E); i = np.arange(n)
    T = np.concatenate([np.stack([i, i + 2 * n, i + n], 1), np.stack([i + n, i + 2 * n, i + 3 * n], 1)])
    return P, T[:, [0, 2, 1]] if flip else T


def bay(ms):
    """her two bomb doors cut out of her skin and lining, and what is seen past them"""
    out, doors = [], {}
    for m in ms:
        if m.name not in ("fuselage", "fuselage.inside"): out.append(m); continue
        q = m.P[m.T]
        near = (q[..., 2].max(1) < -0.7) & (q[..., 0].max(1) > BAY["x0"] - .4) & (q[..., 0].min(1) < BAY["x1"] + .4)
        for ax, v in ((0, BAY["x0"]), (0, BAY["x1"]), (1, -BAY["y"]), (1, 0.0), (1, BAY["y"])):
            m, near = split(m, ax, v, near)
        c = m.P[m.T].mean(1)
        hole = near & (c[:, 0] > BAY["x0"]) & (c[:, 0] < BAY["x1"]) & (np.abs(c[:, 1]) < BAY["y"])
        body = m.pick(m.T[~hole])
        out.append(body)
        for part, side in (("bay.port", c[:, 1] < 0), ("bay.starboard", c[:, 1] > 0)):
            d = m.pick(m.T[hole & side], part=part, name=part + (".skin" if m.name == "fuselage" else ".lining"))
            doors.setdefault(part, []).append(d); out.append(d)
            print("  door", part, m.name, len(d.T))
        if m.name == "fuselage":
            for part, d in list(doors.items()): out.append(plain("frame", part, part + ".edge", rim(d[0], SKIN, False), 0.8, 30))
            whole = m.pick(m.T[hole]); out.append(plain("frame", "plane", "bay.edge", rim(whole, SKIN, True), 0.7, 30))
    # past the doors: a wall at each end, the walk down her middle, and the racks her bombs hang from
    th = np.linspace(-np.pi, np.pi, 41)[:-1]
    for x, f in ((BAY["x0"] - 0.03, False), (BAY["x1"] + 0.03, True)):
        G = S.hull(np.full(40, x), th); c = np.array([x, 0, S.hull_centre(np.array([x]))[0]])
        P = np.r_[c + (G - c) * 0.965, [c]]; i = np.arange(40); T = np.stack([np.full(40, 40), i, (i + 1) % 40], 1)
        for turn in (False, True): out.append(plain("inside", "plane", "bay.wall", (P + [0.012 if turn else 0, 0, 0], T[:, [0, 2, 1]] if turn else T), 0.42, 30))
    L = [box((1.17, 0, -0.84), (2.5, 0.20, 0.035)), box((1.17, 0, 0.95), (2.5, 0.16, 0.05))]
    for x in (0.12, 0.95, 1.55, 2.25):
        for s in (1, -1): L.append(box((x, s * 0.115, 0.05), (0.07, 0.03, 1.78)))
    out.append(plain("inside", "plane", "bay.rack", join(*L), 0.45, 30))
    return out


# ------------------------------------------------------------------------------------------------ fewer triangles
def fewer(m, err, dn, du, dc, prune=0.0, most=None, crease=40):
    """the same piece with as few triangles as stay within these errors"""
    if len(m.T) < 24: return m
    if prune and np.ptp(m.P, 0).max() < prune: return None
    if not m.mat.startswith("skin") and m.mat not in ("crew", "glass", "glassdark"): return fewer_plain(m, err, dc, prune, most, crease)
    P = m.P.astype(np.float32); idx = m.T.astype(np.uint32).ravel()
    ext = max(float(mo.simplify_scale(P)), 1e-6)
    A = [m.N]; W = [err / dn / ext] * 3
    if m.mat.startswith("skin"): A.append(m.UV); W += [err / (du / SIDE) / ext] * 2
    if not m.mat.startswith("glass"): A.append(srgb(m.C)); W += [err / dc / ext] * 3
    T = simpler(P, idx, np.concatenate(A, 1), W, err, prune, most)
    if not len(T): return None
    q = m.pick(T)
    # a turned-over triangle is put right by its corners' facing
    g = np.cross(q.P[q.T[:, 1]] - q.P[q.T[:, 0]], q.P[q.T[:, 2]] - q.P[q.T[:, 0]]); f = (g * q.N[q.T].sum(1)).sum(1) < 0
    q.T[f] = q.T[f][:, [0, 2, 1]]
    return q


def simpler(P, idx, A, W, err, prune, most):
    out = np.zeros(len(idx), np.uint32)
    n = mo.simplify_with_attributes(out, idx, P, np.ascontiguousarray(A.astype(np.float32)), np.array(W, np.float32), target_index_count=0 if most is None else most * 3,
                                    target_error=float(err), options=mo.SIMPLIFY_ERROR_ABSOLUTE | (mo.SIMPLIFY_PRUNE if prune else 0))
    return out[:n].reshape(-1, 3).astype(np.int64)


def fewer_plain(m, err, dc, prune, most, crease):
    """a solid of one colour: its corners joined first (a hard edge is two corners at one place, and holds every fin and
    rib as it is), its facings made again after"""
    _, first, w = np.unique(np.round(m.P, 5), axis=0, return_index=True, return_inverse=True); w = w.reshape(-1)
    n = np.bincount(w).astype(float)[:, None]
    C = np.stack([np.bincount(w, m.C[:, k]) for k in range(3)], 1) / n
    P = m.P[first]; T = w[m.T]; T = T[(T[:, 0] != T[:, 1]) & (T[:, 1] != T[:, 2]) & (T[:, 0] != T[:, 2])]
    if not len(T): return None
    P4 = P.astype(np.float32); ext = max(float(mo.simplify_scale(P4)), 1e-6)
    T = simpler(P4, T.astype(np.uint32).ravel(), srgb(C), [err / dc / ext] * 3, err, prune, most)
    if not len(T): return None
    p, nn, t = smooth_normals(P, T, crease)
    if not len(t): return None
    from scipy.spatial import cKDTree
    c = C[cKDTree(P).query(p)[1]]
    return Mesh(m.mat, m.part, m.name, t, P=p, N=nn, UV=np.zeros((len(p), 2)), C=c, X=np.tile([1.0, 0, 0, 1], (len(p), 1)))


# ------------------------------------------------------------------------------------------------ the pack the game draws close up
from stage_plain import PLAIN                     # name: (colour, roughness, metal)
SWATCH = [n for n in PLAIN] + ["crew"]            # each a square on sheet B's empty top left corner, eight to a row
SW = 32


def swatch(mat):
    k = SWATCH.index(mat); return ((k % 8 + 0.5) * SW / SIDE, (k // 8 + 0.5) * SW / SIDE)


def group_of(part):
    return part if part in MOUNTS or part.startswith("bay.") else "body"


def drawn(m):
    """an airscrew's blades are the game's own (a turning disc, or feathered blades); her hubs stand still"""
    return not (m.part.startswith("prop") and m.mat in ("blade", "tip"))


def level(ms, k):
    out = []
    for m in ms:
        if not drawn(m): continue
        if m.mat.startswith("skin"): m = Mesh(m.mat, m.part, m.name, m.T, P=m.P, N=m.N, UV=m.UV, X=m.X, C=np.ones_like(m.C))      # (the open sky her skin sees is in her sheets)
        L = dict(LODS[k])
        if m.name.startswith("engine") and m.mat in ("cylinder", "head", "crank", "lead"): L["err"] *= (2.6, 2.0, 1.6)[k]
        q = fewer(m, **L)
        if q is None: continue
        if q.name == "fuselage.inside" and k: q.P = q.P + q.N * (0.012, 0.03)[k - 1]      # (a coarser skin must not cut into it)
        out.append(q)
    return out


def section(ms):
    """joined, corners in the order the card likes them"""
    P, N, X, UV, C, T, o = [], [], [], [], [], [], 0
    for m in ms:
        n = len(m.P)
        P.append(m.P); N.append(m.N); X.append(m.X); C.append(m.C); T.append(m.T + o); o += n
        UV.append(np.stack([m.UV[:, 0], 1 - m.UV[:, 1]], 1) if m.mat.startswith("skin") else np.zeros((n, 2)) if m.mat.startswith("glass") else np.tile(swatch(m.mat), (n, 1)))
    P, N, X, UV, C, T = (np.concatenate(v) for v in (P, N, X, UV, C, T))
    I = T.astype(np.uint32).ravel(); J = np.zeros_like(I); mo.optimize_vertex_cache(J, I, len(I), len(P))
    u, first = np.unique(J, return_index=True); order = u[np.argsort(first)]; back = np.zeros(len(P), np.uint32); back[order] = np.arange(len(order))
    return dict(P=P[order], N=N[order], X=X[order], UV=UV[order], C=C[order], I=back[J])


def write_pack(path, ms, pivots, near, far):
    """TCHULL02 (Battle/AirHullPack.h reads it): near and far, how many points her shapes in the .json have, so that the
    game never flies a pack with another export's shapes; then how much of sheet B's corner is squares of one colour, and
    where on it is plain white"""
    names = ["body", "bay.port", "bay.starboard"] + MOUNTS
    head, body = [], []
    count = np.zeros((len(LODS), 3), int)
    G = {n: [[None] * 3 for _ in LODS] for n in names}
    for k in range(len(LODS)):
        by = {}
        for m in level(ms, k): by.setdefault((group_of(m.part), 2 if m.mat.startswith("glass") else 0 if m.mat == "skinA" else 1), []).append(m)
        for (g, s), l in by.items():
            G[g][k][s] = section(l); count[k, s] += len(G[g][k][s]["I"]) // 3
    q16 = lambda v: np.clip(np.round(np.asarray(v) * 32767), -32767, 32767).astype("<i2")
    for n in names:
        P0 = np.concatenate([x["P"] for x in G[n][0] if x is not None])
        head.append(struct.pack("<24s9f", n.encode(), *pivots.get(n, (0, 0, 0)), *P0.min(0), *P0.max(0)))
        for k in range(len(LODS)):
            for x in G[n][k]:
                head.append(struct.pack("<2I", *(0, 0) if x is None else (len(x["P"]), len(x["I"]))))
                if x is None: continue
                nv = len(x["P"])
                body += [x["P"].astype("<f4").tobytes(), np.c_[q16(x["N"]), np.zeros(nv, "<i2")].astype("<i2").tobytes(), q16(x["X"]).tobytes(), x["UV"].astype("<f4").tobytes(),
                         np.c_[(srgb(x["C"]) * 255 + .5).astype(np.uint8), np.full(nv, 255, np.uint8)].tobytes(), x["I"].astype("<u4").tobytes()]
    data = struct.pack("<8s5I4f", b"TCHULL02", len(names), len(LODS), 3, near, far, 8 * SW / SIDE, math.ceil(len(SWATCH) / 8) * SW / SIDE, *swatch("crew")) + b"".join(head) + b"".join(body)
    data += struct.pack("<I", zlib.crc32(data))
    open(path, "wb").write(data)
    for k in range(len(LODS)): print(f"  close level {k}: {count[k].sum():,} triangles (sheet A {count[k, 0]:,}, sheet B and plain {count[k, 1]:,}, glass {count[k, 2]:,})")
    print(" ", os.path.basename(path), f"{len(data) / 1e6:.1f} MB, crc {zlib.crc32(data[:-4]):08x}")


# ------------------------------------------------------------------------------------------------ the shapes the battle keeps
PAINT = {"skinA": 0, "skinB": 0, "frame": 6, "inside": 22, "edge": 6, "duct": 41, "cowl_in": 22, "gunmetal": 33, "steel": 7, "alu": 7, "rubber": 8, "black": 4, "blade": 9, "tip": 36,
         "steel2": 7, "crank": 7, "cylinder": 12, "head": 12, "lead": 7, "exhaust": 28, "hot": 28, "olive": 0, "gray": 2, "canvas": 26, "brass": 7, "crate": 6, "wood": 23, "seat": 23,
         "lamp_blue": 30, "lamp_red": 31, "lamp_green": 32, "lamp_white": 35, "glass": 5, "glassdark": 5}


class Coat:
    """her painted sheets as the model file can say them: how far from the olive into its lighter, and how sooted"""
    def __init__(s, sheets):
        from PIL import Image
        Image.MAX_IMAGE_PIXELS = None
        s.im = {}
        for k in ("skinA", "skinB"):
            I = np.asarray(Image.open(f"{sheets}/{k}_colour.png").convert("RGB").reduce(16)).astype(float) / 255
            s.im[k] = np.where(I <= 0.04045, I / 12.92, ((I + 0.055) / 1.055) ** 2.4)

    def at(s, m):
        I = s.im[m.mat]; H, W = I.shape[:2]
        x = np.clip(m.UV[:, 0] * W - .5, 0, W - 1.001); y = np.clip((1 - m.UV[:, 1]) * H - .5, 0, H - 1.001)
        i, j = y.astype(int), x.astype(int); f, g = (y - i)[:, None], (x - j)[:, None]
        return I[i, j] * (1 - f) * (1 - g) + I[i + 1, j] * f * (1 - g) + I[i, j + 1] * (1 - f) * g + I[i + 1, j + 1] * f * g


def fit_palette(ms, coat, colours):
    """her olive, its lighter and her grey, from the sheets themselves"""
    up, un = [], []
    for m in ms:
        if not m.mat.startswith("skin"): continue
        c = coat.at(m); g = c[:, 2] > c.min(1) + 0.0; blue = c[:, 2] >= c[:, 0] * 0.97
        up.append(c[~blue]); un.append(c[blue])
    up, un = np.concatenate(up), np.concatenate(un)
    L = up @ [.2126, .7152, .0722]; lo, hi = np.percentile(L, [8, 97])
    d, l = up[np.abs(L - lo) < .15 * lo].mean(0), up[np.abs(L - hi) < .1 * hi].mean(0)
    Lu = un @ [.2126, .7152, .0722]; u = un[Lu > np.percentile(Lu, 80)].mean(0)
    hx = lambda c: "".join(f"{int(round(v * 255)):02X}" for v in srgb(c))
    colours = list(colours); colours[0], colours[1], colours[2] = hx(d), hx(l), hx(u); colours[42] = colours[44] = colours[0]; colours[43] = colours[45] = colours[2]
    print("  olive", colours[0], "to", colours[1], "grey", colours[2]); return colours


def shape_of(ms, coat, colours, names, shade=True):
    """points, facings, paints and the rest, as Content/Models' files hold them"""
    F = {k: [] for k in ("points", "facings", "paints", "triangles", "blend", "soot", "wear", "part", "shade")}; o = 0
    dark, light, grey, soot = (lin(colours[k]) for k in (0, 1, 2, 11))
    crew = {k: lin(colours[k]) for k in (23, 24, 25, 26, 29, 27, 40)}
    for m in ms:
        n = len(m.P); pa = np.full(n, PAINT.get(m.mat, 0)); bl, so = np.zeros(n), np.zeros(n); ao = m.C.max(1)
        if m.mat.startswith("skin"):
            c = coat.at(m); under = c[:, 2] >= c[:, 0] * 0.97; pa[under] = 2
            d = light - dark; t = (c - dark) @ d / (d @ d); bl = np.where(under, 0, np.clip(t, 0, 1) * 100)
            base = np.where(under[:, None], grey, dark); e = soot - base
            so = np.clip(((c - base) * e).sum(1) / (e * e).sum(1) / 0.72, 0, 1) * 100 * (under | (t < 0))
        elif m.mat == "crew":
            K = np.array(list(crew)); V = np.array(list(crew.values())); pa = K[np.argmin(((m.C[:, None] - V) ** 2).sum(2), 1)]; ao = np.ones(n)
        # (one paint a triangle's three corners: the file's painter reads the first)
        T = m.T
        F["points"].append(m.P); F["facings"].append(m.N); F["paints"].append(pa); F["triangles"].append(T + o); F["blend"].append(bl); F["soot"].append(so)
        F["wear"].append(np.zeros(n)); F["part"].append(np.full(n, names.index(m.part) if m.part in names else 0)); F["shade"].append(np.clip(ao, 0.4, 1)); o += n
    F = {k: np.concatenate(v) for k, v in F.items()}
    # (her sheets' seams are of no use here: corners at one place that say the same are one point)
    key = np.c_[np.round(F["points"], 4) * 1e4, np.round(F["facings"], 1) * 10, F["paints"], np.round(F["blend"] / 12), np.round(F["soot"] / 12), F["part"], np.round(F["shade"] * 8)].astype(np.int64)
    _, first, w = np.unique(key, axis=0, return_index=True, return_inverse=True); w = w.reshape(-1)
    T = w[F["triangles"]]; T = T[(T[:, 0] != T[:, 1]) & (T[:, 1] != T[:, 2]) & (T[:, 0] != T[:, 2])]
    F = {k: v[first] for k, v in F.items() if k != "triangles"} | {"triangles": T}
    r = lambda a, d: [float(f"{v:.{d}f}") if v else 0 for v in np.asarray(a, float).ravel()]
    whole = lambda a: [int(v) for v in np.round(a).ravel()]
    return {"points": r(F["points"], 4), "facings": r(F["facings"], 3), "paints": whole(F["paints"]), "triangles": whole(F["triangles"]), "blend": whole(F["blend"]), "soot": whole(F["soot"]),
            "wear": whole(F["wear"]), "part": whole(F["part"]), "shade": r(F["shade"], 2)}


def lift_parts(shape, names, want):
    """parts of today's file as they are"""
    keep = np.array([n in want for n in names]); pt = np.array(shape["part"]); T = np.array(shape["triangles"]).reshape(-1, 3); T = T[keep[pt[T[:, 0]]]]
    u, i = np.unique(T, return_inverse=True)
    q = {k: np.array(v).reshape(len(pt), -1)[u].ravel().tolist() for k, v in shape.items() if k != "triangles"}; q["triangles"] = i.ravel().tolist(); return q


def add_shape(a, b):
    n = len(a["paints"]); out = {k: a[k] + b[k] for k in a if k != "triangles"}; out["triangles"] = a["triangles"] + [int(t) + n for t in b["triangles"]]; return out


class Skin:
    """nearest place on her skin"""
    def __init__(s, ms):
        s.P = np.concatenate([m.P[m.T] for m in ms if m.mat.startswith("skin")]); s.N = np.concatenate([m.N[m.T] for m in ms if m.mat.startswith("skin")])

    def on(s, p):
        """(how far, the place, the way out of the skin there): every triangle asked, inside it or on its nearest edge"""
        p = np.asarray(p, float); A, B, C = s.P[:, 0], s.P[:, 1], s.P[:, 2]
        def edge(a, b, i, j):
            t = np.clip(((p - a) * (b - a)).sum(1) / np.maximum(((b - a) ** 2).sum(1), 1e-18), 0, 1); w = np.zeros((len(a), 3)); w[:, i] = 1 - t; w[:, j] = t; return w
        e1, e2, d = B - A, C - A, p - A; a, b, c = (e1 * e1).sum(1), (e1 * e2).sum(1), (e2 * e2).sum(1); q, r = (d * e1).sum(1), (d * e2).sum(1)
        k = np.maximum(a * c - b * b, 1e-24); v, u = (c * q - b * r) / k, (a * r - b * q) / k
        inside = np.stack([1 - v - u, v, u], 1); inside[(inside < 0).any(1)] = np.nan
        best = None
        for w in (inside, edge(A, B, 0, 1), edge(B, C, 1, 2), edge(C, A, 2, 0)):
            at = (s.P * w[..., None]).sum(1); g = np.linalg.norm(at - p, axis=1); i = np.nanargmin(g)
            if best is None or g[i] < best[0]: best = (float(g[i]), at[i], unit((s.N[i] * w[i][:, None]).sum(0)))
        return best


def write_shape(path, ms, sheets, game):
    D = json.load(open(f"{game}/Content/Models/B17Fine.json")); names = [p["name"] for p in D["parts"]]
    coat = Coat(sheets); colours = fit_palette(ms, coat, D["colours"])
    near = []
    for m in ms:
        if not drawn(m): continue
        m = Mesh(m.mat, m.part, m.name, m.T, **{k: getattr(m, k) for k in m.KEYS})
        if m.part.startswith("prop"): m.part = "wing.port" if m.P[:, 1].mean() < 0 else "wing.starboard"
        skin = m.mat.startswith("skin")
        q = fewer(m, err=0.003 if skin else 0.010, dn=0.35 if skin else 0.5, du=60, dc=0.2 if skin else 0.5, prune=0 if skin else 0.04)
        if q is not None: near.append(q)
    far = []
    for m in ms:
        if not drawn(m) or m.mat in ("crew", "inside", "wood", "seat", "crate", "canvas", "lead") or m.name.split(".")[0] in ("bay", "inside") and m.name != "fuselage.inside": 
            if m.name != "fuselage.inside": continue
        m = Mesh(m.mat, m.part, m.name, m.T, **{k: getattr(m, k) for k in m.KEYS})
        if m.part.startswith("prop"): m.part = "wing.port" if m.P[:, 1].mean() < 0 else "wing.starboard"
        if m.part.startswith("bay."): m.part = "plane"
        if m.name == "fuselage.inside": m.mat = "duct"
        skin = m.mat.startswith("skin")
        q = fewer(m, err=0.012 if skin else 0.045 if m.part.startswith("wing") else 0.03, dn=0.5 if skin else 0.9, du=400, dc=0.25 if skin else 0.6, prune=0 if skin else 0.16, crease=80)
        if q is None: continue
        if m.name == "fuselage.inside": q.P = q.P + q.N * 0.03
        far.append(q)
    out = {k: D[k] for k in D if k not in ("near", "far", "marks", "tally")}
    out.update(name="B17New", about="The B-17G built and painted anew on 22 December 2026 (tools/b17-next), as the battle keeps her: hits, marks, bay, guns and her far shape. Close up she is drawn from B17New.hull with her painted sheets (Battle/AirHull).", colours=colours)
    screws = {n for n in names if n.startswith("prop.")}
    out["near"] = add_shape(shape_of(near, coat, colours, names), lift_parts(D["near"], names, screws | {"bombs"}))
    out["far"] = add_shape(shape_of(far, coat, colours, names), lift_parts(D["far"], names, screws))
    # her marks where her new skin has room for them: the star ahead of her waist window
    skin = Skin(near); marks = json.loads(json.dumps(D["marks"]))
    for k in marks:
        if k["place"] == "side": k["at"][0] = -3.42; k["at"][2] = 0.03; k["at"][1] = float(S.hull(np.array([-3.42]), np.array([np.pi / 2]))[0, 1])
        r, q, n = skin.on(k["at"]); k["at"] = [round(float(v), 4) for v in q]; k["facing"] = [round(float(v), 4) for v in n]; print("  mark", k["tag"], k["place"], "moved", round(r, 3), k["at"], k["facing"])
        if k["place"] == "side": k["curve"] = round(k["at"][1] + 0.05, 3)
    # (Brian, 23 December 2026: "where is the bomber group division symbols on the tail", "i want the individuality of each
    # bomber to be shown": her group's white square on her fin and her starboard wing, drawn near and far; the one number
    # every one of her wore gives way to each one's own letters, laid close to by Battle/AirHullOwn.h)
    marks = [k for k in marks if k["tag"] != "#"]
    for at, face, radius, place, both in (((-10.63, 0.08, 3.64), (0, 1, 0), 0.52, "fin", True), ((0.74, 11.60, 0.62), (0, 0, 1), 0.86, "wing", False)):
        r, q, n = skin.on(list(at)); print("  group's square", place, "moved", round(r, 3), q.round(4), n.round(4))
        k = dict(tag="USA-GROUP", at=[round(float(v), 4) for v in q], radius=radius, facing=[round(float(v), 4) for v in (n if place == "wing" else np.array([0.0, 1.0, 0.0]))], curve=0.0)
        if both: k["both"] = True
        k["place"] = place; marks.append(k)
    out["marks"] = marks
    tally = json.loads(json.dumps(D["tally"])); far_off = 0
    for g in ("missions", "kills"):
        for s in tally[g]["slots"]:
            r, q, n = skin.on(s[:3]); far_off = max(far_off, r); s[:] = [round(float(v), 4) for v in (*(q + n * 0.002), *n)]
    r, q, n = skin.on(tally["panel"]["middle"][:3]); tally["panel"]["middle"] = [round(float(v), 4) for v in (*q, *n)]; tally["panel"]["colour"] = colours[0]
    out["tally"] = tally; print("  tally places moved at most", round(far_off, 3), "m")
    P = np.array(out["far"]["points"]).reshape(-1, 3); print("  size", np.ptp(P, 0).round(2), "today", D["long"], D["wide"], D["high"])
    out["long"], out["wide"], out["high"] = (round(float(v), 2) for v in np.ptp(P, 0))
    json.dump(out, open(path, "w"), separators=(",", ":"))
    for k in ("near", "far"): print(f"  {k}: {len(out[k]['paints']):,} points, {len(out[k]['triangles']) // 3:,} triangles")
    print(" ", os.path.basename(path), f"{os.path.getsize(path) / 1e6:.1f} MB")
    return len(out["near"]["paints"]), len(out["far"]["paints"])


# ------------------------------------------------------------------------------------------------ her sheets
def write_sheets(src, sky, out, which="AB"):
    from PIL import Image
    Image.MAX_IMAGE_PIXELS = None
    for s in which:
        f = lambda k: np.asarray(Image.open(f"{src}/skin{s}_{k}.png").convert("RGB"))
        small = lambda a: a.reshape(SIDE, a.shape[0] // SIDE, SIDE, a.shape[1] // SIDE, a.shape[2]).mean((1, 3))
        c = f("colour"); q = np.empty((SIDE, SIDE, 3), np.float32)
        table = np.where(np.arange(256) / 255 <= 0.04045, np.arange(256) / 255 / 12.92, ((np.arange(256) / 255 + 0.055) / 1.055) ** 2.4).astype(np.float32)
        for r in range(0, SIDE, 512): q[r:r + 512] = table[c[2 * r:2 * r + 1024]].reshape(512, 2, SIDE, 2, 3).mean((1, 3))
        a = np.asarray(Image.open(f"{sky}/skin{s}_sky.png").convert("L").resize((SIDE, SIDE), Image.BICUBIC)).astype(np.float32) / 255
        q = (srgb(q * np.clip(a, 0.12, 1)[..., None] ** 0.85) * 255 + .5).astype(np.uint8)
        n = np.empty((SIDE, SIDE, 3), np.uint8); a = f("normal")
        for r in range(0, SIDE, 512):
            v = unit(a[2 * r:2 * r + 1024].astype(np.float32).reshape(512, 2, SIDE, 2, 3).mean((1, 3)) / 127.5 - 1)
            v[..., 1] *= -1                                  # (the game counts a sheet's green downward)
            n[r:r + 512] = np.clip((v + 1) * 127.5 + .5, 0, 255)
        o = f("orm").reshape(SIDE // 2, 4, SIDE // 2, 4, 3).mean((1, 3)); o = (o + .5).astype(np.uint8)
        # (red: how far each place is from one of her nearly new, paint.py's: M_AirHull takes more or less of it a bomber)
        w = np.asarray(Image.open(f"{src}/skin{s}_worn.png")); o[..., 0] = (w.reshape(SIDE // 2, 4, SIDE // 2, 4).mean((1, 3)) + .5).astype(np.uint8)
        if s == "B":
            for k, m in enumerate(SWATCH):
                hexa, rough, metal = PLAIN.get(m, ("ffffff", 0.62, 0)); y, x = k // 8 * SW, k % 8 * SW
                q[y:y + SW, x:x + SW] = [int(hexa[i:i + 2], 16) for i in (0, 2, 4)]; n[y:y + SW, x:x + SW] = (128, 128, 255)
                o[y // 2:(y + SW) // 2, x // 2:(x + SW) // 2] = (128, round(rough * 255), round(metal * 255))
        for k, v in (("Colour", q), ("Normal", n), ("Finish", o)):
            p = f"{out}/B17New_{s}_{k}.png"; Image.fromarray(v).save(p, compress_level=6); print(" ", os.path.basename(p), v.shape[0], f"{os.path.getsize(p) / 1e6:.1f} MB", flush=True)


def main():
    A = sys.argv
    if A[1] == "sheets":
        out = f"{A[4]}/Content/Models/Hull"; os.makedirs(out, exist_ok=True); return write_sheets(A[2], A[3], out, *A[5:6])
    kit, ao = (pickle.load(open(f, "rb")) for f in A[2:4]); out = f"{A[5]}/Content/Models/Hull"; os.makedirs(out, exist_ok=True)
    ms = bay(pieces(kit, ao))
    D = json.load(open(f"{A[5]}/Content/Models/B17Fine.json"))
    near, far = write_shape(f"{out}/B17New.json", ms, A[4], A[5])
    write_pack(f"{out}/B17New.hull", ms, {p["name"]: p["pivot"] for p in D["parts"]}, near, far)


if __name__ == "__main__": main()
