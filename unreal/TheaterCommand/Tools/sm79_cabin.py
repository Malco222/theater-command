"""The SM.79's cabin (Brian, 23 December 2026: "make sure all the planes have the same level of detail and glass
cockpits"). The modeller laid her hump, her pilots' cabin and the roof of her fuselage as three bodies through one another,
and the roof came out on top: from outside her windscreen and side windows were sheet metal, with slivers of glass standing
out of it. Her dorsal gun stood out of a closed hump with nobody behind it.

    python Tools/sm79_cabin.py Content/Models/SM79.json          lays the new cabin into the file, in place
    python Tools/plane_shade.py Content/Models/SM79.json          then: her corner shade, baked again
    python Tools/sm79_cabin.py --check Content/Models/SM79.json   says whether a file has it, changes nothing

Needs numpy and scipy. Run once on the file of 23 December 2026 (it refuses a file that has the new cabin).

What is taken out, near shape and far one alike: everything of her skin, panes, lines and rivets between CUT_BACK and
CUT_FRONT along her and above CUT_Z. Triangles that cross that box are cut at its faces, their values with them.

What is laid in its place, by the measures of her three-view (italy_sm79.py of the modeller's tools: its side view's top,
2 to 3 cm; the windows' places are read off the same side view, 88.8 pixels to the metre):

- one skin from her deck ahead of the windscreen over the hump to her roof behind the dorsal gunner, lapped a finger over
  the skin that stays;
- her windscreen: two flat panes that meet at a middle post, a cut-off pane beside each, two side windows a side, and the
  two windows a side under the hump's end, each pane in a frame that stands a centimetre proud;
- the step at the hump's end, open to the gunner's place, its rim, and the opening he stands in;
- behind the glass: an instrument panel under a coaming, a control wheel before each pilot and his arms to it, a floor, a
  bulkhead with a doorway (the skin's own inside is laid by the game, Battle/AirGlass.h's lining);
- her dorsal gunner, who is her second pilot's own shape turned about and stood in the opening, with arms to his gun; the
  gun gets the breech it lacked.

Her pilots go up and back a hand's breadth with their seats: Tools/men_inside.py had sunk them under the old roof, and the
new windows stand higher. Her bomb bay and her guns' parts, pivots and sockets stay where they were.
"""
import json
import math
import sys

import numpy as np
from scipy.sparse import coo_matrix
from scipy.sparse.csgraph import connected_components
from scipy.spatial import cKDTree

CUT_FRONT, CUT_BACK, CUT_Z = 2.2, -0.8, 0.55
LAP, PROUD = 0.015, 0.0012                                 # metres the new skin lies over the old at the cut, and off it
SAID = " Her cabin, her windows and her dorsal gunner laid anew by Tools/sm79_cabin.py (24 December 2026)."

# her fuselage's own sections beside the cut, as the modeller gave them: x, middle, half width, half height
FRONT = (0.0775, 0.725, 0.7775)                             # at CUT_FRONT
BACK = (0.267, 0.73, 1.117)                                # at CUT_BACK
SQUARE = 4.5
# the side view's top of the hump (x, z), to the step; behind it her roof
TOP = [(1.48, 1.41), (1.4, 1.468), (1.2, 1.558), (1.0, 1.637), (0.8, 1.693), (0.6, 1.738), (0.4, 1.761), (0.2, 1.772), (0.14, 1.772)]
ROOF = [(0.1, 1.45), (-0.5, 1.45), (-0.8, 1.384)]
STEP = 0.12                                                # the hump ends here
SILL = [(1.48, 0.80), (1.17, 0.84), (0.44, 1.02), (-0.22, 1.10), (-0.8, 1.12)]      # the windows' lower edge, and
HEAD = [(1.48, 1.14), (1.17, 1.18), (0.44, 1.32), (0.1, 1.36), (-0.22, 1.37), (-0.8, 1.30)]     # their upper one
HOLE = (0.10, -0.34, 0.30)                                 # the gunner's opening: from, to, half its width
WINDOWS = [(0.44, 0.15), (0.09, -0.22)]                    # the two behind the wing's leading edge, a side
V = [0.0, 0.18, 0.40, 0.62, 0.84, 1.0]                     # rows of the skin: the cut, the shoulder, the sill, the head, y = HOLE, the ridge


def lerp(table, x):
    t = sorted(table)
    return float(np.interp(x, [p[0] for p in t], [p[1] for p in t]))


def ss(a, b, x):
    t = min(max((x - a) / (b - a), 0.0), 1.0)
    return t * t * (3 - 2 * t)


def box_y(sec, z, p=SQUARE):
    zc, w, h = sec
    return w * max(1.0 - min(abs(z - zc) / h, 1.0) ** p, 0.0) ** (1.0 / p)


def box_z(sec, y, p=SQUARE):
    zc, w, h = sec
    return zc + h * max(1.0 - min(abs(y) / w, 1.0) ** p, 0.0) ** (1.0 / p)


def section(x):
    """her section behind the windscreen: half width, where its upright side ends, its top and how square it is"""
    hump = x > STEP
    return 0.73, 0.38 + 0.21 * (3.28 - x) if x > -0.1 else 1.09, lerp(TOP if hump else ROOF, x), 2.0 if hump else 4.0


def side_y(x, z):
    w, zb, zt, p = section(x)
    y = w if z <= zb else w * max(1.0 - min((z - zb) / (zt - zb), 1.0) ** p, 0.0) ** (1.0 / p)
    k = ss(-0.45, CUT_BACK, x) if x < -0.45 else 0.0
    return y + (box_y(BACK, z) - y) * k


def side_z(x, y):
    w, zb, zt, p = section(x)
    z = zb + (zt - zb) * max(1.0 - min(y / w, 1.0) ** p, 0.0) ** (1.0 / p)
    k = ss(-0.45, CUT_BACK, x) if x < -0.45 else 0.0
    return z + (box_z(BACK, y) - z) * k


def aft(x, v):
    """a point of her skin behind the windscreen: x along her, v from the cut (0) to the ridge (1), starboard side"""
    zl, zu = lerp(SILL, x), lerp(HEAD, x)
    low = CUT_Z - LAP
    if v <= V[3]:
        z = float(np.interp(v, V[:4], [low, 0.5 * (low + zl), zl, zu]))
        y = side_y(x, z)
        return np.array([x, y + PROUD * (1 - ss(0.0, 0.1, v)), z])
    # (round the shoulder by even steps of angle, so that the turn to the roof is round)
    y0, yh = side_y(x, zu), HOLE[2]
    if v <= V[4]:
        a0, a1 = math.acos(min(y0 / 0.73, 1.0)), math.acos(yh / 0.73)
        y = 0.73 * math.cos(a0 + (a1 - a0) * (v - V[3]) / (V[4] - V[3]))
    else:
        y = yh * (V[5] - v) / (V[5] - V[4])
    z = side_z(x, y)
    return np.array([x, y, z if v > V[3] else zu])


