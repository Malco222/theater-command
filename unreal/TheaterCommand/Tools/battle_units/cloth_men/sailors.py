"""What the soldiers' tools have no piece for: the sailors' trousers that fall free to the shoe, the life jacket of each navy
and its ties, the white hat and the round cap (Brian, 25 December 2026: "lets make the sailors look more detailed when up
close"). What each navy's man wears is in armies.py.
"""

import copy

import numpy as np
from scipy.spatial import cKDTree
from skimage.measure import marching_cubes

from cloth import Field, tri_n, vert_n
from cloths import noise
from garment import biggest, compact, smooth_on, st
from parts import grid_tris, slab, tube
from tailor_parts import UP, joined, smoothed, unit

KAPOK, TIES, HAT = 41, 45, 44  # the plain sailor file's paint numbers


# ---------------------------------------------------------------- his trousers
def calmed(t, r, q, k):
    """a free hem brought back by k toward the clean edge it was cut with: a shoe or a swinging hand has caught and torn it"""
    return trimmed(t, r + smooth_on(t, len(r), k[:, None], 8) * (smooth_on(t, len(r), q, 4, keep=k > 0.8) - r), k > 0.5)


def trimmed(t, r, at):
    """the free edges there run in one clean line, as cut with shears and hemmed, not from corner to corner of the cloth's
    triangles"""
    e = np.concatenate([t[:, [0, 1]], t[:, [1, 2]], t[:, [2, 0]]])
    _, which, many = np.unique(np.sort(e, 1), axis=0, return_inverse=True, return_counts=True)
    after = dict(map(tuple, e[many[which.ravel()] == 1]))
    r, edge = r.copy(), np.zeros(len(r), bool)
    while after:
        a, b = after.popitem()
        loop = [a]
        while b != a and b in after:
            loop.append(b)
            b = after.pop(b)
        loop = np.array(loop)
        if b != a or len(loop) < 24 or at[loop].mean() < 0.5:
            continue
        r[loop] = smoothed(r[loop], 40, True)
        edge[loop] = True
    if not edge.any():
        return r
    # (the cloth next to it follows, so that no triangle folds over the line)
    near, still = edge.copy(), edge
    for _ in range(3):
        near[t[near[t].any(1)]] = True
    return smooth_on(t, len(r), r, 12, keep=still | ~near)


def plain_legs(s, hips, off):
    """the field his trousers are cut round: his calves go straight on down to the floor, as if he had no feet, and his legs
    are parted up to the seam between them, however wide the cloth is (off): wide legs met half way down his thighs else"""
    f = copy.copy(hips)
    x, y, z = (f.lo[k] + np.arange(f.dim[k]) * f.cell for k in range(3))
    low = z < 0.26
    X, Y, Z = np.meshgrid(x, y, z[low], indexing='ij')
    ankle = s.H['foot_r']
    cx = np.interp(Z, [0.0, 0.14, 0.26], [ankle[0] - 0.004, ankle[0] - 0.010, ankle[0] - 0.018])
    cy = np.interp(Z, [0.0, 0.14, 0.26], [np.abs(ankle[1]), np.abs(ankle[1]) + 0.001, 0.184])
    r = np.interp(Z, [0.0, 0.10, 0.16, 0.26], [0.052, 0.050, 0.047, 0.052])
    leg = np.hypot(X - cx, np.abs(Y) - cy) - r
    k = st(0.26, 0.19, Z)
    d = hips.d.copy()
    d[:, :, low] = np.clip(d[:, :, low] * (1 - k) + leg * k, -0.07, 0.07)
    part = 0.015 - 24.0 * np.maximum(z - 0.762, 0) ** 2 + off(np.stack([z] * 3, 1))
    f.d = np.where(z < 0.83, np.maximum(d, part - np.abs(y)[None, :, None]), d)
    return f


