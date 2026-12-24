"""A ship's file, finished for the battle: the shapes to draw her by at three distances, and the light that cannot reach
into her corners.

    python shipfine.py <out folder> <ship.json> [more.json ...] [--mid 36000] [--far 8000] [--no-cuts]

Run by any Python with numpy (no Blender needed); the slow arithmetic is shipfine.c, built beside a temporary folder with
the machine's own C compiler on first use. It takes any ship file of these tools (export.py) and writes one with:

  near    as it was, its flat faces cut finer only where a shadow falls across them (see `cut_for_shade`)
  mid     for a ship 120 to 600 points of the screen long: 30,000 to 40,000 faces (a destroyer about 14,000)
  far     for one shorter than that: 6,000 to 9,000 (a destroyer about 4,000)
  shade   in all three, 0 to 1 a point: how much of the sky reaches it (never under FLOOR), to be multiplied into the paint

Each mesh keeps `points facings paints triangles soot wear part` (and `salt` where the ship has it); `blend` and the
modeller's `clips` are left out (the stage moves its ships itself), and a boat's attack periscope stands raised, as
Tools/battle_ships_in.py leaves it. Parts, sockets, colours and sizes are untouched.

HOW MID AND FAR ARE MADE. One number, a length on the ship, decides both what is left out and how closely what stays is
followed: a fitting that would cover less than about a point of the screen goes (and every man), and every edge folds up
that moves her surface by less than about a third of that length. It is sought so that the count of faces comes out as
asked. A skin stays whole (an edge folds only where the skin does not pinch, no face may turn over), the lines where two
paints meet hold their place, and parts are never joined, so a turret still trains. What a simple face carries (facing,
rust, soot, salt, shade) is the mean of what the full ship carries over the ground that face stands for, never one
point's.
"""
import ctypes
import hashlib
import json
import math
import os
import subprocess
import sys
import tempfile
import time
from concurrent.futures import ThreadPoolExecutor

import numpy as np

import turnout

HERE = os.path.dirname(os.path.abspath(__file__))
THREADS = 2
RAYS = 64
FLOOR = 0.36                     # the darkest a point goes
DARK = 0.78                      # how much a point wholly shut in would lose (before the floor)
OPEN = 0.05                      # shut in less than this counts for nothing: open plating keeps its own colour
MEN = {"suit", "shirt", "vest", "helmet", "skin", "trousers", "hair", "boots", "apron", "flash"}
NO_CAST = {"line"}               # what throws no shadow (painted lines)
NO_SHADE = {"lamp", "lamp_red", "lamp_green"}
SPARE = {"battleship": (36000, 8000), "carrier": (34000, 8000), "cruiser": (26000, 7000), "destroyer": (14000, 4200), "merchant": (16000, 4600), "submarine": (12000, 3600)}


# ---- the C half --------------------------------------------------------------------------------------------------
def engine():
    src = os.path.join(HERE, "shipfine.c")
    text = open(src, "rb").read()
    lib = os.path.join(tempfile.gettempdir(), "shipfine-%s.so" % hashlib.sha256(text).hexdigest()[:12])
    if not os.path.exists(lib):
        tmp = lib + ".%d" % os.getpid()
        subprocess.run([os.environ.get("CC", "cc"), "-O3", "-shared", "-fPIC", src, "-o", tmp, "-lm"], check=True)
        os.replace(tmp, lib)
    L = ctypes.CDLL(lib)
    L.tree_new.restype = ctypes.c_void_p
    L.tree_free.argtypes = [ctypes.c_void_p]
    L.simplify.restype = ctypes.c_int
    return L


ENGINE = engine()
_d = lambda a: a.ctypes.data_as(ctypes.POINTER(ctypes.c_double))
_i = lambda a: a.ctypes.data_as(ctypes.POINTER(ctypes.c_int))


class Tree:
    """Triangles to cast rays at and to look up the nearest of."""

    def __init__(self, P, T):
        self.corners = np.ascontiguousarray(P[T].reshape(-1, 9), dtype=np.float64)
        self.n = len(T)
        self.at = ENGINE.tree_new(ctypes.c_int(self.n), _d(self.corners))

    def __del__(self):
        ENGINE.tree_free(self.at)

    @staticmethod
    def _split(n, size=4096):
        return [(a, min(a + size, n)) for a in range(0, n, size)]

    def occlude(self, P, N, reach, far, lift, rays=RAYS):
        P, N = (np.ascontiguousarray(a, dtype=np.float64) for a in (P, N))
        i = np.arange(rays) + 0.5
        r, th = np.sqrt(i / rays), i * math.pi * (3 - math.sqrt(5))
        D = np.ascontiguousarray(np.stack([r * np.cos(th), r * np.sin(th), np.sqrt(1 - r * r)], 1))
        occ, shut = np.zeros(len(P)), np.zeros(len(P))

        def run(ab):
            a, b = ab
            ENGINE.occlude(ctypes.c_void_p(self.at), ctypes.c_int(b - a), _d(P[a:]), _d(N[a:]), ctypes.c_int(rays), _d(D), ctypes.c_double(reach), ctypes.c_double(far),
                           ctypes.c_double(lift), _d(occ[a:]), _d(shut[a:]))
        with ThreadPoolExecutor(THREADS) as pool:
            list(pool.map(run, self._split(len(P))))
        return occ, shut

    def nearest(self, group, facing, P, N, G, least=0.35, far=6.0):
        P, N, facing = (np.ascontiguousarray(a, dtype=np.float64) for a in (P, N, facing))
        group, G = np.ascontiguousarray(group, dtype=np.int32), np.ascontiguousarray(G, dtype=np.int32)
        face, uv = np.full(len(P), -1, np.int32), np.zeros((len(P), 2))

        def run(ab):
            a, b = ab
            ENGINE.nearest(ctypes.c_void_p(self.at), _i(group), _d(facing), ctypes.c_int(b - a), _d(P[a:]), _d(N[a:]), _i(G[a:]), ctypes.c_double(least), ctypes.c_double(far), _i(face[a:]), _d(uv[a:]))
        with ThreadPoolExecutor(THREADS) as pool:
            list(pool.map(run, self._split(len(P))))
        return face, uv