def deck_section(x):
    """her fuselage under and ahead of the windscreen: the deck she had before her roof was drawn up under the hump"""
    top = 0.855 + 0.1 * (CUT_FRONT - x)
    return FRONT[0] + 0.5 * (top - 0.855), FRONT[1] + 0.003, FRONT[2] + 0.5 * (top - 0.855)


def deck(x, a):
    """a point of the deck: a = 90 degrees on her middle line, less toward her side"""
    zc, w, h = deck_section(x)
    e = 2.0 / SQUARE
    return np.array([x, w * max(math.cos(a), 0.0) ** e, zc + h * math.sin(a) ** e])


def deck_angle(x, y=None, z=None):
    zc, w, h = deck_section(x)
    if y is not None:
        return math.acos(min(y / w, 1.0) ** (SQUARE / 2.0))
    return math.asin(min((z - zc) / h, 1.0) ** (SQUARE / 2.0))


# her windscreen's corners, starboard: the middle post, the post beside it, the corner post; then the side windows' posts
A0, B0, C0 = deck(2.10, math.pi / 2), deck(2.04, deck_angle(2.04, y=0.36)), deck(1.80, deck_angle(1.80, y=0.645))
A1, B1, C1 = np.array([1.50, 0.0, 1.398]), np.array([1.53, 0.335, 1.29]), np.array([1.765, 0.545, 1.095])
D, E = 1.48, 1.17
AHEAD_OF_STEP = [D, 1.4, 1.3, E, 1.0, 0.8, 0.62, WINDOWS[0][0], 0.3, WINDOWS[0][1], STEP + 0.005]        # the near shape's columns,
BEHIND_STEP = [STEP - 0.005, WINDOWS[1][0], 0.0, -0.1, WINDOWS[1][1], HOLE[1], -0.45, -0.55, -0.65, -0.72, CUT_BACK - LAP]
ROWS = [2, 3, 4, 6, 4]                                     # and its rows between those of V


# ---------------------------------------------------------------------------------------------- the pieces, as they are laid
class Laid:
    """what is laid, in triangles of three corners each: place, facing, paint, part"""

    def __init__(self):
        self.P, self.N, self.q, self.part = [], [], [], []

    def tri(self, p, n, paint, part=0):
        self.P.append(np.asarray(p, float)); self.N.append(np.asarray(n, float)); self.q.append(paint); self.part.append(part)

    def quads(self, G, paint, part=0, flip=False, N=None):
        """a sheet of points G[i][j]; its facing by the right hand from i to j, or against it; round if N gives the facings"""
        G = np.asarray(G, float)
        for i in range(G.shape[0] - 1):
            for j in range(G.shape[1] - 1):
                for c in (((i, j), (i + 1, j), (i + 1, j + 1)), ((i, j), (i + 1, j + 1), (i, j + 1))):
                    p = np.array([G[k] for k in c]); n = np.cross(p[1] - p[0], p[2] - p[0]); size = np.linalg.norm(n)
                    if size < 1e-9:
                        continue
                    n = n / size
                    if N is not None:
                        m = np.array([N[k] for k in c]); flat = m.mean(0) @ n < 0
                    else:
                        m = np.repeat([-n if flip else n], 3, 0); flat = flip
                    self.tri(p[::-1] if flat else p, m[::-1] if flat else m, paint, part)

    def both(self, start):
        """the pieces laid since `start` once more on her port side"""
        for k in range(start, len(self.P)):
            self.tri((self.P[k] * [1, -1, 1])[::-1], (self.N[k] * [1, -1, 1])[::-1], self.q[k], self.part[k])


def coons(b, t, l, r):
    """a sheet between four edges of points: bottom and top run one way, left and right run up"""
    b, t, l, r = (np.asarray(e, float) for e in (b, t, l, r)); n, m = len(b), len(l)
    u, v = np.linspace(0, 1, n)[:, None, None], np.linspace(0, 1, m)[None, :, None]
    return ((1 - v) * b[:, None] + v * t[:, None] + (1 - u) * l[None] + u * r[None]
            - ((1 - u) * (1 - v) * b[0] + u * (1 - v) * b[-1] + (1 - u) * v * t[0] + u * v * t[-1]))


def line(p, q, n):
    return np.asarray(p) + (np.asarray(q) - np.asarray(p)) * np.linspace(0, 1, n)[:, None]


def bar(laid, path, out, wide, up, down, paint, part=0):
    """a frame along a path: a flat bar with its edges broken, `up` proud of the panes and `down` behind them"""
    path, out = np.asarray(path, float), np.asarray(out, float)
    if out.ndim == 1:
        out = np.repeat(out[None], len(path), 0)
    along = np.gradient(path, axis=0); along /= np.linalg.norm(along, axis=1)[:, None]
    out = out - (out * along).sum(1)[:, None] * along; out /= np.linalg.norm(out, axis=1)[:, None]
    side = np.cross(along, out); h, e = wide / 2, min(0.006, wide / 5)
    ring = [(-h, -down), (-h, up - e), (-h + e, up), (h - e, up), (h, up - e), (h, -down)]
    for (s0, o0), (s1, o1) in zip(ring, ring[1:] + ring[:1]):
        laid.quads(np.stack([path + side * s0 + out * o0, path + side * s1 + out * o1], 1), paint, part)
    for k, s in ((0, -1), (-1, 1)):                         # (its ends closed)
        p = np.array([path[k] + side[k] * a + out[k] * b for a, b in ring]); n = np.repeat([along[k] * s], 3, 0)
        for j in range(1, 5):
            t = p[[0, j, j + 1]]; laid.tri(t if np.cross(t[1] - t[0], t[2] - t[0]) @ n[0] > 0 else t[::-1], n, paint, part)


