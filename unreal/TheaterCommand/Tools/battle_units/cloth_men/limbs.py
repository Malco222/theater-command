"""A dressed man's uniform where a shell takes an arm or a leg off him: sleeves and trouser legs that tear at the joints his
file's gore twin (gore.py) parts at, so a man who is hit keeps the clothes he wore.

python3 limbs.py NAME [folder] reads Cloth/soldier_<NAME>.json, its pictures and soldier_<NAME>_gore.json, and writes
Cloth/soldier_<NAME>_gore.json: only what is not the dressed man's own (ABOUT says how the two go together; `joined` puts
them together as the game does).
"""

import itertools
import json
import math
import sys

import numpy as np
from PIL import Image
from scipy.ndimage import maximum_filter
from scipy.sparse import coo_matrix
from scipy.sparse.csgraph import connected_components

from export import BASE, PLACES, short
from man import PROJECT

ABOUT = (
    "Made by Tools/battle_units/cloth_men/limbs.py (23 December 2026): what soldier_{a}.json here needs to part at the joints of "
    "../soldier_{a}_gore.json. It goes on the dressed man's own kits, points and triangles. kits: more pieces, numbered on after his own; "
    "limbs: for each limb the piece worn while it is whole and the piece worn once a bone is off. In a level, points and triangles_own are "
    "his own counts; ride: his points that go with other bones than in his file; again: for each piece, those of his own triangles it is made "
    "of (they are drawn no other way); the rest are new points (kit: the piece) and triangles, torn and blood-soaked, with the wounds."
)
LIMBS = dict(
    arm_l=('upperarm_l', 'lowerarm_l'),
    arm_r=('upperarm_r', 'lowerarm_r'),
    leg_l=('thigh_l', 'calf_l'),
    leg_r=('thigh_r', 'calf_r'),
)
NEXT = dict(upperarm='lowerarm', lowerarm='hand', thigh='calf', calf='foot')
# How far past the joint the cloth tears (m; clear of the chest, of the other leg), and how much of a point's weight the limb
# has to hold for it to go with it (the jacket's side under an arm is half the arm's, and stays); the flesh's and the bone's
# radius.
PAST = dict(upperarm=0.05, lowerarm=0.0, thigh=0.25, calf=0.0)
LEAST = dict(upperarm=0.6, lowerarm=0.3, thigh=0.3, calf=0.3)
FLESH = dict(upperarm=0.050, lowerarm=0.042, thigh=0.078, calf=0.056)
BONE = dict(upperarm=0.0125, lowerarm=0.0105, thigh=0.0155, calf=0.0145)
PAINTS = {90: ('torn flesh', '6A1A16'), 91: ('broken bone', 'B7AC90'), 92: ('blood in cloth', '2B1210')}
WOUND, SPLINTER, BLOOD = PAINTS
ALWAYS = 255  # (export.py's kit of what every man wears)
# By size: points round a wound, the depth of the tear's teeth, how far blood has soaked (m).
ROUND = dict(A=20, B=12, C=8, D=6)
TEETH = dict(A=1.0, B=1.0, C=0.6, D=0.0)
SOAK = 0.13
SOAKED = np.array([0.52, 0.17, 0.15])
SUNK = 0.022
SEAT = 0.80  # the height under a coat where the trousers' cloth is closed once a leg is gone (m)
NONE = 5e-4  # (a share of a bone that flies metres off is seen, however small)
WIDE = dict(at=3, facing=3, uv=2, triangles=3, tint=3, mul=4)


def arrays(q):
    return {k: np.array(v).reshape(-1, WIDE[k]) if k in WIDE else np.array(v) for k, v in q.items() if k not in ('head', 'faces')}


def weights(q, bones):
    W = np.zeros((len(q['part']), bones))
    i = np.arange(len(W))
    W[i, q['part2']] += q['w2']
    W[i, q['part']] += 1 - q['w2']
    return W


def two(W):
    """part, part2 and w2 of a table of weights, as export.py writes them"""
    o = np.argsort(-W, 1, kind='stable')[:, :2]
    i = np.arange(len(W))
    w = W[i, o[:, 1]] / (W[i, o[:, 0]] + W[i, o[:, 1]])
    both = w > 1e-3
    return o[:, 0], np.where(both, o[:, 1], o[:, 0]), np.where(both, w, 0.0)