def unit(v):
    return v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-12)


# ---- a mesh of the file, as arrays ---------------------------------------------------------------------------------
class Mesh:
    KEYS = ("wear", "soot", "salt", "shade")

    def __init__(self, z):
        self.P = np.array(z["points"], float).reshape(-1, 3)
        self.N = unit(np.array(z["facings"], float).reshape(-1, 3))
        self.T = np.array(z["triangles"], np.int64).reshape(-1, 3)
        n = len(self.P)
        self.paint = np.array(z["paints"], np.int32)
        self.part = np.array(z.get("part") or np.zeros(n), np.int32)
        self.A = {k: np.array(z[k], float) for k in self.KEYS if z.get(k) and len(z[k]) == n}
        self.drop_flat()

    def drop_flat(self):
        """Leaves out the faces with no face to them: a corner named twice, or three corners on one spot or one line, as
        the file will hold them. (Four of the ten named ships came with some; Blender falls over on them, and a mesh
        builder may.)"""
        P = np.round(self.P, 3)
        e = P[self.T]
        area = np.linalg.norm(np.cross(e[:, 1] - e[:, 0], e[:, 2] - e[:, 0]), axis=1)
        keep = area > 1e-9
        self.flat = int((~keep).sum())
        self.T = self.T[keep]

    def out(self, facings=2):
        self.drop_flat()
        def flat(a, digits):
            a = np.round(np.asarray(a, float).ravel(), digits) + 0.0
            return [int(v) if v == int(v) else float(v) for v in a.tolist()]
        z = {"points": flat(self.P, 3), "facings": flat(self.N, facings), "paints": self.paint.tolist(), "triangles": self.T.ravel().tolist()}
        for k in ("soot", "wear", "salt"):
            if k in self.A:
                z[k] = np.round(self.A[k]).astype(int).tolist()
        z["part"] = self.part.tolist()
        if "shade" in self.A:
            z["shade"] = flat(self.A["shade"], 2)
        return z


def welded(M, by_part=True):
    """The number of each point's place (points of one part a millimetre apart or less are one place)."""
    key = np.round(M.P * 1000.0).astype(np.int64)
    if by_part:
        key = np.concatenate([key, M.part[:, None].astype(np.int64)], 1)
    _, first, inv = np.unique(key, axis=0, return_index=True, return_inverse=True)
    return inv.ravel(), first


def islands(n, T):
    """Which piece each place belongs to (places joined by faces are one piece)."""
    up = list(range(n))

    def root(a):
        while up[a] != a:
            up[a] = up[up[a]]
            a = up[a]
        return a
    for a, b, c in T.tolist():
        ra, rb, rc = root(a), root(b), root(c)
        lo = min(ra, rb, rc)
        up[ra] = up[rb] = up[rc] = lo
    r = np.array([root(a) for a in range(n)])
    _, inv = np.unique(r, return_inverse=True)
    return inv.ravel()


# ---- shade ----------------------------------------------------------------------------------------------------------
def shade_of(occ, k=DARK):
    x = np.clip((occ - OPEN) / (0.92 - OPEN), 0.0, 1.0)
    return np.clip(1.0 - k * x ** 0.95, FLOOR, 1.0)


class Light:
    """What stands between each point of the full ship and the sky."""

    def __init__(self, D, M):
        names = D["paint_names"]
        spin = [k for k, p in enumerate(D.get("parts") or []) if p.get("kind") == "spin"]
        none = [k for k, n in enumerate(names) if n in NO_CAST]
        p = M.paint[M.T[:, 0]]
        cast = ~(np.isin(M.part[M.T[:, 0]], spin) | np.isin(p, none))
        e = M.P[M.T]
        area = np.linalg.norm(np.cross(e[:, 1] - e[:, 0], e[:, 2] - e[:, 0]), axis=1) * 0.5
        long = np.max([np.linalg.norm(e[:, i] - e[:, (i + 1) % 3], axis=1) for i in range(3)], axis=0)
        thin = (2 * area / np.maximum(long, 1e-6) < 0.05) & (long > 0.5)              # (rail wires, stays, aerials)
        self.men = np.isin(np.arange(len(names)), [k for k, n in enumerate(names) if n in MEN])
        self.tree = Tree(M.P, M.T[cast & ~thin])
        # (a man is not darkened by his own arms: what shades him is his ship)
        self.ship = Tree(M.P, M.T[cast & ~thin & ~self.men[p]]) if self.men[p].any() else self.tree
        self.reach = min(max(0.02 * D["length"] + 0.8, 2.4), 5.0)
        self.free = np.isin(np.arange(len(names)), [k for k, n in enumerate(names) if n in NO_SHADE])
        self.spin = spin

    def __call__(self, P, N, paint, rays=RAYS):
        """(how shut in, whether wholly inside something)"""
        occ, shut = np.zeros(len(P)), np.zeros(len(P))
        man = self.men[paint]
        for tree, at in ((self.tree, np.flatnonzero(~man)), (self.ship, np.flatnonzero(man))):
            if len(at):
                occ[at], shut[at] = tree.occlude(P[at], N[at], self.reach, 60.0, 0.03, rays)
        return occ, shut > 0.985