def slacks(s):
    """trousers that fall free from the seat to the shoe (s: sim.py's Dresser)"""
    T, foot = s.T, s.cut['leg_top']
    thigh, calf, hem = s.cut['legs']
    top = 1.052
    hips = s.hips()

    def off(p):
        z = p[:, 2]
        seat = 0.002 + 0.010 * st(1.03, 0.94, z)
        leg = thigh * st(0.80, 0.66, z)
        low = (calf - thigh) * st(0.56, 0.34, z) + (hem - calf) * st(0.34, 0.08, z)
        return np.where(z > 0.80, seat, 0.012 * st(0.66, 0.80, z) + leg + low)

    q, t = T.cut(
        off,
        lambda p: (p[:, 2] < top + 0.03) & (p[:, 2] > foot - 0.03) & (np.abs(p[:, 1]) < 0.34),
        s.cell,
        (lambda p: top - p[:, 2], lambda p: p[:, 2] - foot - 0.10 * np.clip(p[:, 0] - 0.02, 0, 0.12)),
        field=plain_legs(s, hips, off),
    )

    def pin(p):
        z = p[:, 2]
        fork = 0.03 * np.exp(-((p[:, 1] / 0.05) ** 2)) * st(0.70, 0.78, z)  # (the seam between his legs is held up by its cut)
        return np.maximum.reduce([st(top - 0.030, top - 0.012, z), 0.02 * st(0.80, 0.90, z), 0.006 * st(0.30, 0.10, z), fork])

    def grow(p, A, B):
        z = ((A + B) / 2)[:, 2]
        along = 1 + 0.045 * s.cut['ease'] * st(0.92, 0.70, z)
        return (B - A) * np.stack([np.full(len(z), 1.04)] * 2 + [along], 1)

    def ride(p, W):
        # (his hems go with his shins alone: a point drawn along by his heel or his toes would tear the edge)
        shin = np.zeros_like(W)
        names = list(s.T.man.names)
        shin[np.arange(len(p)), np.where(p[:, 1] > 0, names.index('calf_r'), names.index('calf_l'))] = 1
        k = st(0.26, 0.17, p[:, 2])[:, None]
        return W * (1 - k) + shin * k

    r, x, W, _ = T.sew(
        q,
        t,
        s.GX,
        pin,
        grow,
        lambda p: np.full(len(p), 0.003),
        steps=s.steps,
        cb=s.cut['stiff'] * 0.6,
        log='slacks',
        body=s.legs,
        wsmooth=(lambda p: p[:, 2] > 0.70, 40),
        solid=s.solid(hips, 0.03, 1.07),
        ride=ride,
    )
    return q, t, calmed(t, r, q, 0.85 * st(0.25, 0.12, q[:, 2])), x, W


def gear_waistband(b, k):
    """the band his belt goes through, over the tail of his shirt, and its loops"""
    zs = (1.036, 1.046, 1.056, 1.066, 1.076)
    an, r = b.ring(zs)
    d = np.stack([np.cos(an), np.sin(an), 0 * an], 1)
    m = d * (r + 0.0028)[:, None] + UP * 1.055
    # (what it lies on moves as it does, or shirt and trousers break through it at every step)
    for name, held in (('trousers', lambda p: st(0.965, 1.020, p[:, 2])), ('tunic', lambda p: st(1.130, 1.085, p[:, 2]) * (np.abs(p[:, 1]) < 0.24))):
        on = b.out[name]
        s = held(on['p'])[:, None]
        on['W'] = on['W'] * (1 - s) + b.waist(len(s)) * s
    b.put('waistband', slab(m, np.tile(UP, (len(m), 1)), d, 0.0215, 0.0022), 1, b.waist, 'cloth')
    loops = []
    for deg in (28, 75, 130, 180, -130, -75, -28):
        a = np.radians(deg)
        q = np.array([np.interp(a, an, m[:, i]) for i in range(3)])
        n = np.array([np.cos(a), np.sin(a), 0])
        z = np.linspace(-0.023, 0.023, 4)
        out = 0.0100 + 0.002 * (1 - (z / 0.023) ** 2)
        loops.append(slab(q + n * out[:, None] + UP * z[:, None], np.tile(np.cross(UP, n), (4, 1)), np.tile(n, (4, 1)), 0.0055, 0.0014))
    b.put('belt_loops', joined(*loops), 1, b.waist, 'cloth')


# ---------------------------------------------------------------- his life jacket
def smin(a, b, k):
    h = np.clip(0.5 + 0.5 * (b - a) / k, 0, 1)
    return b + (a - b) * h - k * h * (1 - h)