def tube(laid, path, radii, paint, part=0, around=10, cap=True):
    """a round limb through the points of a path"""
    path = np.asarray(path, float); along = np.gradient(path, axis=0); along /= np.linalg.norm(along, axis=1)[:, None]
    ref = np.array([0.0, 0.0, 1.0]) if abs(along[:, 2]).max() < 0.95 else np.array([1.0, 0.0, 0.0])
    a = np.cross(along, ref); a /= np.linalg.norm(a, axis=1)[:, None]; b = np.cross(along, a)
    t = np.linspace(0, 2 * math.pi, around + 1)
    N = a[:, None] * np.cos(t)[None, :, None] + b[:, None] * np.sin(t)[None, :, None]
    G = path[:, None] + N * np.asarray(radii, float)[:, None, None]
    laid.quads(G, paint, part, N=N)
    if cap:
        for k, s in ((0, -1), (-1, 1)):
            for j in range(around):
                p = np.array([path[k], G[k][j], G[k][j + 1]]); n = np.repeat([along[k] * s], 3, 0)
                laid.tri(p if np.cross(p[1] - p[0], p[2] - p[0]) @ n[0] > 0 else p[::-1], n, paint, part)


def slab(laid, lo, hi, paint, part=0):
    lo, hi = np.asarray(lo, float), np.asarray(hi, float)
    for ax in range(3):
        b, c = (ax + 1) % 3, (ax + 2) % 3
        for end, s in ((lo, -1), (hi, 1)):
            p = [np.zeros(3) for _ in range(4)]
            for k, (i, j) in enumerate(((0, 0), (1, 0), (1, 1), (0, 1))):
                p[k][ax] = end[ax]; p[k][b] = (lo, hi)[i][b]; p[k][c] = (lo, hi)[j][c]
            n = np.zeros(3); n[ax] = s
            for tri in ((0, 1, 2), (0, 2, 3)):
                q = np.array([p[i] for i in tri]); laid.tri(q if s > 0 else q[::-1], np.repeat([n], 3, 0), paint, part)