def held(W, keep, else_bone):
    """the weights with only the bones of `keep` left: a point that had none of them goes with else_bone"""
    K = np.where(keep, W, 0.0)
    total = K.sum(1, keepdims=True)
    none = total[:, 0] < 1e-6
    K = K / np.where(none[:, None], 1, total)
    K[none, else_bone] = 1
    return K


def places(P):
    """the points that lie at one place (a seam's two sides) under one number"""
    return np.unique(np.round(P, 5), axis=0, return_inverse=True)[1].ravel()


def pieces(P, T):
    """which sewn piece each point is of: triangles that share a place"""
    same = places(P)
    n = same.max() + 1
    a, b = same[T].ravel(), same[T[:, [1, 2, 0]]].ravel()
    return connected_components(coo_matrix((np.ones(len(a)), (a, b)), (n, n)), False)[1][same]


def plain_spot(folder, stem, size):
    """a place on a size's pictures with no seam, weave or dirt, a little shiny: the wounds' paint is their own"""
    M, N = (np.asarray(Image.open(f'{folder}/{stem}_{m}.png').convert('RGBA'), np.float32) / 255 for m in 'MN')
    off = 4 * abs(M[..., 0] - 0.5) + 2 * M[..., 1] + 1.5 * M[..., 2] + 1.5 * abs(M[..., 3] - 0.42)
    off += 6 * (abs(N[..., 0] - 0.5) + abs(N[..., 1] - 0.5)) + 2 * N[..., 2] + (1 - N[..., 3])
    worst = maximum_filter(off, dict(A=25, B=13, C=7)[size])
    y, x = np.unravel_index(worst.argmin(), worst.shape)
    return np.array([(x + 0.5) / M.shape[1], (y + 0.5) / M.shape[0]])


class Cut:
    """One joint: where the cloth tears, and what of him is on which side."""

    def __init__(s, row, man, seed):
        s.bone, s.kind = row['bone'], row['bone'].split('_')[0]
        s.at, s.parent = man['names'].index(s.bone), man['names'].index(row['parent'])
        s.leg = s.kind in ('thigh', 'calf')
        s.limb = np.isin(man['names'], row['limb'])
        head = dict(zip(man['names'], man['heads']))
        side = s.bone[-2:]
        along = head[NEXT[s.kind] + side] - head[s.bone]
        along /= np.linalg.norm(along)
        s.along = along
        if s.kind in ('lowerarm', 'calf'):
            before = head[s.bone] - man['heads'][s.parent]
            along = along + before / np.linalg.norm(before)
            along /= np.linalg.norm(along)
        s.n, s.o = along, head[s.bone] + along * PAST[s.kind]
        s.e1 = np.cross(s.n, [0.0, 1.0, 0.0] if s.leg else [1.0, 0.0, 0.0])
        s.e1 /= np.linalg.norm(s.e1)
        s.e2 = np.cross(s.n, s.e1)
        s.rng = np.random.default_rng(seed)
        s.phase = s.rng.uniform(0, 2 * math.pi, (3, 2))

    def high(s, P):
        return (P - s.o) @ s.n

    def angle(s, P):
        return np.arctan2((P - s.o) @ s.e2, (P - s.o) @ s.e1)

    def teeth(s, P, by):
        """how far down the limb the tear runs at a point's side of it"""
        a = s.angle(P)
        return by * sum(d * np.sin(k * a + f) for k, d, f in zip((2, 5, 11), (0.007, 0.007, 0.008), s.phase[:, 0]))

    def soak(s, P):
        """how much blood is in the cloth: 1 at the tear, 0 a hand from it, in runs of their own lengths"""
        a = s.angle(P)
        reach = SOAK * (0.62 + 0.22 * np.sin(3 * a + s.phase[0, 1]) + 0.16 * np.sin(8 * a + s.phase[1, 1]))
        k = np.clip(1 - abs(s.high(P)) / reach, 0, 1)
        return k * k * (3 - 2 * k)