def seam(d, w):
    return np.exp(-((d / w) ** 2))


def armhole(z):
    """how far out from his middle a jacket goes at a height: past his sides below the armpit, a strap on his shoulder"""
    return np.interp(z, [1.150, 1.200, 1.235, 1.270, 1.330, 1.420, 1.520], [0.360, 0.270, 0.205, 0.168, 0.146, 0.139, 0.132])


def jacket_of(kind, p):
    """(how far inside the jacket's edge a place is, how thick it is there, how near a seam: 0 to 1), metres"""
    x, y, z = p.T
    ay, front = np.abs(y), x > 0.012
    neck = np.hypot((x - 0.004) / 1.02, y) - 0.080
    lumps = 0.10 * noise(p, 0.055, 403) + 0.04 * noise(p, 0.02, 404)
    if kind == 'lifebelt':  # a rubber tube round his lower ribs, clear of his armpits, blown up in its cloth cover
        e = np.minimum(z - 1.108, 1.252 - 0.082 * st(0.10, 0.165, ay) - z)
        side = st(0.13, 0.19, ay)
        line = seam(np.where(front, y, y - 0.05), 0.006)
        return e, 0.052 * (1 - 0.66 * side) * (1 + lumps) * (1 - 0.10 * line), line
    low = dict(kapok=0.992, tubes=1.010, cork=1.005, bib=1.075)[kind]
    e = smin(z - low, (armhole(z) - ay) * 0.88, 0.022)
    e = smin(e, np.where(z > 1.40, neck, 0.2), 0.012)
    if kind == 'bib':  # a pad before and one behind, open at his sides
        e = smin(e, 0.150 - ay, 0.03)
        line = seam(np.minimum(np.abs(ay - 0.052), np.abs(ay - 0.156)), 0.0075) * (z < 1.44)
        t = np.where(front, 0.036, 0.032) * (1 - 0.40 * line)
    else:  # open down the front, wider toward his throat
        slit = ay - np.interp(z, [1.0, 1.34, 1.42, 1.50], [0.0035, 0.006, 0.022, 0.050])
        e = smin(e, np.where(front, slit * 1.2, 0.2), 0.006)
        t = np.where(front, 0.040, 0.034)
        if kind == 'kapok':  # each side three stuffed pockets one over another, and a long pad each side of his spine
            across = np.min([np.abs(z - h) for h in (1.100, 1.212, 1.330)], 0)
            line = np.where(front, seam(across, 0.0080), seam(np.minimum(ay, np.abs(z - 1.21)), 0.0080))
            t = t * (1 - 0.50 * line)
        elif kind == 'tubes':  # rolls of kapok side by side, up and down
            u = np.abs((ay + 0.004) % 0.043 - 0.0215) / 0.0215
            line = np.maximum(seam(1 - u, 0.30), seam(z - 1.215, 0.007))
            t = t * (0.62 + 0.38 * np.sqrt(np.clip(1 - 0.92 * u * u, 0, 1))) * (1 - 0.34 * seam(z - 1.215, 0.007))
        else:  # square blocks of cork sewn in rows
            u, v = np.abs((ay + 0.002) % 0.062 - 0.031), np.abs((z - 1.012) % 0.078 - 0.039)
            line = np.maximum(seam(u - 0.031, 0.0065), seam(v - 0.039, 0.0065))
            t = t * (1 - 0.60 * line)
    # (thin at his sides, where his arms hang, and over his shoulders)
    t = t * (1 - 0.68 * st(0.115, 0.165, ay) * st(1.40, 1.32, z)) * (1 - 0.42 * st(1.40, 1.47, z))
    return e, t * (1 + lumps * (0.4 if kind == 'cork' else 1)), line


def sides(z):
    """how wide of his middle a jacket may go at a height: his shirt is wide under his raised arms and falls when he lets them
    down, and the jacket goes round him, not round that"""
    return np.interp(z, [1.00, 1.15, 1.24, 1.31, 1.36], [0.212, 0.198, 0.184, 0.174, 0.30])