def ball(laid, at, r, paint, part=0, n=8):
    a, b = np.linspace(-math.pi / 2, math.pi / 2, n // 2 + 2), np.linspace(0, 2 * math.pi, n + 1)
    N = np.stack([np.cos(a)[:, None] * np.cos(b), np.cos(a)[:, None] * np.sin(b), np.repeat(np.sin(a)[:, None], n + 1, 1)], -1)
    laid.quads(np.asarray(at) + N * np.asarray(r), paint, part, N=N / np.linalg.norm(N, axis=-1)[..., None])


# -------------------------------------------------------------------------------------------------------- her skin and panes
def skin_and_panes(fine):
    """her starboard skin (sheets of points, facing out by the right hand from i to j), her panes, and her frames' paths"""
    k = 1 if fine else 0
    n = (7, 3)[1 - k]
    skin, panes, frames = [], [], []
    sill_ab = [deck(x, a) for x, a in zip(np.linspace(2.10, 2.04, n), np.linspace(math.pi / 2, deck_angle(2.04, y=0.36), n))]
    sill_bc = [deck(x, a) for x, a in zip(np.linspace(2.04, 1.80, n), np.linspace(deck_angle(2.04, y=0.36), deck_angle(1.80, y=0.645), n))]
    corner = deck_angle(CUT_FRONT + LAP, z=CUT_Z - LAP)
    rows = (6, 3)[1 - k]

    def deck_patch(sill, xs, angles, a_from, a_to):
        G = []
        for s, (x1, a1) in enumerate(zip(xs, angles)):
            a = a_from + (a_to - a_from) * s / (len(xs) - 1)
            G.append([deck(CUT_FRONT + LAP + (x1 - CUT_FRONT - LAP) * t, a + (a1 - a) * t) + [0, 0, PROUD * (1 - t)] for t in np.linspace(0, 1, rows)])
        return np.array(G)
    ab = deck_angle(CUT_FRONT + LAP, y=0.40)
    skin.append(deck_patch(sill_ab, np.linspace(2.10, 2.04, n), np.linspace(math.pi / 2, deck_angle(2.04, y=0.36), n), math.pi / 2, ab))
    skin.append(deck_patch(sill_bc, np.linspace(2.04, 1.80, n), np.linspace(deck_angle(2.04, y=0.36), deck_angle(1.80, y=0.645), n), ab, corner))
    # her side under the corner window: from the deck's edge back to the first post of the side windows
    left = skin[1][-1]
    vs = np.linspace(0, V[2], rows)
    right = np.array([aft(D, v) for v in vs])
    m = (7, 3)[1 - k]
    G = np.array([left + (right - left) * s for s in np.linspace(0, 1, m)])
    for i, x in enumerate(G[:, 0, 0]):                      # (its foot follows the skin it lies on)
        G[i, 0, 1] += ((np.interp(x, [D, CUT_FRONT + LAP], [right[0, 1], left[0, 1]]) + 0.004 * math.sin(math.pi * i / (m - 1))) - G[i, 0, 1])
    skin.append(G)
    # her panes, and the brow over them
    post = (6, 3)[1 - k]
    c_foot, d_foot, d_head = C0, aft(D, V[2]), aft(D, V[3])
    pane = lambda b, t, l, r: panes.append(coons(b, t, l, r))
    pane(sill_ab, line(A1, B1, n), line(A0, A1, post), line(B0, B1, post))
    pane(sill_bc, line(B1, C1, n), line(B0, B1, post), line(C0, C1, post))
    pane(line(c_foot, d_foot, n), line(C1, d_head, n), line(c_foot, C1, post), line(d_foot, d_head, post))
    es = np.linspace(D, E, n)
    pane([aft(x, V[2]) for x in es], [aft(x, V[3]) for x in es], line(d_foot, d_head, post), line(aft(E, V[2]), aft(E, V[3]), post))
    r = (6, 3)[1 - k]
    front = np.concatenate([line(C1, B1, r), line(B1, A1, r)[1:]])
    behind = np.array([aft(D, v) for v in np.concatenate([np.linspace(V[3], V[4], r), np.linspace(V[4], V[5], r)[1:]])])
    skin.append(np.stack([front + (behind - front) * s for s in np.linspace(0, 1, (4, 2)[1 - k])], 0))
    # her skin behind the windscreen: columns along her, rows up her; a pane or an opening where a window is
    xs = AHEAD_OF_STEP if fine else [D, E, 0.8, WINDOWS[0][0], WINDOWS[0][1], STEP + 0.005]
    xb = BEHIND_STEP if fine else [STEP - 0.005, WINDOWS[1][0], WINDOWS[1][1], HOLE[1], -0.5, -0.65, CUT_BACK - LAP]
    sub = ROWS if fine else [1, 1, 1, 2, 1]
    for run in (xs, xb):
        for x0, x1 in zip(run, run[1:]):
            for b in range(5):
                window = b == 2 and (x0 <= D and x1 >= E - 1e-9 or any(x0 <= w0 + 1e-9 and x1 >= w1 - 1e-9 for w0, w1 in WINDOWS))
                hole = b == 4 and x0 <= HOLE[0] + 0.02 and x1 >= HOLE[1] - 1e-9 and run is xb
                if window or hole:
                    continue
                skin.append(np.array([[aft(x, v) for v in np.linspace(V[b], V[b + 1], sub[b] + 1)] for x in (x0, x1)]))
    for w0, w1 in WINDOWS:
        ws = np.linspace(w0, w1, (4, 2)[1 - k])
        pane([aft(x, V[2]) for x in ws], [aft(x, V[3]) for x in ws], [aft(w0, v) for v in np.linspace(V[2], V[3], post)], [aft(w1, v) for v in np.linspace(V[2], V[3], post)])
    for b in range(3):                                      # (her side runs on under the step, and between the two windows)
        skin.append(np.array([[aft(x, v) for v in np.linspace(V[b], V[b + 1], sub[b] + 1)] for x in (STEP + 0.005, STEP - 0.005)]))
    # the step at the hump's end, dark inside it
    vv = np.concatenate([np.linspace(V[b], V[b + 1], sub[b] + 1)[(0 if b == 3 else 1):] for b in range(3, 5)])
    wall = np.array([[aft(x, v) for v in vv] for x in (STEP + 0.005, STEP - 0.005)])
    # her frames
    windscreen = [(line(A0, A1, post), 0.045), (line(B0, B1, post), 0.04), (line(C0, C1, post), 0.045), (line(d_foot, d_head, post), 0.04),
                  ([aft(E, v) for v in np.linspace(V[2], V[3], post)], 0.04),
                  (np.concatenate([sill_ab, sill_bc[1:], line(C0, d_foot, 4)[1:], [aft(x, V[2]) for x in es][1:], [aft(E - 0.018, V[2])]]), 0.035),
                  (np.concatenate([line(A1, B1, 4), line(B1, C1, 4)[1:], line(C1, d_head, 4)[1:], [aft(x, V[3]) for x in es][1:], [aft(E - 0.018, V[3])]]), 0.035)]
    frames += windscreen
    for w0, w1 in WINDOWS:
        ws = np.linspace(w0 + 0.014, w1 - 0.014, (4, 2)[1 - k])     # (the level ones close the corners)
        frames += [([aft(x, V[2]) for x in ws], 0.03), ([aft(x, V[3]) for x in ws], 0.03),
                   ([aft(w0, v) for v in np.linspace(V[2], V[3], post)], 0.03), ([aft(w1, v) for v in np.linspace(V[2], V[3], post)], 0.03)]
    return skin, panes, frames, wall


def outward(p):
    """which way is out, roughly, for a frame: away from a line along the middle of the cabin"""
    p = np.asarray(p, float)
    mid = np.stack([np.minimum(p[:, 0], 1.45) - 0.25 * (p[:, 0] > 1.45), 0 * p[:, 1], np.full(len(p), 0.85)], 1)
    n = p - mid; n[:, 0] = np.where(p[:, 0] > 1.45, n[:, 0], 0.0)
    return n / np.linalg.norm(n, axis=1)[:, None]


def rounded(tris, crease=38.0):
    """the facings of a skin given as triangles: round where its triangles meet gently, sharp where they do not"""
    P = np.array(tris); n = np.cross(P[:, 1] - P[:, 0], P[:, 2] - P[:, 0]); size = np.linalg.norm(n, axis=1); keep = size > 1e-9
    P, n, size = P[keep], n[keep], size[keep]; u = n / size[:, None]
    _, at = np.unique(np.round(P.reshape(-1, 3), 4), axis=0, return_inverse=True); at = at.ravel()
    order = np.argsort(at, kind="stable"); ends = np.flatnonzero(np.r_[np.diff(at[order]), 1]) + 1
    N = np.zeros((len(at), 3)); lim = math.cos(math.radians(crease)); a = 0
    for b in ends:
        own = order[a:b]; f = own // 3; near = (u[f] @ u[f].T) > lim
        N[own] = near @ n[f]; a = b
    return P, (N / np.linalg.norm(N, axis=1)[:, None]).reshape(-1, 3, 3)


def flat(sheets):
    out = []
    for G in sheets:
        for i in range(G.shape[0] - 1):
            for j in range(G.shape[1] - 1):
                out.append([G[i, j], G[i + 1, j], G[i + 1, j + 1]]); out.append([G[i, j], G[i + 1, j + 1], G[i, j + 1]])
    return np.array(out)


def lay_cabin(fine):
    laid = Laid(); skin, panes, frames, wall = skin_and_panes(fine)
    T = flat(skin)
    # (every triangle faces away from the middle of her)
    c, n = T.mean(1), np.cross(T[:, 1] - T[:, 0], T[:, 2] - T[:, 0])
    away = np.stack([np.where(c[:, 0] > 1.75, 0.3, 0.0), c[:, 1], np.maximum(c[:, 2] - 0.62, 0.0) + 1e-3], 1)
    back = (n * away).sum(1) < 0
    T[back] = T[back][:, ::-1]
    whole = np.concatenate([T, (T * [1, -1, 1])[:, ::-1]])
    P, N = rounded(whole)
    for p, m in zip(P, N):
        laid.tri(p, m, "upper")
    s = len(laid.P)
    for G in panes:
        t = flat([G]); c, n = t.mean(1), np.cross(t[:, 1] - t[:, 0], t[:, 2] - t[:, 0])
        o = outward(c); back = (n * o).sum(1) < 0
        t[back] = t[back][:, ::-1]
        q, m = rounded(t)
        for p, f in zip(q, m):
            laid.tri(p, f, "glass")
    for path, wide in frames:
        path = np.asarray(path, float)
        middle = np.abs(path[:, 1]).max() < 1e-6
        out = np.repeat([[0.62, 0.0, 0.78]], len(path), 0) if middle else outward(path)
        b = Laid(); bar(b, path, out, wide if fine else 1.2 * wide, 0.011, 0.012, "upper")
        for k in range(len(b.P)):
            laid.tri(b.P[k], b.N[k], "upper")
            if not middle:
                laid.tri((b.P[k] * [1, -1, 1])[::-1], (b.N[k] * [1, -1, 1])[::-1], "upper")
    e = len(laid.P)
    # the panes to port
    for k in range(s, e):
        if laid.q[k] == "glass":
            laid.tri((laid.P[k] * [1, -1, 1])[::-1], (laid.N[k] * [1, -1, 1])[::-1], "glass")
    # the step: dark, facing aft, with a rim round it
    s = len(laid.P)
    t = flat([wall]); n = np.cross(t[:, 1] - t[:, 0], t[:, 2] - t[:, 0]); t[n[:, 0] > 0] = t[n[:, 0] > 0][:, ::-1]
    for p in t:
        n = np.cross(p[1] - p[0], p[2] - p[0])
        if np.linalg.norm(n) > 1e-8:
            laid.tri(p, np.repeat([n / np.linalg.norm(n)], 3, 0), "inside")
    vv = np.linspace(V[3], V[5], 16 if fine else 6)
    rim = np.array([aft(STEP + 0.004, v) for v in vv]); o = rim - [0, 0, 0.9]; o[:, 0] = 0
    bar(laid, rim, o, 0.03, 0.009, 0.02, "upper")
    x0, x1, half = STEP - 0.01, HOLE[1], HOLE[2]
    side = np.array([[x, half, side_z(x, half)] for x in np.linspace(x0, x1, 5 if fine else 2)])
    bar(laid, side, [0, 0.25, 1.0], 0.035, 0.012, 0.03, "upper")
    end = np.array([[x1, y, side_z(x1, y)] for y in np.linspace(half, 0, 4 if fine else 2)])
    bar(laid, end, [-0.1, 0, 1.0], 0.035, 0.012, 0.03, "upper")
    laid.both(s)
    return laid, skin


# ------------------------------------------------------------------------------------------------------ behind the glass
def lay_inside(laid, fine):
    s = len(laid.P)
    # a floor, and the bulkhead behind the pilots with its doorway
    for x0, x1, z in ((2.0, 1.4, 0.44), (1.4, -0.6, 0.675)):
        laid.quads(np.array([[[x0, 0, z], [x0, 0.66, z]], [[x1, 0, z], [x1, 0.66, z]]]), "inside", flip=True)
    if fine:
        x = 0.56
        ys = np.array([0.24, 0.40, 0.55, 0.64])
        lo = np.array([[x, y, 0.675] for y in ys]); hi = np.array([[x, min(y, 0.70), side_z(x, y) - 0.02 if y < 0.62 else 1.25] for y in ys])
        G = np.stack([lo, hi], 1)
        laid.quads(G, "inside"); laid.quads(G + [0.006, 0, 0], "inside", flip=True)
        top = np.array([[[x, 0, 1.40], [x, 0, side_z(x, 0) - 0.02]], [[x, 0.24, 1.40], [x, 0.24, side_z(x, 0.24) - 0.02]]])
        laid.quads(top, "inside"); laid.quads(top + [0.006, 0, 0], "inside", flip=True)
        # the panel under the windscreen, its coaming, and its dials
        xp = 1.955
        tops = [(y, min(box_z(deck_section(xp), y) - 0.015, 0.865)) for y in (0.0, 0.2, 0.4, 0.55, 0.62)]
        G = np.array([[[xp, y, 0.44], [xp, y, z]] for y, z in tops])
        laid.quads(G, "inside", flip=True)
        G = np.array([[[xp - 0.05, y, z - 0.005], [xp + 0.02, y, z]] for y, z in tops])
        laid.quads(G, "gunmetal", flip=True); laid.quads(G - [0, 0, 0.012], "gunmetal")
        for y, z, r in ((0.09, 0.79, 0.034), (0.18, 0.79, 0.034), (0.27, 0.79, 0.040), (0.37, 0.785, 0.040), (0.46, 0.775, 0.034), (0.09, 0.70, 0.030),
                        (0.18, 0.70, 0.030), (0.28, 0.695, 0.034), (0.38, 0.69, 0.034), (0.47, 0.68, 0.030)):
            t = np.linspace(0, 2 * math.pi, 13)
            for rr, back, paint in ((r, 0.006, "steel"), (0.8 * r, 0.009, "gunmetal")):
                for a, b in zip(t, t[1:]):
                    p = np.array([[xp - back, y, z], [xp - back, y + rr * math.cos(b), z + rr * math.sin(b)], [xp - back, y + rr * math.cos(a), z + rr * math.sin(a)]])
                    n = np.cross(p[1] - p[0], p[2] - p[0])
                    laid.tri(p if n[0] < 0 else p[::-1], np.repeat([[-1.0, 0, 0]], 3, 0), paint)
        # his control wheel (the bows of a half wheel on a column)
        t = np.linspace(math.radians(-60), math.radians(240), 15)
        for c in (0.32,):
            wheel = np.stack([1.795 - 0.03 * np.sin(t), c + 0.135 * np.cos(t), 0.75 + 0.115 * np.sin(t)], 1)
            tube(laid, wheel, np.full(len(t), 0.011), "gunmetal", around=6)
            tube(laid, [[1.81, c - 0.125, 0.75], [1.82, c, 0.755], [1.81, c + 0.125, 0.75]], [0.010, 0.016, 0.010], "gunmetal", around=6)
            tube(laid, [[1.82, c, 0.755], [1.86, c, 0.62], [1.89, c, 0.44]], [0.018, 0.020, 0.022], "gunmetal", around=6)
            for s2 in (-1, 1):                               # (his arms to it, and his hands on it)
                limb(laid, [1.505, c + s2 * 0.185, 0.835], [1.55, c + s2 * 0.235, 0.67], [1.775, c + s2 * 0.13, 0.765])
    laid.both(s)


def limb(laid, shoulder, elbow, hand, part=0):
    shoulder, elbow, hand = (np.asarray(p, float) for p in (shoulder, elbow, hand))
    t = np.linspace(0, 1, 7)[:, None]
    bend = (1 - t) ** 2 * shoulder + 2 * t * (1 - t) * (2 * elbow - 0.5 * (shoulder + hand)) + t ** 2 * hand
    tube(laid, bend, [0.066, 0.062, 0.057, 0.054, 0.048, 0.043, 0.038], "suit", part, around=9)
    way = (hand - bend[-2]) / np.linalg.norm(hand - bend[-2])
    tube(laid, [hand - 0.03 * way, hand + 0.02 * way], [0.042, 0.040], "leather", part, around=9)
    ball(laid, hand + 0.035 * way, [0.040, 0.036, 0.034], "leather", part)


RAISED = (-0.08, 0.0, 0.07)                                 # her pilots, with their seats: back from the panes and up into the windows' light
GUNNER = (-0.055, 0.0, 0.60)                                # where he stands: the middle of his head along her, across her, how far above her pilot


def her_men(P, q, T, part, names):
    """the triangles of her two pilots, with their goggles' glasses, their masks and hoses and their seats' backs"""
    t = P[T]; his = [names.index(k) for k in ("leather", "skin", "suit", "goggles", "boot", "lens", "inside") if k in names]; y = np.abs(t[..., 1])
    return np.isin(q[T], his).all(1) & (part[T] == 0).all(1) & ((y > 0.02) & (y < 0.62) & (t[..., 0] > 1.39) & (t[..., 0] < 1.8) & (t[..., 2] > 0.4) & (t[..., 2] < 1.2)).all(1)


def lay_gunner(laid, mesh, names, gun, fine):
    """her dorsal gunner: her starboard pilot, turned to face aft and stood in the opening, and his arms to his gun"""
    P, N, q, T = mesh["P"], mesh["N"], mesh["q"], mesh["T"]
    t = P[T]; pick = her_men(P, q, T, mesh["part"], names) & ((t[..., 1] > 0) & (t[..., 0] > 1.446)).all(1)      # (not his seat)
    turn = np.array([-1.0, -1.0, 1.0]); mid = np.array([1.63, 0.32, 0.0])
    for tri in T[pick]:
        laid.tri((P[tri] - mid) * turn + GUNNER, N[tri] * turn, names[q[tri[0]]])
    x, _, up = GUNNER
    # his legs down to the floor
    for s in (-1, 1):
        tube(laid, [[x, s * 0.10, 1.09], [x - 0.02, s * 0.11, 0.90], [x + 0.01, s * 0.115, 0.76]], [0.095, 0.075, 0.062], "suit", around=9 if fine else 6, cap=False)
        tube(laid, [[x + 0.03, s * 0.115, 0.79], [x + 0.02, s * 0.115, 0.70], [x - 0.09, s * 0.125, 0.70]], [0.064, 0.060, 0.045], "leather", around=9 if fine else 6)
        if fine:
            limb(laid, [x + 0.045, s * 0.185, 0.765 + up], [x - 0.02, s * 0.255, 0.62 + up], [-0.255, s * 0.055, 1.475])
    # the breech his gun lacked, on her gun's own part, and the post it swings on
    if fine:
        d = np.array([-0.9662, 0.0, 0.2577]); a = np.array([-0.3, 0.0, 1.5])
        slab_along(laid, a - 0.06 * d, a + 0.30 * d, d, 0.034, 0.048, "gunmetal", gun)
        for s in (-1, 1):
            tube(laid, [a - 0.05 * d + [0, s * 0.02, 0.01], a - 0.07 * d + [0, s * 0.055, 0.01], a - 0.07 * d + [0, s * 0.06, -0.05]], [0.012, 0.013, 0.013], "gunmetal", gun, around=6)
        slab(laid, [-0.62, -0.075, 1.475], [-0.46, -0.036, 1.60], "gunmetal", gun)          # (its box of rounds)
        tube(laid, [[-0.345, 0.0, 1.30], [-0.345, 0.0, 1.475]], [0.022, 0.018], "steel", around=8)


def slab_along(laid, p, q, d, half, tall, paint, part):
    up = np.cross(d, [0.0, 1.0, 0.0]); up *= np.sign(up[2]); y = np.array([0.0, 1.0, 0.0])
    ring = [(-half, -tall), (half, -tall), (half, tall), (-half, tall)]
    A = np.array([p + y * a + up * b for a, b in ring]); B = np.array([q + y * a + up * b for a, b in ring]); mid = (p + q) / 2
    faces = [(A[i], A[(i + 1) % 4], B[(i + 1) % 4], B[i]) for i in range(4)] + [tuple(A), tuple(B)]
    for f in faces:
        f = np.array(f); n = np.cross(f[1] - f[0], f[2] - f[0]); n /= np.linalg.norm(n)
        turned = n @ (f.mean(0) - mid) < 0
        for t in ((0, 1, 2), (0, 2, 3)):
            laid.tri(f[list(t)][::-1] if turned else f[list(t)], np.repeat([-n if turned else n], 3, 0), paint, part)


# ------------------------------------------------------------------------------------------------------ her lines and rivets
def lay_lines(laid):
    """her panel lines and rivets on the new skin: round her at three stations, along her where the hump's sheets meet, at the lap"""
    e = 1e-3

    def on(x, v):
        p = aft(x, v); a = aft(x + e, v) - aft(x - e, v); b = aft(x, min(v + e, 1.0)) - aft(x, max(v - e, 0.0))
        n = np.cross(b, a); n = n / np.linalg.norm(n); n = -n if n[1] * p[1] + n[2] * max(p[2] - 0.62, 0.05) < 0 else n
        return p, n

    def strip(way, paint="seam", wide=0.0035):
        pn = [on(x, v) for x, v in way]; p = np.array([a for a, _ in pn]); n = np.array([b for _, b in pn])
        along = np.gradient(p, axis=0); s = np.cross(n, along); s /= np.linalg.norm(s, axis=1)[:, None]
        laid.quads(np.stack([p + s * wide + n * 0.0018, p - s * wide + n * 0.0018], 1), paint, N=np.stack([n, n], 1))

    def rivets(way, off=0.018, each=0.055):
        pn = [on(x, v) for x, v in way]; p = np.array([a for a, _ in pn]); n = np.array([b for _, b in pn])
        far = np.r_[0, np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))]
        for d in np.arange(each / 2, far[-1], each):
            c = np.array([np.interp(d, far, p[:, k]) for k in range(3)]); m = np.array([np.interp(d, far, n[:, k]) for k in range(3)]); m /= np.linalg.norm(m)
            along = np.array([np.interp(d + 0.01, far, p[:, k]) - np.interp(d - 0.01, far, p[:, k]) for k in range(3)]); along /= np.linalg.norm(along)
            s = np.cross(m, along)
            for side in (-1, 1):
                o = c + side * off * s + 0.0022 * m
                h = [o + 0.006 * (math.cos(t) * along + math.sin(t) * s) for t in np.arange(6) * math.pi / 3]
                for t in ((1, 3, 5), (1, 2, 3), (3, 4, 5), (5, 0, 1)):
                    q = np.array([h[i] for i in t]); f = np.cross(q[1] - q[0], q[2] - q[0]) @ m > 0
                    laid.tri(q if f else q[::-1], np.repeat([m], 3, 0), "rivet")
    s = len(laid.P)
    # (on the sheets' own edges, so that a line never dips under a sheet)
    rows = np.concatenate([np.linspace(V[b], V[b + 1], ROWS[b] + 1)[(b > 0):] for b in range(5)])
    for x in (1.0, 0.62, -0.55):
        way = [(x, v) for v in rows]
        strip(way); rivets(way)
    along_her = [[(x, V[4]) for x in AHEAD_OF_STEP], [(x, rows[1]) for x in AHEAD_OF_STEP + BEHIND_STEP[:-1]], [(x, rows[3]) for x in AHEAD_OF_STEP[3:] + BEHIND_STEP[:-1]]]
    for way in along_her:
        strip(way); rivets(way)
    laid.both(s)