def outline(P, T, o, n, e1, e2, count):
    """the outline of cloth where the plane through o across n cuts it: its middle, and its radius at `count` turns"""
    h = ((P - o) @ n)[T]
    flat = np.stack([(P - o) @ e1, (P - o) @ e2], 1)[T]
    over, ends = [], []
    for i, j in ((0, 1), (1, 2), (2, 0)):
        across = (h[:, i] > 0) != (h[:, j] > 0)
        f = np.where(across, h[:, i] / np.where(across, h[:, i] - h[:, j], 1), 0)[:, None]
        over.append(across)
        ends.append(flat[:, i] + f * (flat[:, j] - flat[:, i]))
    over, ends = np.stack(over, 1), np.stack(ends, 1)
    t = np.nonzero(over.sum(1) == 2)[0]
    a, b = ends[t, over[t].argmax(1)], ends[t, 2 - over[t][:, ::-1].argmax(1)]
    long = np.linalg.norm(b - a, axis=1)
    mid = ((a + b) / 2 * long[:, None]).sum(0) / long.sum()
    turn = 2 * math.pi * np.arange(count) / count
    r = np.full(count, np.nan)
    u, v = a - mid, b - a
    for k, (c, d) in enumerate(zip(np.cos(turn), np.sin(turn))):
        det = v[:, 0] * d - v[:, 1] * c
        ok = abs(det) > 1e-9
        f = np.where(ok, (u[:, 1] * c - u[:, 0] * d) / np.where(ok, det, 1), -1)
        far = (u[:, 0] + f * v[:, 0]) * c + (u[:, 1] + f * v[:, 1]) * d
        far = far[ok & (f >= 0) & (f <= 1) & (far > 0)]
        if len(far):
            r[k] = far.max()
    known = ~np.isnan(r)
    r = np.interp(turn, turn[known], r[known], period=2 * math.pi)
    return o + e1 * mid[0] + e2 * mid[1], np.minimum(r, 1.3 * np.median(r)), turn


class New:
    """New points and triangles as they come."""

    def __init__(s, picture):
        s.keys = [k for k in BASE if k != 'triangles' and (k != 'uv' or picture)] + ['tint'] + ([] if picture else ['mul'])
        s.o = {k: [] for k in s.keys}
        s.t, s.count = [], 0

    def points(s, **k):
        n = len(k['at'])
        for q in s.keys:
            v = np.asarray(k[q])
            s.o[q].append(np.broadcast_to(v, (n, WIDE[q])) if q in WIDE else np.broadcast_to(v, (n,)))
        s.count += n
        return np.arange(s.count - n, s.count)

    def all(s):
        o = {k: np.concatenate(v) for k, v in s.o.items()}
        o['triangles'] = np.concatenate(s.t)
        return o