def pressed(b, kind, f, D):
    """his shirt lies smooth where the jacket presses on it and for a hand's breadth round its edge, under it, and goes with it
    there: the edge then meets the cloth in one clean line, and none of a fold comes through (f, D: the grid and how far off his
    smoothed outside each place of it is)"""
    from scipy.ndimage import map_coordinates

    slope = np.stack(np.gradient(D, f.cell), 0)

    def at(v, p):
        return map_coordinates(v, ((p - f.lo) / f.cell).T, order=1, mode='nearest')

    def moved(p):
        wide = sides(p[:, 2])
        e = np.minimum(jacket_of(kind, p)[0], np.maximum(wide - np.abs(p[:, 1]), 0.03 * (np.abs(p[:, 1]) < wide + 0.07)))
        free = 1 - st(0.30, 0.65, b.near(p)[:, b.arm].sum(1))
        if kind == 'lifebelt':  # (it holds the cloth to his ribs right round)
            free = np.maximum(free, st(1.215, 1.185, p[:, 2]) * (np.abs(p[:, 1]) < 0.215))
        n = np.stack([at(g, p) for g in slope], 1)
        n = n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 0.3)
        d = np.clip(at(D, p), -0.03, 0.03)
        go = (-0.006 * st(0.004, 0.022, e) - 0.88 * d) * st(-0.034, -0.008, e) * free
        q, k = p + n * go[:, None], st(-0.02, 0.012, e) * free
        # (and at his sides no wider than the jacket is there)
        over = np.maximum(np.abs(q[:, 1]) - (wide - 0.010), 0)
        q[:, 1] -= np.sign(q[:, 1]) * over * st(-0.012, 0.004, e) * free
        return q, k

    for name, piece in b.out.items():
        if name == 'tunic' or name.startswith(('pocket', 'flap', 'btn')):
            q, k = moved(piece['p'])
            piece['p'] = q
            piece['W'] = piece['W'] * (1 - k[:, None]) + b.near(q, arms=False) * k[:, None]
    b.body = type(b.body)(moved(b.body.p)[0], b.body.t)


def life_jacket(b, kind):
    """the jacket as one stuffed skin on his shirt, its edges round and going down into the cloth"""
    p, t = b.body.p, b.body.t
    sleeve = (b.near(p)[:, b.arm].sum(1) > 0.22) & (np.abs(p[:, 1]) > 0.16) & (p[:, 2] < 1.36)
    p, t = compact(p, t[(p[t][:, :, 2] > 0.93).all(1) & ~sleeve[t].any(1)])
    f = Field(p, t, vert_n(p, t), cell=0.0055, near=0.085, pad=0.10)
    from scipy.ndimage import gaussian_filter

    D = gaussian_filter(f.d, 2.2)
    g = np.stack(np.meshgrid(*[f.lo[k] + np.arange(f.dim[k]) * f.cell for k in range(3)], indexing='ij'), -1).reshape(-1, 3)
    e, thick, _ = jacket_of(kind, g)
    r = 0.062 if kind == 'lifebelt' else 0.024
    k = np.clip(e / r, 0, 1)
    V = D - (thick * np.sqrt(1 - (1 - k) ** 2) + np.clip(e * 0.9, -0.05, 0)).reshape(f.dim)
    V = np.maximum(V, (np.abs(g[:, 1]) - sides(g[:, 2])).reshape(f.dim))
    if kind in ('kapok', 'tubes'):  # and a stuffed collar that holds his head up in the water
        tall, fat = (0.040, 0.023) if kind == 'kapok' else (0.030, 0.019)
        an = np.arctan2(g[:, 1], -(g[:, 0] - 0.0))
        ring = np.hypot(g[:, 0] / 1.0, g[:, 1]) - 0.098
        mid = 1.496 + 0.012 * np.cos(an)
        end = np.clip((np.abs(an) - np.radians(118)) * 0.10, 0, None)
        c = (np.sqrt((ring / fat) ** 2 + ((g[:, 2] - mid) / tall) ** 2 + (end / fat) ** 2) - 1) * fat
        V = smin(V, c.reshape(f.dim) + 0.0015 * noise(g, 0.03, 405).reshape(f.dim), 0.022)
    q, F, _, _ = marching_cubes(V, 0, spacing=(f.cell,) * 3)
    q = q + f.lo
    off = V  # (what lies under the shirt is never seen: the skin's inner side, and strays)
    F = F[(D[tuple(np.round((q[F].mean(1) - f.lo) / f.cell).astype(int).T)] > -0.012)]
    F = biggest(q, F)
    q, F = compact(q, F)
    q = smooth_on(F, len(q), q, 2, 0.4)
    n = tri_n(q, F)
    mid = q[F].mean(1)
    if (n * (mid - np.array([0.0, 0, 1]) * mid[:, 2:] * 1.0 - [0.0, 0, 0]) * [1, 1, 0]).sum() < 0:
        F = F[:, ::-1]
    import fast_simplification as fs

    if len(F) > 30000:
        q, F = fs.simplify(q.astype('f4'), F.astype('i4'), target_count=30000, agg=2)
    q, F = q.astype(float), F.astype(int)
    W = smooth_on(F, len(q), b.near(q, arms=False), 60)
    pressed(b, kind, f, D)
    b.put('vest', (q, F), KAPOK, W, 'kapok', 'vest')
    b.wear(['vest'])
    return off