def face_out(D, M, log):
    """Turns the pieces of a named ship that were made inside out: plates joined over the edges two of them share, whose
    faces see no sky while their backs do (a funnel's mouth, a breakwater, a gallery's edge). The game draws a plate from
    its face only, so each was a hole. And a small open sheet seen from both sides (a floatplane's wing, the overhang of a
    flight deck) gets a back of its own, a centimetre behind its face. What a broken back lays open ("torn") looks into
    her on purpose and is left."""
    names = np.array(D["paint_names"])
    key = np.concatenate([np.round(M.P * 1000.0).astype(np.int64), M.part[:, None]], 1)
    W = np.unique(key, axis=0, return_inverse=True)[1].ravel()[M.T]
    a, b, f = W.ravel(), np.roll(W, -1, 1).ravel(), np.repeat(np.arange(len(M.T)), 3)
    k = np.minimum(a, b) * (int(W.max()) + 1) + np.maximum(a, b)
    order = np.argsort(k, kind="stable")
    k, f, up = k[order], f[order], (a < b)[order]
    first = np.flatnonzero(np.r_[True, k[1:] != k[:-1]])
    two = first[np.diff(np.r_[first, len(k)]) == 2]       # (an edge three plates meet on joins nothing)
    ok = up[two] != up[two + 1]
    i, j = f[two][ok], f[two + 1][ok]
    piece = np.arange(len(M.T))
    while True:                                           # (each plate takes the lowest number among its neighbours')
        now = piece.copy()
        np.minimum.at(now, i, piece[j])
        np.minimum.at(now, j, piece[i])
        now = now[now]
        if (now == piece).all():
            break
        piece = now
    piece = np.unique(piece, return_inverse=True)[1].ravel()
    e = M.P[M.T]
    n = np.cross(e[:, 1] - e[:, 0], e[:, 2] - e[:, 0])
    area = np.linalg.norm(n, axis=1) / 2.0
    n = unit(n)
    whole, count = np.bincount(piece, area), np.bincount(piece)
    # what each piece's face and back see, from at most 48 of its plates, picked by their size
    dice, by, start = np.random.default_rng(1), np.argsort(piece, kind="stable"), np.r_[0, np.cumsum(count)]
    at, share = [], []
    for g in range(len(count)):
        q = by[start[g]:start[g + 1]]
        if len(q) > 48 and whole[g] > 0:
            q = dice.choice(q, 48, p=area[q] / whole[g])
            share.append(np.full(48, 1.0 / 48))
        else:
            share.append(area[q] / max(whole[g], 1e-12))
        at.append(q)
    at, share = np.concatenate(at), np.concatenate(share)
    tree, sees = Tree(M.P, M.T), []
    for side in (1.0, -1.0):
        v = np.zeros(len(at))
        for w in ((1, 1, 1), (6, 1, 1), (1, 6, 1), (1, 1, 6)):
            q = np.einsum("j,ijk->ik", np.array(w, float) / sum(w), e[at])
            v += (1.0 - tree.occlude(q, side * n[at], 60.0, 120.0, 0.004, 32)[1]) / 4.0
        sees.append(np.bincount(piece[at], share * v, len(count)))
    face, back = sees
    torn = np.bincount(piece, names[M.paint[M.T[:, 0]]] == "torn") > 0
    wrong = (back > 0.1) & (face < 0.1 * back) & ~torn
    turn, line = wrong[piece], ((back > 0.1) & ~wrong & ~torn & (count <= 64) & (whole > 0.2))[piece]
    log("      pieces turned right side out: %d, %d faces, %.0f square metres; sheets given a back: %d, %d faces" % (
        wrong.sum(), turn.sum(), area[turn].sum(), len(np.unique(piece[line])), line.sum()))
    if not (turn | line).any():
        return
    # either way her new plates go round the other way, on points of their own that look the other way
    def other_side(faces, behind):
        old, new = np.unique(faces, return_inverse=True)
        made = (len(M.P) + new.reshape(-1, 3))[:, ::-1]
        M.P, M.N = np.concatenate([M.P, M.P[old] - behind * M.N[old]]), np.concatenate([M.N, -M.N[old]])
        M.paint, M.part = np.concatenate([M.paint, M.paint[old]]), np.concatenate([M.part, M.part[old]])
        for q in M.A:
            M.A[q] = np.concatenate([M.A[q], M.A[q][old]])
        return made

    kept = M.T[~turn]
    M.T = np.concatenate([kept, other_side(M.T[turn], 0.0), other_side(M.T[line], 0.01)])
    used, to = np.unique(M.T, return_inverse=True)
    M.T = to.reshape(-1, 3)
    M.P, M.N, M.paint, M.part = M.P[used], M.N[used], M.paint[used], M.part[used]
    for q in M.A:
        M.A[q] = M.A[q][used]