class Torn:
    def __init__(s, name, folder):
        s.name, s.folder = name, folder
        s.d = json.load(open(f'{folder}/soldier_{name}.json'))
        men = f'{PROJECT}/Content/Models/Soldiers/soldier_{name}'
        bones = json.load(open(men + '.json'))['bones']
        s.man = dict(names=[b['name'] for b in bones], heads=np.array([b['head'] for b in bones]))
        rows = {c['bone']: c for c in json.load(open(men + '_gore.json'))['gore']['cuts']}
        s.cuts = {b: Cut(rows[b], s.man, 1223 + i) for i, b in enumerate(b for limb in LIMBS.values() for b in limb)}
        s.kits = [k for limb, off in LIMBS.items() for k in (limb, *(f'{b} off' for b in off))]

    def riders(s, q, W, piece):
        """what goes with his body whether the limb is off or not: straps, shoulder boards, kit. Changes W; true for the
        points it changed."""
        P, T = q['at'], q['triangles']
        was = W.copy()
        for c in s.cuts.values():
            share, high = W[:, c.limb].sum(1), c.high(P)
            for k in np.unique(piece[share > NONE]):
                of = piece == k
                if (q['kit'][of] != ALWAYS).all():
                    loose = share[of].mean() < 0.9
                else:
                    loose = not c.leg and share[of].mean() < 0.5 and not s.sleeve(c, share[of], high[of], P[of])
                if loose:
                    W[of] = held(W[of], ~c.limb, c.parent)
        # (no triangle of two limbs: where one is, at the middle of his chest or of a coat's skirt, the lesser lets go)
        limbs = [s.cuts[off[0]] for off in LIMBS.values()]
        same = places(P)
        for a, b in itertools.combinations(limbs, 2):
            most = [W[:, c.limb].sum(1)[T].max(1) for c in (a, b)]
            both = (most[0] > NONE) & (most[1] > NONE)
            for c, less in ((a, most[0] <= most[1]), (b, most[1] < most[0])):
                loose = np.isin(same, same[T[both & less]])
                W[loose] = held(W[loose], ~c.limb, c.parent)
        return abs(W - was).max(1) > NONE

    @staticmethod
    def sleeve(c, share, high, P):
        """whether a piece is a sleeve or a trouser leg that this cut tears (a coat's skirt over a thigh is not)"""
        if c.leg and P[:, 2].max() > 1.15:
            return False
        return bool(((share > 0.6) & (high > 0.03)).any() and ((share < 0.3) | (high < -0.01)).any())

    def tear(s, c, q, W, piece, size, new, kit, spot):
        """the cloth and the wounds with one bone off, as new points: gives back which of his triangles they stand for"""
        P, T = q['at'], q['triangles']
        share, high = W[:, c.limb].sum(1), c.high(P)
        torn = np.zeros(len(P), bool)
        side = np.full(len(P), -1.0)
        for k in np.unique(piece[share > NONE]):
            of = piece == k
            if (q['kit'][of] != ALWAYS).all():
                continue
            if s.sleeve(c, share[of], high[of], P[of]):
                torn |= of
                edge = high[of] - c.teeth(P[of], TEETH[size])
                edge = np.minimum(edge, (share[of] - LEAST[c.kind]) * 0.2)
                side[of] = np.where(edge == 0, 1e-6, edge)
            elif share[of].mean() > 0.5 and not (c.leg and P[of, 2].max() > 1.15):
                side[of] = 1.0
        there = side > 0
        kept = [held(W, ~c.limb, c.parent), held(W, c.limb, c.at)]
        now = np.where(there[:, None], kept[1], kept[0])
        moved = (abs(now - W).max(1) > NONE) & (q['kit'] == ALWAYS)
        soak = np.where(torn & (share > NONE), c.soak(P), 0)
        mine = moved[T].any(1) | (there[T].any(1) != there[T].all(1)) | (soak[T] > 0.03).any(1)
        edges, at, own = s.cloth(c, q, W, T[mine], side, new, kit, torn, size)
        for out in (1, -1):
            disc = s.wound(c, q, T[torn[T[:, 0]] & (share[T] > NONE).any(1)], out, kept, torn & (share > 0.3), size, new, kit, spot)
            if c.kind == 'upperarm':
                s.collar(c, edges[out < 0], at, own, out, *disc, new, kit, spot)
        if c.kind == 'thigh':
            s.seat(c, q, T[np.isin(piece[T[:, 0]], piece[P[:, 2] > 1.15])], size, new, kit, spot)
        return mine

    def cloth(s, c, q, W, T, side, new, kit, torn, size):
        """triangles T, those across the tear cut in two along it; and their inside, dark with blood, where it can be seen. Gives
        back the edges of the tear (his body's, the limb's), as pairs of the points it also gives back, and their weights"""
        a, b, f, known, faces = [], [], [], {}, []

        def point(i, j, there):
            """his point i (j the same), or where the tear crosses the edge from i to j; `there`: on the limb"""
            key = (i, j, there)
            if key not in known:
                known[key] = len(a)
                a.append(i)
                b.append(j)
                f.append(0.0 if i == j else side[i] / (side[i] - side[j]))
            return known[key]

        edges = ([], [])
        for t in T:
            for there in (False, True):
                ring = []
                for i, j in zip(t, np.roll(t, -1)):
                    if (side[i] > 0) == there:
                        ring.append(point(i, i, there))
                    if (side[i] > 0) != (side[j] > 0):
                        ring.append(point(min(i, j), max(i, j), there))
                for k in range(1, len(ring) - 1):
                    faces.append((ring[0], ring[k], ring[k + 1]))
                on = [p for p in ring if a[p] != b[p]]
                if len(on) == 2:
                    edges[there].append(on)
        a, b, f, faces = np.array(a), np.array(b), np.array(f)[:, None], np.array(faces)
        there = np.array([k[2] for k in known])
        mix = lambda v: v[a] + (v[b] - v[a]) * f
        at, facing = mix(q['at']), mix(q['facing'])
        facing /= np.linalg.norm(facing, axis=1, keepdims=True) + 1e-9
        own = mix(W)
        own = np.where(there[:, None], held(own, c.limb, c.at), held(own, ~c.limb, c.parent))
        part, part2, w2 = two(own)
        tint = mix(q['tint']) if 'tint' in q else np.ones((len(a), 3))
        wet = np.where(torn[a], c.soak(at), 0)[:, None]
        tint = tint * (1 + (SOAKED - 1) * wet)
        rest = {k: mix(q[k]) for k in ('uv', 'mul') if k in q}
        same = dict(at=at, part=part, part2=part2, w2=w2, kit=kit, **rest)
        new.t.append(new.points(facing=facing, paint=q['paint'][a], kind=q['kind'][a], tint=tint, **same)[faces])
        if size in 'AB':
            near = torn[a] & (abs(c.high(at)) < 0.05)
            inside = new.points(facing=-facing, paint=BLOOD, kind=0, tint=np.ones(3), **same)
            new.t.append(inside[faces[near[faces].all(1)][:, [0, 2, 1]]])
        return edges, at, own

    def wound(s, c, q, T, out, kept, near, size, new, kit, spot):
        """the wound that closes one end: blood-dark cloth, the flesh within it, a broken bone. out: 1 his body's end"""
        P = q['at']
        mid, r, turn = outline(P, T, c.o - c.n * out * SUNK, c.n, c.e1, c.e2, ROUND[size])
        n, count = c.n * out, len(turn)
        close = near & (abs(c.high(P) + out * 0.03) < 0.04)
        ride = kept[0 if out > 0 else 1]
        ride = ride[close].mean(0) if close.any() else np.eye(len(ride[0]))[c.parent if out > 0 else c.at]
        part, part2, w2 = two(ride[None])
        same = dict(part=part, part2=part2, w2=w2, kit=kit, kind=0, uv=spot, mul=[0.5, 0, 0.1, 0.42])
        flesh = np.minimum(0.86 * r, FLESH[c.kind] * (1 + 0.10 * np.sin(2 * turn + c.phase[2, 1])))
        rough = lambda by: 1 + by * c.rng.uniform(-1, 1, count)
        ring = lambda far, up: mid + (np.cos(turn) * far)[:, None] * c.e1 + (np.sin(turn) * far)[:, None] * c.e2 + n * np.reshape(up, (-1, 1))
        rings = [(ring(r * 0.99, np.zeros(count)), BLOOD, 1.0), (ring(flesh * rough(0.07), 0.005 * rough(0.6)), WOUND, 0.9)]
        if size in 'AB':
            rings += [(ring(flesh * 0.62 * rough(0.14), 0.013 * rough(0.5)), WOUND, 1.5), (ring(flesh * 0.3, 0.008 * rough(0.5)), WOUND, 1.0)]
        s.fan(rings, n, new, same, lambda k: np.clip(k * c.rng.uniform(0.75, 1.25, count), 0, 1.8))
        disc = mid, r, turn, ride
        if size == 'D':
            return disc
        # the bone, out of the flesh and broken off askew
        turn = turn[:: 2 if size == 'A' else 3]
        count = len(turn)
        thick = BONE[c.kind]
        end = 0.026 * rough(0.35)
        s.fan([(ring(thick, np.zeros(count)), SPLINTER, 0.7), (ring(thick * rough(0.1), end), SPLINTER, 1.0), (ring(thick * 0.5, end - 0.006), BLOOD, 1.2)],
              n, new, same, lambda k: np.full(count, k))
        return disc

    def collar(s, c, edges, at, own, out, mid, r, turn, ride, new, kit, spot):
        """dark cloth from the tear's edge in to the wound: under an arm the tear runs a hand lower than the wound lies"""
        if not edges:
            return
        ids, e = np.unique(np.array(edges), return_inverse=True)
        e = e.reshape(-1, 2)
        P, count = at[ids], len(ids)
        a = np.arctan2((P - mid) @ c.e2, (P - mid) @ c.e1)
        far = np.interp(a, turn, r, period=2 * math.pi) * 0.95
        Q = mid + (np.cos(a) * far)[:, None] * c.e1 + (np.sin(a) * far)[:, None] * c.e2
        both = np.concatenate([P, Q])
        part, part2, w2 = two(np.concatenate([own[ids], np.tile(ride, (count, 1))]))
        faces = np.concatenate([np.stack([e[:, 0], e[:, 1], e[:, 1] + count], 1), np.stack([e[:, 0], e[:, 1] + count, e[:, 0] + count], 1)])
        across = np.cross(both[faces[:, 1]] - both[faces[:, 0]], both[faces[:, 2]] - both[faces[:, 0]])
        # (seen from out in front of the wound)
        away = (across * (mid + c.n * out * 0.25 - both[faces].mean(1))).sum(1) < 0
        faces[away], across[away] = faces[away][:, [0, 2, 1]], -across[away]
        facing = np.zeros_like(both)
        for k in range(3):
            np.add.at(facing, faces[:, k], across)
        facing /= np.linalg.norm(facing, axis=1, keepdims=True) + 1e-12
        got = new.points(at=both, facing=facing, paint=BLOOD, tint=np.ones(3), part=part, part2=part2, w2=w2, kit=kit, kind=0, uv=spot, mul=[0.5, 0, 0.1, 0.8])
        new.t.append(got[faces[:, [0, 2, 1]]])

    def seat(s, c, q, T, size, new, kit, spot):
        """under a coat whose leg is gone: dark cloth across it, or the ground is seen through him from below"""
        P = q['at']
        if not len(T) or P[T.ravel(), 2].min() > SEAT - 0.04:
            return
        down, e1, e2 = np.array([0, 0, -1.0]), np.array([1.0, 0, 0]), np.array([0, -1.0, 0])
        mid, r, turn = outline(P, T, np.array([0, 0, SEAT]), down, e1, e2, ROUND[size])
        same = dict(part=c.parent, part2=c.parent, w2=0.0, kit=kit, kind=0, uv=spot, mul=[0.5, 0, 0.1, 0.8])
        rim = mid + (np.cos(turn) * r * 0.97)[:, None] * e1 + (np.sin(turn) * r * 0.97)[:, None] * e2
        s.fan([(rim, BLOOD, 0.8)], down, new, same, lambda k: np.full(len(turn), k))

    @staticmethod
    def fan(rings, n, new, same, shade):
        """rings of points joined, the last closed to its middle; faces out along n"""
        at = np.concatenate([r[0] for r in rings] + [rings[-1][0].mean(0)[None]])
        count = len(rings[0][0])
        faces = []
        for k in range(len(rings) - 1):
            for i in range(count):
                j = (i + 1) % count
                x, y = k * count, (k + 1) * count
                faces += [(x + i, x + j, y + j), (x + i, y + j, y + i)]
        last = (len(rings) - 1) * count
        faces += [(last + i, last + (i + 1) % count, len(at) - 1) for i in range(count)]
        faces = np.array(faces)
        across = np.cross(at[faces[:, 1]] - at[faces[:, 0]], at[faces[:, 2]] - at[faces[:, 0]])
        middle = faces[-count:]
        if (np.cross(at[middle[:, 1]] - at[middle[:, 0]], at[middle[:, 2]] - at[middle[:, 0]]) @ n).sum() < 0:
            faces, across = faces[:, [0, 2, 1]], -across
        facing = np.zeros_like(at)
        for k in range(3):
            np.add.at(facing, faces[:, k], across)
        facing /= np.linalg.norm(facing, axis=1, keepdims=True) + 1e-12
        paint = np.concatenate([np.full(count, r[1]) for r in rings] + [[rings[-1][1]]])
        tint = np.concatenate([shade(r[2]) for r in rings] + [[rings[-1][2]]])
        got = new.points(at=at, facing=facing, paint=paint, tint=np.repeat(tint[:, None], 3, 1), **same)
        new.t.append(got[faces[:, [0, 2, 1]]])

    def level(s, size):
        q = arrays(s.d['levels'][size])
        W, piece = weights(q, len(s.man['names'])), pieces(q['at'], q['triangles'])
        rode = np.nonzero(s.riders(q, W, piece))[0]
        part, part2, w2 = two(W[rode])
        picture = 'uv' in q
        spot = plain_spot(s.folder, s.d['pictures'][size], size) if picture else [0, 0]
        new, again = New(picture), []
        for k, (_, bones) in enumerate(LIMBS.items()):
            mine = [s.tear(s.cuts[b], q, W, piece, size, new, 3 * k + 1 + i, spot) for i, b in enumerate(bones)]
            both = mine[0] | mine[1]
            again += [np.nonzero(both & ~m)[0] for m in (np.zeros_like(both), *mine)]
        drawn = np.concatenate(again[::3])
        assert len(drawn) == len(np.unique(drawn)), f'{s.name} {size}: a triangle is of two limbs'
        o = new.all()
        print(s.name, size, 'ride', len(rode), 'again', [len(a) for a in again], 'new', len(o['at']), 'points', len(o['triangles']), 'triangles')
        return dict(
            points=len(q['at']),
            triangles_own=len(q['triangles']),
            ride=dict(at=rode.tolist(), part=part.tolist(), part2=part2.tolist(), w2=short(w2, PLACES['w2'])),
            again=[a.tolist() for a in again],
            **{k: short(v, PLACES[k]) for k, v in o.items()},
        )

    def write(s, folder):
        d = dict(
            name=s.d['name'],
            about=ABOUT.format(a=s.name),
            kits=s.kits,
            limbs=[dict(whole=k, off={b: f'{b} off' for b in off}) for k, off in LIMBS.items()],
            new_paints={str(i): dict(name=n, rgb=c) for i, (n, c) in PAINTS.items()},
            levels={size: s.level(size) for size in 'ABCD'},
        )
        with open(f'{folder}/soldier_{s.name}_gore.json', 'w') as f:
            json.dump(d, f, separators=(',', ':'))