def tape_round(b, name, z, hw=0.0085, dip=0.0, on=None):
    """a cotton tape right round him, drawn tight over what stands out (on: the piece it goes round, else what he wears by
    then); (its middle in front, which way is out there)"""
    from scipy.spatial import ConvexHull

    an = np.linspace(-np.pi, np.pi, 97)
    d = np.stack([np.cos(an), np.sin(an), 0 * an], 1)
    if on is not None:
        q = b.out[on]['p']
        q = q[np.abs(q[:, 2] - z) < 0.012][:, :2]
    else:
        a, r = b.ring((z - 0.008, z, z + 0.008), n=96, ease=3)
        q = (d * np.minimum(r, 0.215 / np.maximum(np.abs(np.sin(a)), 0.2))[:, None])[:, :2]
    h = ConvexHull(q).equations  # (tight: straight over the hollows)
    r = smoothed(np.min(np.where(d[:, :2] @ h[:, :2].T > 1e-6, -h[:, 2] / np.maximum(d[:, :2] @ h[:, :2].T, 1e-6), 9), 1)[:-1, None], 1, True)[:, 0]
    r = np.minimum(r, np.roll(r[::-1], 1) * 1.05)  # (a side that a swinging hand has caught and pulled out: as the other one)
    m = d * (np.append(r, r[0]) + 0.0012)[:, None] + UP * (z - dip * np.cos(an))[:, None]
    tg = np.gradient(m, axis=0)
    tg[0] = tg[-1] = tg[0] + tg[-1]
    n = unit(np.cross(tg, UP))
    n *= np.sign((n * d).sum(1, keepdims=True))
    pt = slab(m, np.tile(UP, (len(m), 1)), n, hw, 0.0016)
    b.put(name, pt, TIES, b.near(pt[0], arms=False), 'canvas', 'vest')
    i = len(an) // 2
    return m[i] + n[i] * 0.003, unit(n[i])


def bow(b, name, q, n, big=1.0, seed=0):
    """a tape tied in a bow: a knot, two loops that droop and two ends that hang"""
    s = unit(np.cross(UP, n))
    r = np.random.default_rng(seed)
    parts = []
    knot = np.stack([q + n * 0.004 + s * x for x in (-0.007, 0.0, 0.007)])
    parts.append(tube(knot, np.array([0.005, 0.0068, 0.005]) * big, 8, UP, squash=0.8))
    for sg in (-1, 1):
        w, h, tip = 0.046 * big * r.uniform(0.85, 1.15), 0.012 * big, -0.026 * big * r.uniform(0.7, 1.3)
        a = np.linspace(0, 2 * np.pi, 11)[1:-1]
        path = q + n * 0.004 + s * (sg * (w * (1 - np.cos(a)) / 2 + 0.004))[:, None]
        path = path + UP * (h * np.sin(a) + tip * ((1 - np.cos(a)) / 2) ** 1.4)[:, None] + n * (0.007 * np.sin(a / 2))[:, None]
        tg = unit(np.gradient(path, axis=0))
        parts.append(slab(path, np.tile(unit(n * 0.8 + UP * 0.3), (len(path), 1)), unit(np.cross(tg, unit(n * 0.8 + UP * 0.3))), 0.0062 * big, 0.0014))
        L = (0.085 + 0.05 * r.random()) * big
        v = np.linspace(0, 1, 7)
        path = q + n * (0.004 + 0.004 * np.sin(v * 5 + sg))[:, None] + s * (sg * (0.006 + 0.022 * v + 0.004 * np.sin(v * 7)))[:, None] - UP * (L * v)[:, None]
        a, m = b.body.hit(path + n * 0.08, -n)
        up = ((a - path) @ n + 0.003).clip(0, 0.03) * np.isfinite(a[:, 0])
        path = path + n * smoothed(np.nan_to_num(up)[:, None], 1)
        parts.append(slab(path, np.tile(s, (7, 1)), np.tile(n, (7, 1)), 0.0068 * big, 0.0014))
    pt = joined(*parts)
    b.put(name, pt, TIES, lambda k: np.tile(b.near(q[None], arms=False), (k, 1)), 'canvas', 'vest')