# ---------------------------------------------------------------------------------------------------- out with the old, in with the new
def cut(poly, ax, at, keep_above):
    """a polygon of corners (place first, then whatever else they carry) on one side of a plane"""
    out = []; d = (poly[:, ax] - at) * (1 if keep_above else -1)
    for i in range(len(poly)):
        j = (i + 1) % len(poly)
        if d[i] >= 0:
            out.append(poly[i])
        if (d[i] > 0) != (d[j] > 0) and d[i] != d[j]:
            t = d[i] / (d[i] - d[j]); out.append(poly[i] + (poly[j] - poly[i]) * t)
    return np.array(out) if len(out) >= 3 else np.zeros((0, poly.shape[1]))


def onto(p, tris):
    """the nearest place to each point on a sheet of triangles, and which way that triangle faces"""
    a, b, c = tris[:, 0], tris[:, 1], tris[:, 2]; n = np.cross(b - a, c - a); n /= np.linalg.norm(n, axis=1)[:, None]
    out, way = np.zeros_like(p), np.zeros_like(p)
    for i, q in enumerate(p):
        flat = q - ((q - a) * n).sum(1)[:, None] * n; best = np.full(len(a), 9.0); at = np.zeros_like(a)
        inside = np.ones(len(a), bool)
        for u, v in ((a, b), (b, c), (c, a)):
            e = v - u; inside &= (np.cross(e, flat - u) * n).sum(1) >= 0
            t = np.clip(((q - u) * e).sum(1) / (e * e).sum(1), 0, 1)[:, None]; k = u + t * e; d = np.linalg.norm(q - k, axis=1); m = d < best
            best[m] = d[m]; at[m] = k[m]
        at[inside] = flat[inside]; best[inside] = np.abs(((q - a) * n).sum(1))[inside]
        j = best.argmin(); out[i], way[i] = at[j], n[j]
    return out, way