def joined(own, torn, size):
    """the size of a dressed file `own` with its limbs file `torn` on it, as the game puts them together (LandMen's DressTorn)"""
    q, x = arrays(own['levels'][size]), torn['levels'][size]
    more = arrays({k: v for k, v in x.items() if k in PLACES})
    q.setdefault('tint', np.ones_like(q['at']))
    r = {k: np.array(v) for k, v in x['ride'].items()}
    for k in ('part', 'part2', 'w2'):
        q[k] = q[k].astype(float if k == 'w2' else int)
        q[k][r['at'].astype(int)] = r[k]
    first = len(own['kits'])
    rows, T = {k: [v] for k, v in q.items() if k != 'triangles'}, []
    count = len(q['at'])
    alone = np.ones(len(q['triangles']), bool)
    for k, a in enumerate(x['again']):
        a = np.array(a, int)
        alone[a] = False
        ids, t = np.unique(q['triangles'][a], return_inverse=True)
        for name in rows:
            rows[name].append(q[name][ids] if name != 'kit' else np.full(len(ids), first + k))
        T.append(t.reshape(-1, 3) + count)
        count += len(ids)
    for name in rows:
        rows[name].append(more[name] + (first if name == 'kit' else 0))
    out = {k: np.concatenate(v) for k, v in rows.items()}
    out['triangles'] = np.concatenate([q['triangles'][alone], *T, more['triangles'] + count])
    return out


if __name__ == '__main__':
    home = PROJECT + '/Content/Models/Soldiers/Cloth'
    Torn(sys.argv[1], home).write(sys.argv[2] if len(sys.argv) > 2 else home)