def life_ties(b, kind):
    if kind == 'lifebelt':
        for i, y in enumerate((-0.085, 0.085)):  # over the shoulders, and the mouth tube up on the left
            q, m = b.over({-62: y * 0.9, 20: y, 90: y * 1.05, 160: y, 240: y * 0.9})
            pt = b.strap(q, m, 0.0085, 0.0018, lift=0.0015)
            b.put(f'tape_{i}', pt, TIES, smooth_on(pt[1], len(pt[0]), b.near(pt[0]), 30), 'canvas', 'vest', rides=True)
        # (out of the belt's upper edge and flat on his chest)
        at = [b.side(1.0, -0.55, z) for z in (1.212, 1.236, 1.258, 1.282, 1.306)]
        n = unit(np.mean([k for _, k in at], 0))
        path = np.array([q for q, _ in at]) + n * 0.0075
        path[1:-1] = path[1:-1] * 0.5 + (path[:-2] + path[2:]) * 0.25
        end = path[-1] + unit(path[-1] - path[-2]) * np.array([[0.0], [0.012], [0.02]])
        pt = joined(tube(path, np.full(len(path), 0.0060), 8, n), tube(end, np.array([0.0082, 0.0082, 0.006]), 8, n))
        b.put('mouth_tube', pt, TIES, b.near(pt[0], arms=False), 'leather', 'vest')
        q, n = tape_round(b, 'tape_low', 1.093)
        bow(b, 'bow_0', q, n, 0.9, 3)
        return
    at = dict(kapok=(1.052, 1.170, 1.290), tubes=(1.075, 1.235), cork=(1.070, 1.250), bib=(1.130,))[kind]
    for i, z in enumerate(at):
        if i == 0 or kind in ('bib', 'cork'):
            q, n = tape_round(b, f'tape_{i}', z, on='vest')
        else:  # a short tape from the seam of each side to the bow
            q, n = b.side(1.0, 0.0001, z)
            y = np.linspace(-0.075, 0.075, 13)
            a, m = b.body.hit(np.stack([0 * y + 0.5, y, 0 * y + z], 1), [-1, 0, 0])
            a[:, 0] = np.maximum(smoothed(a, 2)[:, 0], a[:, 0])
            j = np.argmin(np.abs(y))
            a[j - 1 : j + 2, 0] = max(a[j - 2, 0], a[j + 2, 0])
            m = unit(smoothed(m, 3))
            pt = slab(a + m * 0.0018, np.tile(UP, (len(y), 1)), m, 0.0085, 0.0016)
            b.put(f'tape_{i}', pt, TIES, b.near(pt[0], arms=False), 'canvas', 'vest')
            q, n = a[j] + m[j] * 0.004, m[j]
        bow(b, f'bow_{i}', q, unit(n * [1, 1, 0.4]), 1.0, 11 + i)


def eased(b):
    """the cloth between his neck and his arm is shared out evenly: a loose jumper there goes from the one to the other within a
    finger's breadth, and with his arms down his shoulder is a square corner"""
    d = b.out['tunic']
    p = d['p']
    y = np.abs(p[:, 1])
    there = (p[:, 2] > 1.40) & (y > 0.088) & (y < 0.25)
    d['W'] = smooth_on(d['t'], len(p), d['W'], 60, keep=~there)
    b.Wt = d['W'][cKDTree(p).query(b.tree.data)[1]]