def mend(shape, names, gun, fine, say):
    P = np.array(shape["points"], float).reshape(-1, 3); N = np.array(shape["facings"], float).reshape(-1, 3); q = np.array(shape["paints"]); T = np.array(shape["triangles"]).reshape(-1, 3)
    more = {k: np.array(shape[k], float) for k in ("blend", "soot", "wear")}; part = np.array(shape["part"])
    paint = lambda *k: [names.index(n) for n in k if n in names]
    ours = paint("upper", "upper2", "under", "glass", "seam", "seam_under", "line", "rivet", "rivet_under", "soot")
    t = P[T]; own = np.isin(q[T], ours).all(1) & (part[T] == 0).all(1) & (np.abs(t[..., 1]).max(1) < 0.80)
    inbox = (t[..., 0].min(1) < CUT_FRONT) & (t[..., 0].max(1) > CUT_BACK) & (t[..., 2].max(1) > CUT_Z)
    # the pieces they hang together in: her gunner's fairing and what lies on it stay
    _, w = np.unique(np.round(P, 4), axis=0, return_inverse=True); w = w.ravel()[T]
    g = coo_matrix((np.ones(2 * len(w)), (np.r_[w[:, 0], w[:, 1]], np.r_[w[:, 1], w[:, 2]])), shape=(w.max() + 1,) * 2); lab = connected_components(g, directed=False)[1][w[:, 0]]
    lo = np.full(lab.max() + 1, 9.0); hi = -lo; np.minimum.at(lo, lab, t[..., 0].min(1)); np.maximum.at(hi, lab, t[..., 0].max(1))
    up = np.zeros(lab.max() + 1); np.maximum.at(up, lab, t[..., 2].max(1)); wide = np.zeros(lab.max() + 1); np.maximum.at(wide, lab, np.abs(t[..., 1]).max(1))
    fairing = (hi < -0.35) & (lo > -1.9) & (up > 1.35) & (wide < 0.38)
    if fairing.any():
        fp = P[T[fairing[lab] & np.isin(q[T[:, 0]], paint("upper"))]].reshape(-1, 3)
        say(f"    the gunner's fairing stays: x {fp[:, 0].min():.2f} to {fp[:, 0].max():.2f}, {int((fairing[lab]).sum())} triangles")
    # her old hump's inside card, which hung in the pilots' view
    card = np.isin(q[T], paint("inside")).all(1) & (t[..., 2].min(1) > 1.0) & (part[T] == 0).all(1) & (t[..., 0].max(1) > -0.7) & (np.abs(t[..., 1]).max(1) > 0.2) & (t[..., 0].min(1) < 1.95)
    men = np.isin(q[T], paint("inside")).all(1) & (t[..., 2].min(1) > 0.66) & (t[..., 0].min(1) > 1.6) & (t[..., 0].max(1) < 1.8)
    card &= ~men
    go = own & inbox & ~fairing[lab]
    whole = go & (t[..., 0].max(1) <= CUT_FRONT) & (t[..., 0].min(1) >= CUT_BACK) & (t[..., 2].min(1) >= CUT_Z)
    small = go & np.isin(q[T[:, 0]], paint("rivet", "rivet_under")); c = t.mean(1)
    whole |= small & (c[:, 2] > CUT_Z - 0.012) & (c[:, 0] < CUT_FRONT) & (c[:, 0] > CUT_BACK)
    # (the hump's own underside hung down inside her to z 0.13: all of it goes)
    hump = (lo[lab] > -0.65) & (hi[lab] < 2.2) & own & (wide[lab] > 0.6) & (up[lab] > 1.4)
    frames = (lo[lab] > 1.1) & (hi[lab] < 2.2) & own & (t[..., 2].min(1) > 0.4)
    whole |= hump | frames
    across = go & ~whole & ~small
    stay = ~(whole | across | card)
    say(f"    {int(whole.sum())} triangles taken out whole, {int(card.sum())} of a card behind the old panes, {int(across.sum())} cut at the edge")
    old_upper = np.isin(q, paint("upper")) & (part == 0) & (P[:, 0] > -1.0) & (P[:, 0] < 2.5) & (np.abs(P[:, 1]) < 0.8) & (P[:, 2] > 0.4)
    tree = cKDTree(P[old_upper]); worn = {k: v[old_upper] for k, v in more.items()}
    # the corners of the triangles that stay, by number; those of the cut ones and the new ones by value
    data = np.concatenate([P, N] + [more[k][:, None] for k in ("blend", "soot", "wear")], 1)
    fresh, fpaint, fpart = [], [], []
    for k in np.flatnonzero(across):
        tri = data[T[k]]; pieces = []
        ahead = cut(tri, 0, CUT_FRONT, True); rest = cut(tri, 0, CUT_FRONT, False)
        behind = cut(rest, 0, CUT_BACK, False) if len(rest) else rest; middle = cut(rest, 0, CUT_BACK, True) if len(rest) else rest
        below = cut(middle, 2, CUT_Z, False) if len(middle) else middle
        for poly in (ahead, behind, below):
            for j in range(1, len(poly) - 1):
                f = poly[[0, j, j + 1]]
                if np.linalg.norm(np.cross(f[1, :3] - f[0, :3], f[2, :3] - f[0, :3])) > 1e-7:
                    fresh.append(f); fpaint.append(q[T[k][0]]); fpart.append(part[T[k][0]])
    kept_cut = len(fresh)
    laid, _ = lay_cabin(fine)
    lay_inside(laid, fine)
    lay_gunner(laid, dict(P=P, N=N, q=q, T=T, part=part), names, gun, fine)
    if fine:
        lay_lines(laid)
    LP, LN = np.array(laid.P), np.array(laid.N)
    # the lap wears the facings of the skin it lies on
    lp, ln = LP.reshape(-1, 3), LN.reshape(-1, 3)
    skin = np.repeat(np.array(laid.q) == "upper", 3)
    edge = skin & ((lp[:, 2] < CUT_Z - LAP + 1e-3) | (lp[:, 0] > CUT_FRONT + LAP - 1e-3) | (lp[:, 0] < CUT_BACK - LAP + 1e-3))
    near = cKDTree(P[old_upper]); d, i = near.query(lp[edge], k=8); on = N[old_upper][i]
    fit = np.where((on * ln[edge][:, None]).sum(2) > 0.5, 1.0 / (d + 0.01) ** 2, 0.0); m = (on * fit[..., None]).sum(1); size = np.linalg.norm(m, axis=1)
    ln[edge] = np.where(size[:, None] > 0, m / np.maximum(size, 1e-9)[:, None], ln[edge])
    # (and lies on it: the old skin is flat between its points, a few millimetres under the round one)
    body = own & (hi[lab] > 4.0) & (lo[lab] < -8.0) & np.isin(q[T[:, 0]], paint("upper", "upper2", "under", "nose"))
    fits = body & (t[..., 0].max(1) > CUT_BACK - 0.3) & (t[..., 0].min(1) < CUT_FRONT + 0.3) & (np.linalg.norm(np.cross(t[:, 1] - t[:, 0], t[:, 2] - t[:, 0]), axis=1) > 1e-8)
    spots, inv = np.unique(np.round(lp[edge], 5), axis=0, return_inverse=True); to, way = onto(spots, t[fits]); moved = np.linalg.norm(to - spots, axis=1)
    side = np.sign((way * spots * [0, 1, 1]).sum(1))[:, None]
    lp[edge] = (to + side * way * PROUD)[inv.ravel()]
    say(f"    the lap laid on the old skin: moved {1000 * moved.mean():.1f} mm on average, {1000 * moved.max():.1f} at most")
    _, i = tree.query(lp); w3 = np.stack([worn[k][i] * skin for k in ("blend", "soot", "wear")], 1)
    fresh = np.concatenate([np.array(fresh).reshape(-1, 9), np.concatenate([lp, ln, w3], 1)])
    fpaint = np.repeat(np.r_[np.array(fpaint, int), [names.index(k) for k in laid.q]], 3); fpart = np.repeat(np.r_[np.array(fpart, int), laid.part], 3)
    # one point where corners are alike
    key = np.concatenate([np.round(fresh[:, :3], 3), np.round(fresh[:, 3:6], 2), np.round(fresh[:, 6:]), fpaint[:, None], fpart[:, None]], 1)
    u, back = np.unique(key, axis=0, return_inverse=True); back = back.ravel()
    F = back.reshape(-1, 3); ok = (F[:, 0] != F[:, 1]) & (F[:, 1] != F[:, 2]) & (F[:, 0] != F[:, 2]); F = F[ok]
    lifted = np.unique(T[her_men(P, q, T, part, names)]); P = P.copy(); P[lifted] += RAISED
    used = np.unique(T[stay]); at = np.full(len(P), -1); at[used] = np.arange(len(used))
    size = np.linalg.norm(u[:, 3:6], axis=1)[:, None]
    P2 = np.concatenate([P[used], u[:, :3]]); N2 = np.concatenate([N[used], np.round(u[:, 3:6] / size, 2)])
    T2 = np.concatenate([at[T[stay]], F + len(used)])
    out = dict(shape)
    num = lambda a: [int(v) if float(v).is_integer() else float(v) for v in a]
    out["points"] = num(np.round(P2, 3).ravel()); out["facings"] = num(N2.ravel()); out["triangles"] = [int(v) for v in T2.ravel()]
    out["paints"] = [int(v) for v in np.r_[q[used], u[:, 9]]]; out["part"] = [int(v) for v in np.r_[part[used], u[:, 10]]]
    for j, k in enumerate(("blend", "soot", "wear")):
        out[k] = [int(v) for v in np.r_[more[k][used], u[:, 6 + j]]]
    shade = np.array(shape["shade"], float); out["shade"] = num(np.r_[shade[used], np.ones(len(u))])
    say(f"    {len(T)} triangles before, {len(T2)} now ({kept_cut} of them cut old ones, {len(F) - kept_cut} new)")
    return out


def main(args):
    check = "--check" in args; path = [a for a in args if not a.startswith("--")][0]
    with open(path, encoding="utf-8") as f:
        text = f.read()
    m = json.loads(text); has = SAID.strip() in m["about"]
    if check:
        print("SM79: the new cabin is", "in" if has else "NOT in", "this file"); return 0 if has else 1
    if has:
        print("SM79: this file has the new cabin already; nothing done"); return 1
    names = m["paint_names"]; gun = [p["name"] for p in m["parts"]].index("flexgun.2")
    for shape in ("near", "far"):
        print("  " + shape); m[shape] = mend(m[shape], names, gun, shape == "near", print)
    m["about"] += SAID
    with open(path, "w", encoding="utf-8") as f:
        f.write(json.dumps(m, separators=(",", ":"), ensure_ascii=False) + ("\n" if text.endswith("\n") else ""))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