def drop_buried(D, M, log):
    """Leaves out the faces no one can ever see: those of a half of her hull and what is fixed to it that lie wholly
    within something solid of the same half (the foot of a mast under its deck, a pipe's end in a wall). What trains,
    lifts or turns hides and shows things, so none of it is counted, and nothing of what a broken back lays open goes."""
    names = D["paint_names"]
    parts = D.get("parts") or []
    torn = np.isin(np.arange(len(names)), [k for k, n in enumerate(names) if n == "torn"])
    keep = np.ones(len(M.T), bool)
    for k, p in enumerate(parts):
        if p["name"] not in ("fore", "aft"):
            continue
        idx = np.flatnonzero(M.part[M.T[:, 0]] == k)
        if len(idx) < 100:
            continue
        T = M.T[idx]
        tree = Tree(M.P, T)
        e = M.P[T]
        n = unit(np.cross(e[:, 1] - e[:, 0], e[:, 2] - e[:, 0]))
        shut = np.zeros(len(idx), bool)
        shut[:] = ~torn[M.paint[T[:, 0]]]
        # (its middle, the middles of its edges and well into each corner: a deck's plate that comes a hand's breadth out from
        # under a wall stays, or she is open to the sea along the wall's foot)
        for w in ((1, 1, 1), (8, 1, 1), (1, 8, 1), (1, 1, 8), (12, 12, 1), (1, 12, 12), (12, 1, 12), (60, 1, 1), (1, 60, 1), (1, 1, 60)):
            at = np.flatnonzero(shut)
            if not len(at):
                break
            q = np.einsum("j,ijk->ik", np.array(w, float) / sum(w), e[at])
            occ, sh = tree.occlude(q, n[at], 60.0, 120.0, 0.004, 48)
            shut[at] = (sh > 0.999) & (occ > 0.3)
        # (and a broad plate every quarter metre: a roof may be hidden by a wall along one edge and a floor over the other,
        # with a strip between them that is seen)
        long = np.sqrt(((e - e[:, [1, 2, 0]]) ** 2).sum(2)).max(1)
        steps = np.minimum(np.ceil(long / 0.25), 60).astype(int)
        at, w = [], []
        for k in np.unique(steps[shut & (steps > 3)]):
            grid = np.array([(a + 1 / 3, b + 1 / 3, k - a - b - 2 / 3) for a in range(k) for b in range(k - a)]) / k
            who = np.flatnonzero(shut & (steps == k))
            at.append(np.repeat(who, len(grid)))
            w.append(np.tile(grid, (len(who), 1)))
        if at:
            at, w = np.concatenate(at), np.concatenate(w)
            occ, sh = tree.occlude(np.einsum("ij,ijk->ik", w, e[at]), n[at], 60.0, 120.0, 0.004, 48)
            shut[at[~((sh > 0.999) & (occ > 0.3))]] = False
        keep[idx[shut]] = False
    gone = int((~keep).sum())
    M.T = M.T[keep]
    used = np.unique(M.T)
    to = np.full(len(M.P), -1)
    to[used] = np.arange(len(used))
    M.T = to[M.T]
    M.P, M.N, M.paint, M.part = M.P[used], M.N[used], M.paint[used], M.part[used]
    for k in M.A:
        M.A[k] = M.A[k][used]
    log("      buried, and left out: %d faces" % gone)


def shade_near(D, M, light, log):
    occ, inside = light(M.P, M.N, M.paint)
    s = shade_of(occ)
    s[inside] = np.nan                       # (a point within a solid: its neighbours in the open say, below)
    spin = np.isin(M.part, light.spin)
    s[spin | light.free[M.paint]] = 1.0
    # (the places where the skin turns a corner keep each side's own; what lies at one place with one facing agrees)
    a, b, c = M.T.T
    for _ in range(3):
        bad = np.isnan(s)
        if not bad.any():
            break
        tot, cnt = np.zeros(len(s)), np.zeros(len(s))
        for x, y in ((a, b), (b, a), (b, c), (c, b), (c, a), (a, c)):
            ok = ~np.isnan(s[y])
            np.add.at(tot, x[ok], s[y[ok]])
            np.add.at(cnt, x[ok], 1)
        fill = bad & (cnt > 0)
        s[fill] = np.maximum(tot[fill] / cnt[fill] * 0.6, FLOOR)       # (beside a wall's foot: well into its shadow)
    s[np.isnan(s)] = FLOOR
    M.A["shade"] = s
    M.inside = inside
    log("      shade: reach %.1f m, mean %.2f, under 0.9: %d%%, at the floor %d%%" % (light.reach, s.mean(), 100 * (s < 0.9).mean(), 100 * (s <= FLOOR + 1e-6).mean()))