def hem_of(d):
    """the points along a jumper's open lower edge"""
    e = np.sort(np.vstack([d['t'][:, [0, 1]], d['t'][:, [1, 2]], d['t'][:, [2, 0]]]), 1)
    pair, times = np.unique(e, axis=0, return_counts=True)
    i = np.unique(pair[times == 1])
    return i[(d['p'][i, 2] < 1.02) & (np.abs(d['p'][i, 1]) < 0.3)]


def lining(b, n=40):
    """a loose jumper is closed to the trousers beneath it, from its hem up to their waist: lying down he shows its inside from
    his feet, and the deck was seen through him. Each point moves with the cloth it is taken from."""
    top, low = b.out['tunic'], b.out['trousers']
    # their waist band higher up is never seen, and broke through the jumper at his hip when he turned: it lies closer to him
    # and moves with the jumper over it
    p = low['p']
    k = st(1.004, 1.034, p[:, 2])[:, None]
    over = top['W'][cKDTree(top['p']).query(p)[1]]
    low['W'] = low['W'] * (1 - k) + over * k
    mid = p[(p[:, 2] > 0.985) & (p[:, 2] < 1.012), :2].mean(0)
    p[:, :2] = mid + (p[:, :2] - mid) * (1 - 0.12 * k)
    hem = hem_of(top)
    waist = np.flatnonzero((low['p'][:, 2] > 0.985) & (low['p'][:, 2] < 1.012))
    mid = low['p'][waist, :2].mean(0)
    an = np.arange(n) / n * 2 * np.pi
    p, W = [], []
    for d, i in ((top, hem), (low, waist)):
        q = d['p'][i, :2] - mid
        off = np.abs(np.angle(np.exp(1j * (np.arctan2(q[:, 1], q[:, 0])[None] - an[:, None]))))
        pick = i[(off - 0.4 * np.hypot(q[:, 0], q[:, 1])[None]).argmin(1)]
        p.append(d['p'][pick])
        W.append(d['W'][pick])
    j = np.arange(n)
    k = (j + 1) % n
    t = np.vstack([np.stack([j, n + j, k], 1), np.stack([k, n + j, n + k], 1)])
    b.put('lining', (np.vstack(p), t), 1, np.vstack(W), 'cloth')


# ---------------------------------------------------------------- his hats
def turned(profile, c, n=44):
    """a hat turned on his head's own oval: profile rows (share of the oval, out from it, up, lean by the front)"""
    a = np.arange(n) / n * 2 * np.pi
    ca, sa = np.cos(a), np.sin(a)
    rx = np.where(ca > 0, c['front'] - c['cx'], c['cx'] - c['back']) + 0.003
    oval = np.stack([rx * np.sign(ca) * np.abs(ca) ** 0.94, (c['side'] + 0.002) * np.sign(sa) * np.abs(sa) ** 0.94, 0 * a], 1)
    d = unit(oval)
    rows = [np.array([c['cx'], 0, 0]) + oval * k + d * out + UP * (c['z'] + up + lean * ca)[:, None] for k, out, up, lean in profile]
    return a, rows


def closed(rows, n, top=True):
    P = np.vstack(rows + ([rows[-1].mean(0)[None]] if top else []))
    m = len(rows)
    t = [grid_tris(m, n, close_v=True)]
    if top:
        t.append(np.array([((m - 1) * n + j, (m - 1) * n + (j + 1) % n, m * n) for j in range(n)]))
    mid = P.mean(0) - [0, 0, 0.02]
    return P, np.vstack([k[:, ::-1] if (tri_n(P, k) * (P[k].mean(1) - mid)).sum() < 0 else k for k in t])


def hat_white(b, h):
    """the white hat: a soft crown, its brim turned up all round and stitched in rows"""
    from dress import head, tipped

    c = b.crown
    mid = np.array([c['cx'], 0, c['z']])
    _, rows = turned([(1, 0.001, 0.001, 0.013), (1, 0.001, 0.040, 0.010), (0.97, 0, 0.068, 0.004), (0.84, 0, 0.087, 0.0), (0.58, 0, 0.098, 0), (0.28, 0, 0.102, 0)], c)
    P, t = closed(rows, 44)
    P = P + unit(P - mid) * (0.0030 * noise(P, 0.030, 411) + 0.0014 * noise(P, 0.012, 412))[:, None] * (P[:, 2:] > c['z'] + 0.05)
    head(b, 'cap', tipped((P, t), mid, h['tilt'], h['lean']), h['paint'], 'cloth', 'cap')
    # up its outside, over the edge and down inside
    _, rows = turned(
        [(1, 0.002, 0.004, 0.013), (1, 0.0065, 0.004, 0.013), (1, 0.0095, 0.022, 0.013), (1, 0.0135, 0.044, 0.012), (1, 0.0160, 0.060, 0.012), (1, 0.0145, 0.0625, 0.012), (1, 0.0125, 0.059, 0.012), (1, 0.0085, 0.036, 0.012), (1, 0.0040, 0.012, 0.013)],
        c,
    )
    rows = [r + unit((r - mid) * [1, 1, 0]) * (0.0022 * np.sin(np.arange(44) / 44 * 2 * np.pi * 3 + 1) * k)[:, None] for r, k in zip(rows, (0, 0, 0.3, 0.8, 1, 1, 1, 0.6, 0))]
    P = np.vstack(rows)
    t = grid_tris(9, 44, close_v=True)
    f = t[np.isin(t[:, 0] // 44, (2, 3))]
    if (tri_n(P, f) * ((P[f].mean(1) - mid) * [1, 1, 0])).sum() < 0:
        t = t[:, ::-1]
    head(b, 'cap_turnup', tipped((P, t), mid, h['tilt'], h['lean']), h['paint'], 'cloth', 'cap')


def hat_round(b, h):
    """the round cap: a band and a flat crown that stands out past it, stiff at its edge; two ribbons behind"""
    from dress import head, tipped

    c, w = b.crown, h.get('wide', 1.0)
    mid = np.array([c['cx'], 0, c['z']])
    lift = c['z'] + 0.004
    c = {**c, 'z': lift}
    o = 0.026 * w
    _, rows = turned(
        [(1, -0.001, 0.030, 0.011), (1, 0.0, 0.002, 0.012), (1, 0.0035, 0.000, 0.012), (1, 0.004, 0.016, 0.012), (1, 0.004, 0.033, 0.011), (1, 0.010, 0.041, 0.010), (1, o * 0.9, 0.052, 0.008), (1, o + 0.004, 0.060, 0.007), (1, o + 0.002, 0.067, 0.006), (1, o * 0.6, 0.072, 0.005), (0.86, 0, 0.074, 0.003), (0.5, 0, 0.0745, 0.001), (0.2, 0, 0.074, 0.0)],
        c,
    )
    P, t = closed(rows, 44)
    soft = np.clip((P[:, 2] - lift - 0.036) / 0.02, 0, 1)
    P[:, 2] = lift + (P[:, 2] - lift) * 1.08  # (deep enough for his head)
    P = P + UP * (soft * (0.0035 * noise(P, 0.045, 421) + 0.0012 * noise(P, 0.014, 422)))[:, None]
    head(b, 'cap', tipped((P, t), mid, h['tilt'], h['lean']), h['paint'], 'cloth', 'cap')
    if h.get('ribbons'):
        R = []
        for sg in (-1, 1):
            v = np.linspace(0, 1, 9)
            q = np.stack([c['back'] - 0.006 - 0.028 * v**1.4 - 0.004 * np.sin(v * 6 + sg), sg * (0.010 + 0.016 * v + 0.005 * np.sin(v * 4)), lift + 0.006 - 0.205 * v], 1)
            back = np.tile([-1.0, 0, 0.12], (9, 1))
            R.append(slab(q, np.tile([0, 1.0, 0], (9, 1)), unit(back), 0.0135, 0.0010))
        head(b, 'ribbons', joined(*R), h['paint'], 'cloth', 'cap')


HATS = dict(white=hat_white, round=hat_round)