def cut_for_shade(D, M, light, log, most=0.16, passes=4):
    """Cuts the ship's broad flat faces finer where a shadow falls across them. A deck is laid in strips metres wide,
    and shade is kept point by point: without this the dark under a boat would either be missed or be smeared from one
    point of the deck to the next. An edge is halved where the shade at its middle is far from what its two ends would
    give it; every face on that edge is cut with it, so no gap opens."""
    names = D["paint_names"]
    least = min(max(D["length"] * 0.0032, 0.42), 0.9)
    spare = int(len(M.T) * most)
    broad_paints = np.isin(np.arange(len(names)), [k for k, n in enumerate(names) if n.split(".")[0] in ("deck", "planks", "flight", "lino", "roof", "upper", "hull", "wa_blue", "wa_green", "upper_b", "upper_g", "steel", "door", "boat", "canvas")])
    made = 0
    for step in range(passes):
        if spare <= 0:
            break
        place, _ = welded(M, by_part=False)
        T = M.T
        E = np.concatenate([T[:, [0, 1]], T[:, [1, 2]], T[:, [2, 0]]])
        K = np.sort(place[E], 1)
        L = np.linalg.norm(M.P[E[:, 0]] - M.P[E[:, 1]], axis=1)
        s = M.A["shade"]
        ok = (L > 2 * least) & broad_paints[M.paint[E[:, 0]]] & ~(M.inside[E[:, 0]] & M.inside[E[:, 1]])
        ok &= ~np.isin(M.part[E[:, 0]], light.spin)
        idx = np.flatnonzero(ok)
        if not len(idx):
            break
        P, N = (M.P[E[idx, 0]] + M.P[E[idx, 1]]) * 0.5, unit(M.N[E[idx, 0]] + M.N[E[idx, 1]])
        occ, inside = light(P, N, M.paint[E[idx, 0]], 40)
        want = shade_of(occ)
        guess = (s[E[idx, 0]] + s[E[idx, 1]]) * 0.5
        off = np.where(inside, 0.0, np.abs(want - guess))
        # (one end inside a solid, the other in the open: the foot of a wall runs across here)
        foot = M.inside[E[idx, 0]] != M.inside[E[idx, 1]]
        off = np.where(foot, np.maximum(off, 0.09), off)
        gain = off * np.minimum(L[idx], 6.0)
        take = off > 0.07
        idx, gain = idx[take], gain[take]
        keys, inv = np.unique(K[idx], axis=0, return_inverse=True)
        inv = inv.ravel()
        g = np.zeros(len(keys))
        np.maximum.at(g, inv, gain)
        n = min(len(keys), spare // 2)
        keys = keys[np.argsort(-g)[:n]]
        if not len(keys):
            break
        before = len(M.T)
        halve(M, place, keys)
        shade_near(D, M, light, lambda *_: None)
        spare -= len(M.T) - before
        made += len(M.T) - before
    log("      cut finer for its shadows: %d faces more" % made)


def halve(M, place, keys):
    """Halves the edges named by the pairs of places in `keys`, in every face they are in."""
    base = int(place.max()) + 1
    want = set((keys[:, 0] * base + keys[:, 1]).tolist())
    new_p, made = [], {}

    def middle(a, b):
        k = (a, b) if a < b else (b, a)
        if k not in made:
            made[k] = len(M.P) + len(new_p)
            new_p.append(k)
        return made[k]
    pl = place.tolist()
    out = []
    for f in M.T.tolist():
        cut = []
        for i in range(3):
            a, b = pl[f[i]], pl[f[(i + 1) % 3]]
            cut.append((min(a, b) * base + max(a, b)) in want)
        n = sum(cut)
        if n == 0:
            out.append(f)
            continue
        if n == 3:
            m = [middle(f[i], f[(i + 1) % 3]) for i in range(3)]
            out += [[f[0], m[0], m[2]], [m[0], f[1], m[1]], [m[2], m[1], f[2]], m]
        elif n == 1:
            i = cut.index(True)
            a, b, c = f[i], f[(i + 1) % 3], f[(i + 2) % 3]
            m = middle(a, b)
            out += [[a, m, c], [m, b, c]]
        else:
            i = cut.index(False)                    # (the edge left whole)
            a, b, c = f[i], f[(i + 1) % 3], f[(i + 2) % 3]
            m1, m2 = middle(b, c), middle(c, a)
            out.append([m1, c, m2])
            # (the quarter left over is cut across its shorter way: from the end of the longer of the two halved edges)
            d1 = np.sum((M.P[a] - (M.P[b] + M.P[c]) * 0.5) ** 2)
            d2 = np.sum((M.P[b] - (M.P[c] + M.P[a]) * 0.5) ** 2)
            out += [[a, b, m1], [a, m1, m2]] if d1 < d2 else [[a, b, m2], [b, m1, m2]]
    q = np.array(new_p, np.int64).reshape(-1, 2)
    a, b = q[:, 0], q[:, 1]
    M.P = np.concatenate([M.P, (M.P[a] + M.P[b]) * 0.5])
    M.N = np.concatenate([M.N, unit(M.N[a] + M.N[b])])
    M.paint = np.concatenate([M.paint, M.paint[a]])
    M.part = np.concatenate([M.part, M.part[a]])
    for k in list(M.A):
        M.A[k] = np.concatenate([M.A[k], (M.A[k][a] + M.A[k][b]) * 0.5])
    M.T = np.array(out, np.int64)


# ---- mid and far -----------------------------------------------------------------------------------------------------
class Pieces:
    """The full ship as loose pieces (each a hull, a house, a gun, a rail's wire), and how big each looks."""

    def __init__(self, D, M):
        self.M, self.names = M, D["paint_names"]
        self.place, first = welded(M)
        T = self.place[M.T]
        self.V = M.P[first]
        ok = (T[:, 0] != T[:, 1]) & (T[:, 1] != T[:, 2]) & (T[:, 0] != T[:, 2])
        # (a face laid twice, back to back or on itself, counts once each way)
        self.T, self.src = T[ok], np.flatnonzero(ok)
        self.piece_of_place = islands(len(self.V), self.T)
        self.pc = self.piece_of_place[self.T[:, 0]]
        n = self.n = int(self.piece_of_place.max()) + 1
        e = self.V[self.T]
        cr = np.cross(e[:, 1] - e[:, 0], e[:, 2] - e[:, 0])
        self.area = np.linalg.norm(cr, axis=1) * 0.5
        self.facing = unit(cr)
        self.paint = M.paint[M.T[self.src, 0]]
        self.faces = np.bincount(self.pc, minlength=n)
        self.skin = np.bincount(self.pc, self.area, minlength=n)
        # (each piece's three widths, along its own axes)
        cnt = np.maximum(np.bincount(self.piece_of_place, minlength=n), 1)
        mid = np.stack([np.bincount(self.piece_of_place, self.V[:, a], minlength=n) / cnt for a in range(3)], 1)
        d = self.V - mid[self.piece_of_place]
        C = np.stack([np.bincount(self.piece_of_place, d[:, a] * d[:, b], minlength=n) / cnt for a in range(3) for b in range(3)], 1).reshape(-1, 3, 3)
        _, ax = np.linalg.eigh(C + np.eye(3) * 1e-12)
        w = np.einsum("ij,ijk->ik", d, ax[self.piece_of_place])
        lo, hi = np.full((n, 3), 1e9), np.full((n, 3), -1e9)
        np.minimum.at(lo, self.piece_of_place, w)
        np.maximum.at(hi, self.piece_of_place, w)
        self.size = np.sort(hi - lo, 1)[:, ::-1]                    # longest, middle, least
        man = np.isin(self.paint, [k for k, nm in enumerate(self.names) if nm in MEN])
        self.man = np.bincount(self.pc, self.area * man, minlength=n) > 0.45 * self.skin
        seen = ~M.inside[M.T[self.src]].all(1)
        self.seen = np.bincount(self.pc, self.area * seen, minlength=n) / np.maximum(self.skin, 1e-9)
        self.long = D["length"]

    def kept(self, s):
        """Which pieces still show where a point of the screen is `s` metres."""
        a, b = self.size[:, 0], self.size[:, 1]
        look = np.minimum(a * b, self.skin * 0.5) / (s * s)
        thick = self.skin / (math.pi * np.maximum(a, 1e-6))        # (how thick a wire is, however it winds)
        keep = (look > 1.6) & (b > 0.22 * s) & (a > 1.8 * s) & (thick > 0.2 * s)
        mast = (a > 0.032 * self.long) & (thick > 0.11)            # (masts, booms, gun barrels: thin, but they are her outline)
        keep |= mast
        keep &= ~self.man & (self.seen > 0.004)
        return keep

    def at(self, s, target=0, slack=0.36):
        """Her shape where a point is `s` metres: (places, faces, which face of the full ship each was)."""
        keep = self.kept(s)[self.pc]
        T0 = self.T[keep]
        use, inv = np.unique(T0, return_inverse=True)
        V = np.ascontiguousarray(self.V[use].copy())
        T = np.ascontiguousarray(inv.reshape(-1, 3).astype(np.int32))
        label = np.ascontiguousarray(self.paint[keep].astype(np.int32))
        lock = np.zeros(len(V), np.int32)
        alive = np.zeros(len(T), np.int32)
        ENGINE.simplify(ctypes.c_int(len(V)), _d(V), ctypes.c_int(len(T)), _i(T), _i(label), _i(lock), ctypes.c_int(max(target, 8)), ctypes.c_double(slack * s),
                        ctypes.c_double(0.6), ctypes.c_double(3.0), _i(alive))
        al = alive.astype(bool)
        return V, T[al].astype(np.int64), np.flatnonzero(keep)[al]


def simpler(D, M, pieces, target, log, name):
    lo, hi = 0.02, 8.0
    best = None
    for _ in range(11):
        s = math.sqrt(lo * hi)
        V, T, src = pieces.at(s)
        if len(T) <= target:
            hi, best = s, (s, V, T, src)
        else:
            lo = s
        if best is not None and len(best[2]) > target * 0.94:
            break
    s, V, T, src = best
    keep = pieces.kept(s)
    out = carry(M, pieces, V, T, src, keep)
    log("      %s: %d faces, %d points; a point of the screen is %.2f m (made for %.0f points long); %d of %d pieces kept" % (
        name, len(out.T), len(out.P), s, D["length"] / s, keep.sum(), pieces.n))
    return out


def carry(M, pieces, V, T, src, keep, crease=28.0):
    """What the full ship carries, brought to her simple shape: each corner takes the mean over the ground about it."""
    e = V[T]
    cr = np.cross(e[:, 1] - e[:, 0], e[:, 2] - e[:, 0])
    area, facing = np.linalg.norm(cr, axis=1) * 0.5, unit(cr)
    piece = pieces.pc[src].astype(np.int32)
    paint = pieces.paint[src]
    # ---- places all over the full ship, thicker than her points
    kf = np.flatnonzero(keep[pieces.pc] & (pieces.area > 1e-8))
    ground = pieces.area[kf]
    n_of = np.maximum(1, np.ceil(ground / (ground.sum() / 420000.0))).astype(int)
    rg = np.random.default_rng(1)
    f = np.repeat(kf, n_of)
    w = np.repeat(ground / n_of, n_of)
    u, v = rg.random(len(f)), rg.random(len(f))
    flip = u + v > 1
    u[flip], v[flip] = 1 - u[flip], 1 - v[flip]
    B = np.stack([1 - u - v, u, v], 1)
    tri = M.T[pieces.src[f]]
    P = np.einsum("ij,ijk->ik", B, M.P[tri])
    N = unit(np.einsum("ij,ijk->ik", B, M.N[tri]))
    keys = [k for k in M.KEYS if k in M.A]
    vals = [np.einsum("ij,ij->i", B, M.A[k][tri]) for k in keys]
    hid = M.inside[tri].all(1)                                              # (what no one sees says nothing of what is seen)
    w = np.where(hid, w * 1e-3, w)
    tree = Tree(V, T)
    # (paint to paint: a black funnel cap's soot is not its grey's)
    group, G = piece * 64 + paint, (pieces.pc[f] * 64 + pieces.paint[f]).astype(np.int32)
    fc, uv = tree.nearest(group, facing, P, pieces.facing[f], G, 0.2, max(3.0, 0.02 * pieces.long))
    hit = fc >= 0
    fc, uv, w, N = fc[hit], uv[hit], w[hit], N[hit]
    bw = np.stack([1 - uv[:, 0] - uv[:, 1], uv[:, 0], uv[:, 1]], 1).clip(0) * w[:, None]
    corner = (fc[:, None] * 3 + np.arange(3)).ravel()
    nc = len(T) * 3
    tot = np.bincount(corner, bw.ravel(), minlength=nc)
    mean = lambda a: np.bincount(corner, (bw * a[:, None]).ravel(), minlength=nc) / np.maximum(tot, 1e-12)
    nrm = np.stack([mean(N[:, a]) for a in range(3)], 1)
    # (what a corner gathers leans toward its face's middle; undo it, which for an even slope is exact)
    g = nrm.reshape(-1, 3, 3)
    sharp = (4 * g - g.sum(1, keepdims=True)).reshape(-1, 3)
    good = (np.bincount(fc, minlength=len(T)) >= 10).repeat(3) & (np.linalg.norm(sharp, axis=1) > 0.3)
    nrm = np.where(good[:, None], sharp, nrm)
    fn = facing.repeat(3, 0)
    empty = (tot < 1e-10) | (np.linalg.norm(nrm, axis=1) < 1e-3)
    nrm = np.where(empty[:, None], fn, unit(nrm))
    off = np.einsum("ij,ij->i", nrm, fn) < 0.35
    nrm[off] = fn[off]
    att = {k: np.where(tot > 1e-10, mean(a[hit]), np.nan) for k, a in zip(keys, vals)}
    # ---- the corners about a place that face one way are one point
    at = T.ravel()
    order = np.argsort(at, kind="stable")
    cos = math.cos(math.radians(crease))
    fa = np.maximum(area, 1e-9).repeat(3)
    group_of = np.full(nc, -1)
    normals = []
    starts = np.flatnonzero(np.r_[True, np.diff(at[order]) > 0, True])
    for a, b in zip(starts[:-1], starts[1:]):
        left = order[a:b].tolist()
        while left:
            seed = max(left, key=lambda c: fa[c])
            n, got = nrm[seed], [seed]
            left.remove(seed)
            grew = True
            while grew:
                grew = False
                for c in list(left):
                    if max(float(nrm[c] @ nrm[g_]) for g_ in got) > cos and float(nrm[c] @ n) > 0.5:
                        got.append(c)
                        left.remove(c)
                        grew = True
            sm = (nrm[got] * fa[got, None]).sum(0)
            for c in got:
                group_of[c] = len(normals)
            normals.append(sm / max(np.linalg.norm(sm), 1e-9))
    normals = np.array(normals)
    pt = paint.repeat(3)
    key = group_of.astype(np.int64) * 64 + pt
    _, first, inv = np.unique(key, return_index=True, return_inverse=True)
    inv = inv.ravel()
    R = Mesh.__new__(Mesh)
    R.P, R.N, R.T = V[at[first]], normals[group_of[first]], inv.reshape(-1, 3)
    R.paint, R.part = pt[first].astype(np.int32), M.part[M.T[pieces.src[src], 0]].repeat(3)[first]
    R.A = {}
    for k in keys:
        x = att[k]
        ok = ~np.isnan(x)
        ww = np.where(ok, np.maximum(tot, 1e-9), 0.0)
        t = np.bincount(inv, ww, minlength=len(first))
        val = np.bincount(inv, ww * np.nan_to_num(x), minlength=len(first)) / np.maximum(t, 1e-15)
        blank = t < 1e-14
        if blank.any():                                                     # (a corner no ground fell to: its face's own, or plain)
            three = np.where(ok, np.nan_to_num(x), 0.0).reshape(-1, 3).sum(1) / np.maximum(ok.reshape(-1, 3).sum(1), 1)
            fm = np.where(ok.reshape(-1, 3).any(1), three, 1.0 if k == "shade" else 0.0).repeat(3)
            val[blank] = fm[first[blank]]
        R.A[k] = val
    return R


# ---- a whole file -----------------------------------------------------------------------------------------------------
def raise_scopes(model):
    """A boat's attack periscope stands raised, as her 'periscope' clip leaves it (Tools/battle_ships_in.py's own rule)."""
    clip = (model.get("clips") or {}).get("periscope")
    if not clip:
        return
    parts = model.get("parts", [])
    for track in clip.get("tracks", []):
        part = track.get("part")
        if part is None or part >= len(parts) or not parts[part]["name"].startswith("periscope") or not track.get("slide"):
            continue
        rise = track["slide"][-1][1]
        axis = parts[part].get("axis") or [0.0, 0.0, 1.0]
        for zoom in ("near", "far"):
            mesh = model.get(zoom)
            if not mesh:
                continue
            for k, owner in enumerate(mesh.get("part", [])):
                if owner == part:
                    for a in range(3):
                        mesh["points"][3 * k + a] = round(mesh["points"][3 * k + a] + axis[a] * rise, 4)
        for socket in model.get("sockets", []):
            if socket["name"] == parts[part]["name"]:
                socket["at"] = [round(socket["at"][a] + axis[a] * rise, 4) for a in range(3)]


def class_of(D):
    s = (str(D.get("stands_for") or "") + " " + str(D.get("name") or "")).lower()
    for c, words in (("submarine", ("submarine", "u-boat", "uboat")), ("destroyer", ("destroyer", "corvette", "frigate", "escort ship")), ("cruiser", ("cruiser",)),
                     ("merchant", ("freighter", "tanker", "troopship", "merchant", "liner", "landing")), ("carrier", ("carrier",)), ("battleship", ("battleship",))):
        if any(w in s for w in words):
            return c
    return "battleship" if D["length"] > 185 else "cruiser" if D["length"] > 135 else "destroyer"


CUTS = {"destroyer": .07, "submarine": .07, "merchant": .05, "cruiser": .05, "battleship": .06}


def finish(D, mid=None, far=None, cuts=True, log=print, buried=False):
    """The finished form of a ship's model (the dictionary of her file), as a new dictionary."""
    if D.get("kind") != "ship":
        raise SystemExit("not a ship model: kind %r" % D.get("kind"))
    raise_scopes(D)
    plates, area = turnout.mend(D["near"], D["paint_names"], D["length"])   # (her shell's plates all looking outward, before anything is measured on them)
    if plates:
        log("      plates of her hull turned to look outward: %d, %.0f square metres" % (plates, area))
    tm, tf = SPARE[class_of(D)]
    tm, tf = mid or tm, far or tf
    M = Mesh(D["near"])
    n0 = len(M.T)
    if M.flat:
        log("      %d faces with no face to them left out" % M.flat)
    if buried:
        drop_buried(D, M, log)
    else:
        face_out(D, M, log)     # (the class ships' own maker, ship.py, lays its pieces right side out)
    light = Light(D, M)
    shade_near(D, M, light, log)
    if cuts:
        cut_for_shade(D, M, light, log, most=CUTS.get(class_of(D), .11) if buried else .16)
        shade_near(D, M, light, log)
    pieces = Pieces(D, M)
    middle = simpler(D, M, pieces, tm, log, "mid")
    little = simpler(D, M, pieces, tf, log, "far")
    log("      near: %d faces (%d before), %d points" % (len(M.T), n0, len(M.P)))
    R = {k: v for k, v in D.items() if k not in ("clips", "near", "far", "mid")}
    R["near"], R["mid"], R["far"] = M.out(), middle.out(3), little.out(3)
    return R


def check(R):
    """What must hold of a finished file; a list of what does not."""
    bad = []
    np_ = len(R["paint_names"])
    for z in ("near", "mid", "far"):
        m = R[z]
        n = len(m["paints"])
        for k in ("points", "facings"):
            if len(m[k]) != 3 * n:
                bad.append("%s %s: %d for %d points" % (z, k, len(m[k]), n))
        for k in ("soot", "wear", "part", "shade") + (("salt",) if "salt" in m else ()):
            if len(m.get(k, [])) != n:
                bad.append("%s %s: %d for %d points" % (z, k, len(m.get(k, [])), n))
        if max(m["triangles"]) >= n or max(m["paints"]) >= np_ or max(m["part"]) >= len(R["parts"]):
            bad.append(z + ": a number past the end")
        if min(m["shade"]) < 0.35 or max(m["shade"]) > 1:
            bad.append(z + ": shade out of bounds")
        P, N, T = np.array(m["points"]).reshape(-1, 3), np.array(m["facings"]).reshape(-1, 3), np.array(m["triangles"]).reshape(-1, 3)
        e = P[T]
        f = np.cross(e[:, 1] - e[:, 0], e[:, 2] - e[:, 0])
        a = np.linalg.norm(f, axis=1)
        if (a <= 1e-9).any() or len(set(map(tuple, T[(T[:, 0] == T[:, 1]) | (T[:, 1] == T[:, 2]) | (T[:, 0] == T[:, 2])].tolist()))):
            bad.append("%s: %d faces with no face to them" % (z, (a <= 1e-9).sum()))
        d = np.einsum("ij,ij->i", f / np.maximum(a, 1e-12)[:, None], unit(N[T].sum(1)))
        turned = ((d < 0) & (a > 1e-4)).sum()
        if turned > len(T) * 0.002:
            bad.append("%s: %d faces look the other way from their facings" % (z, turned))
        if len(set(m["part"])) < 2:
            bad.append(z + ": one part only")
    return bad


def main(argv):
    opt = {a.split("=")[0]: a.split("=")[1] if "=" in a else True for a in argv if a.startswith("--")}
    names = [a for a in argv if not a.startswith("--")]
    if len(names) < 2:
        print(__doc__)
        return 2
    out = names[0]
    os.makedirs(out, exist_ok=True)
    wrong = 0
    for path in names[1:]:
        t = time.time()
        with open(path) as f:
            D = json.load(f)
        name = os.path.splitext(os.path.basename(path))[0]
        print("  %s (%s, %s)" % (name, D.get("name"), class_of(D)), flush=True)
        R = finish(D, int(opt["--mid"]) if "--mid" in opt else None, int(opt["--far"]) if "--far" in opt else None, "--no-cuts" not in opt)
        bad = check(R)
        for b in bad:
            print("      WRONG:", b)
        wrong += len(bad)
        to = os.path.join(out, name + ".json")
        with open(to + ".tmp", "w") as f:
            json.dump(R, f, separators=(",", ":"))
        os.replace(to + ".tmp", to)
        print("      %.1f MB in %.0f s" % (os.path.getsize(to) / 1e6, time.time() - t), flush=True)
    return 1 if wrong else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
