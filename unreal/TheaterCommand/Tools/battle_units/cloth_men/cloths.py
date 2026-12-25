"""Seams, stitches, patches, creases and weave as small heights (metres) and tones, read off the cut of each piece (its shape before it was worn)"""

import numpy as np
from numba import njit, prange


@njit(parallel=True, cache=True, fastmath=True)
def vn(p, s, seed, G):
    n = len(p)
    o = np.empty(n, np.float32)
    M = G.shape[0]
    for i in prange(n):
        x = p[i, 0] / s + seed * 3.17
        y = p[i, 1] / s + seed * 7.31
        z = p[i, 2] / s + seed * 5.77
        a = np.floor(x)
        b = np.floor(y)
        c = np.floor(z)
        u = x - a
        v = y - b
        w = z - c
        u = u * u * (3 - 2 * u)
        v = v * v * (3 - 2 * v)
        w = w * w * (3 - 2 * w)
        a = int(a) % M
        b = int(b) % M
        c = int(c) % M
        A = (a + 1) % M
        B = (b + 1) % M
        C = (c + 1) % M
        o[i] = ((G[a, b, c] * (1 - u) + G[A, b, c] * u) * (1 - v) + (G[a, B, c] * (1 - u) + G[A, B, c] * u) * v) * (1 - w) + (
            (G[a, b, C] * (1 - u) + G[A, b, C] * u) * (1 - v) + (G[a, B, C] * (1 - u) + G[A, B, C] * u) * v
        ) * w
    return o


_G = np.random.default_rng(5).uniform(-1, 1, (64, 64, 64)).astype('f4')


def noise(p, s, seed=0):
    return vn(np.ascontiguousarray(p, dtype='f8'), s, seed, _G)


def fbm(p, s, o=3, seed=0):
    return sum(noise(p, s / 2**k, seed + k) * 0.5**k for k in range(o))


def st(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def groove(d, w):
    return -np.exp(-((d / w) ** 2))


def stitch(d, along, w=0.0011, pitch=0.0045):
    return 0.00030 * np.exp(-((d / w) ** 2)) * (np.abs(((along / pitch) % 1) - 0.5) < 0.33) - 0.00022 * np.exp(
        -((d / (2.2 * w)) ** 2)
    )


def crumple(p, s=0.030, seed=1):
    """the small sharp creases cotton keeps"""
    q = p + 0.35 * s * np.stack([noise(p, s * 1.6, seed + 20), noise(p, s * 1.6, seed + 21), noise(p, s * 1.6, seed + 22)], 1)
    a = 1 - np.abs(noise(q, s, seed)) * 2.2
    b = 1 - np.abs(noise(q, s * 0.55, seed + 3)) * 2.2
    return np.clip(a, 0, 1) ** 2.2 + 0.5 * np.clip(b, 0, 1) ** 2.2


def tunic(p, man, cut=None):
    """(height, tone, how shiny is rough, weave) for the blouse: p in the cut"""
    H = man.head
    x, y, z = p.T
    h = np.zeros(len(p))
    c = np.ones(len(p))
    ay = np.abs(y)
    sh = H[man.names.index('upperarm_l')]
    el = H[man.names.index('lowerarm_l')]
    wr = H[man.names.index('hand_l')]
    m = p * [1, np.sign(sh[1]), 1] * np.where(y[:, None] > 0, [1.0, 1, 1], [1.0, -1, 1])
    a = wr - sh
    L = np.linalg.norm(a)
    a /= L
    s = (m - sh) @ a
    arm = s > 0.0
    r = np.linalg.norm(m - sh - s[:, None] * a, axis=1)
    pk = 0.0011 * (noise(p * [1, 1, 1], 0.012, 4) + 0.4 * noise(p, 0.006, 5))
    # armhole, side and shoulder seams, each with its pucker
    for d, al, on in (
        (s - 0.035 + 0.03 * st(-0.12, 0.1, z - sh[2]), z + x, (ay > 0.12) & (z > 1.24)),
        (x + 0.012, z, (ay > 0.1) & (s < 0.03)),
        (m[:, 2] - (sh[2] + 0.0) - 0.0 + 0.0 * x + 1e3 * (s < 0), s, arm & (m[:, 2] < sh[2]) & False),
    ):
        g = np.where(on, np.exp(-((d / 0.013) ** 2)), 0)
        h += np.where(on, 0.0009 * groove(d, 0.0016) + stitch(d - 0.0052, al), 0) + g * pk
        c *= 1 - 0.16 * np.where(on, np.exp(-((d / 0.0022) ** 2)), 0)
    # sleeve's under seam and the cuff: a band with pleats running up from it
    fa = wr - el
    cu = (1.872 - 1 - ((m - el) @ fa) / (fa @ fa)) * np.linalg.norm(fa)
    on = arm
    band = st(0.0, 0.0015, 0.056 - cu) * on
    h += 0.0012 * band + np.where(
        on,
        stitch(cu - 0.0535, r * 0 + np.arctan2(m[:, 0] - sh[0], m[:, 2] - sh[2]) * 0.045)
        + stitch(cu - 0.004, np.arctan2(m[:, 0] - sh[0], m[:, 2] - sh[2]) * 0.045),
        0,
    )
    c *= 1 - 0.18 * np.where(on, np.exp(-(((cu - 0.0567) / 0.0016) ** 2)), 0)
    th = np.arctan2(m[:, 0] - sh[0] - s * a[0], m[:, 2] - sh[2] - s * a[2])
    h += np.where(
        on, 0.0016 * np.exp(-np.clip(cu - 0.056, 0, 1) / 0.03) * (cu > 0.056) * np.cos(th * 16 + 2 * noise(p, 0.05, 7)), 0
    )
    if cut is not None:
        return (jumper if cut['loose'] else jacket)(p, z, y, x, ay, h, c, cut)
    # elbow patches
    e = (el - sh) @ a
    ea = np.hypot((s - e) / 0.085, (np.angle(np.exp(1j * (th - np.pi * 1.0)))) / 1.0)
    q = st(1.0, 0.985, ea) * on * (m[:, 0] < sh[0] + 0.02)
    h += 0.0009 * q
    # the front opening: a band to mid chest, stitched round and crossed at its foot
    f = (x > 0.02) & (z > 1.285)
    w = 0.0205
    b = st(w + 0.0008, w - 0.0008, ay) * st(1.288, 1.2905, z) * f
    h += 0.0015 * b + np.where(f, stitch(ay - w + 0.0035, z) + groove(np.abs(y - 0.0185), 0.0012) * 0.0009 * (z > 1.31), 0)
    c *= 1 - 0.20 * np.where(f, np.exp(-(((ay - w - 0.0008) / 0.0013) ** 2)) * (z > 1.287), 0)
    h += np.where(
        f & (ay < w),
        stitch(z - 1.293, y)
        + stitch(z - 1.314, y)
        + stitch(np.abs((z - 1.3035) - y * 0.55), y)
        + stitch(np.abs((z - 1.3035) + y * 0.55), y),
        0,
    )
    # hem
    h += np.where(z < 0.86, stitch(z - 0.797 - 0.0, np.arctan2(y, x) * 0.17) + 0.0007 * st(0.7985, 0.797, z), 0)
    # yoke seam across the back and chest gathers
    bk = (x < -0.02) & (ay < 0.17)
    d = z - 1.405 - 0.012 * np.cos(y * 9)
    h += np.where(bk, 0.0008 * groove(d, 0.0015) + stitch(d + 0.005, y), 0)
    c *= 1 - 0.12 * np.where(bk, np.exp(-((d / 0.002) ** 2)), 0)
    cr = crumple(p, 0.034, 1)
    h += 0.00085 * cr * (0.55 + 0.45 * noise(p, 0.13, 9))
    c *= 1 + 0.05 * noise(p, 0.09, 11) + 0.045 * noise(p, 0.02, 12) + 0.03 * (cr - 0.3)
    return h, c, np.full(len(p), 0.93), np.ones(len(p))


def quilted(p, u, v, w, seed):
    """padding stitched through in rows `w` metres apart: u across the rows, v along them. Between two rows the cotton
    wadding stands up; at a row the cloth is drawn in, and small creases run off it to each side"""
    k = u / w
    d = (k - np.round(k)) * w
    row = np.round(k)
    a = np.abs(d) / (w / 2)
    fat = 0.75 + 0.25 * noise(np.stack([row * 0.31, v, 0 * v], 1), 0.09, seed)  # (wadding lies in lumps)
    puff = np.sqrt(np.clip(1 - (1 - a) ** 2.6, 0, 1))
    h = 0.0075 * fat * puff
    q = np.stack([row * 0.7 + np.sign(d) * 0.21, v + 0.25 * np.abs(d) * np.sign(noise(p, 0.05, seed + 1)), 0 * v], 1)
    pull = np.abs(noise(q, 0.0105, seed + 2)) + 0.5 * np.abs(noise(q, 0.0055, seed + 3))
    h -= 0.0017 * pull * np.exp(-(((np.abs(d) - 0.004) / 0.0105) ** 2))
    h += stitch(d, v, w=0.0013, pitch=0.0085)
    c = (0.86 + 0.16 * puff) * (1 - 0.26 * np.exp(-((d / 0.0030) ** 2))) + 0.05 * noise(q, 0.02, seed + 4)
    return h, c


def girth(x, y, cx, rx, ry):
    """metres round an oval, from straight behind"""
    t = np.linspace(-np.pi, np.pi, 721)
    far = np.r_[0, np.cumsum(np.hypot(np.diff(rx * np.cos(t)), np.diff(ry * np.sin(t))))]
    return np.interp(np.arctan2(y / ry, (x - cx) / rx), t, far)


def padded_jacket(p, man, cut):
    """a quilted jacket: rows of stitches down his body and along each sleeve, its front edge and buttons, hem and cuffs"""
    H, w = man.head, cut['quilt']
    x, y, z = p.T
    ay = np.abs(y)
    sh, el, wr = (H[man.names.index(k + '_l')] for k in ('upperarm', 'lowerarm', 'hand'))
    m = np.stack([x, np.where(y * sh[1] > 0, y, -y), z], 1)
    a = (wr - sh) / np.linalg.norm(wr - sh)
    s = (m - sh) @ a
    # each sleeve
    th = np.arctan2(m[:, 0] - sh[0] - s * a[0], m[:, 2] - sh[2] - s * a[2])
    h1, c1 = quilted(p, th * 8 * w / (2 * np.pi), s, w, 301)
    # his body: a whole number of rows, one of them down the middle of his back
    u = girth(x, y, 0.012, 0.118, 0.172)
    all_round = girth(np.array([-1.0]), np.array([1e-9]), 0.012, 0.118, 0.172)[0]
    h0, c0 = quilted(p, u, z, all_round / np.round(all_round / w), 311)
    r = np.linalg.norm(m - sh - s[:, None] * a, axis=1)
    edge = np.stack([s - 0.012, ay - 0.140, 0.108 - r])  # (over his shoulder, down before his arm, and round under it)
    seam = -0.013 * np.log(np.exp(np.clip(-edge / 0.013, -40, 40)).sum(0))
    on = z > 1.15
    k = np.where(on, st(-0.0015, 0.0015, seam), ay > 0.28)
    h, c = h0 * (1 - k) + h1 * k, c0 * (1 - k) + c1 * k
    g = np.where(on, np.exp(-((seam / 0.0024) ** 2)), 0)
    h, c = h - 0.0035 * g, c * (1 - 0.30 * g)
    # the front: his left side laid over the right, stitched flat along its edge, buttons through it
    f = (x > 0.02) & (z < cut['neck'] - 0.01) & (ay < 0.10)
    d = y - 0.020
    flat = np.where(f, st(0.030, 0.022, np.abs(y - 0.001)), 0)
    h = h * (1 - 0.72 * flat)
    h += np.where(f, 0.0034 * st(0.0010, -0.0010, d) * st(-0.075, -0.045, y) + stitch(d + 0.0065, z), 0)
    c *= 1 - 0.34 * np.where(f, np.exp(-(((d - 0.0012) / 0.0018) ** 2)), 0)
    # its hem and the ends of its sleeves are bound
    e = z - cut['hem'] - 0.024
    hem = st(0.0010, -0.0010, e)
    h = h * (1 - 0.8 * hem) + 0.0022 * hem
    c *= 1 - 0.25 * np.exp(-((e / 0.0020) ** 2))
    cr = crumple(p, 0.045, 1)
    h += 0.0010 * cr * (0.55 + 0.45 * noise(p, 0.13, 9))
    c *= 1 + 0.08 * noise(p, 0.10, 11) + 0.05 * noise(p, 0.02, 12) + 0.04 * (cr - 0.3)
    return h, c, np.full(len(p), 0.95), np.ones(len(p))


def padded_trousers(p, man, cut):
    """quilted down the leg, a plain patch sewn over each knee"""
    H, w = man.head, cut['quilt']
    x, y, z = p.T
    hip, kn = H[man.names.index('thigh_r')], H[man.names.index('calf_r')]
    f = np.clip((z - kn[2]) / (hip[2] - kn[2]), 0, 1)
    v = x - (kn[0] * (1 - f) + hip[0] * f)
    th = np.arctan2(np.abs(y) - (np.abs(kn[1]) * (1 - f) + np.abs(hip[1]) * f), v)
    h, c = quilted(p, th * 11 * w / (2 * np.pi), z, w, 321 + (y > 0).mean())
    d = th * 0.078
    q = np.minimum(np.minimum(0.070 - np.abs(d), kn[2] + 0.120 - z), z - kn[2] + 0.125)
    on = v > -0.01
    k = np.where(on, st(-0.0010, 0.0014, q), 0)
    h = h * (1 - 0.75 * k) + 0.0040 * k + np.where(on, stitch(q - 0.005, z + d), 0)
    c = (c * (1 - k) + k) * (1 - 0.28 * np.where(on, np.exp(-(((q + 0.0008) / 0.0018) ** 2)), 0)) * (1 - 0.06 * k)
    cr = crumple(p, 0.045, 31)
    h += 0.0011 * cr * (0.55 + 0.45 * noise(p, 0.14, 39))
    c *= 1 + 0.08 * noise(p, 0.1, 41) + 0.05 * noise(p, 0.02, 42) + 0.04 * (cr - 0.3)
    return h, c, np.full(len(p), 0.95), np.ones(len(p))


def felt_boots(p, man):
    """pressed whole from felt: no seam, a few soft folds where the shaft meets the foot, wet and dark at the bottom"""
    z = p[:, 2]
    x = p[:, 0] - man.head[man.names.index('foot_r')][0]
    fluff = fbm(p, 0.0045, 3, 331)
    bend = st(0.06, 0.12, z) * st(0.26, 0.16, z)
    fold = np.clip(1 - np.abs(noise(p * [0.5, 0.5, 1.6], 0.045, 333)) * 2.4, 0, 1) ** 2
    h = 0.0004 * fluff + 0.0030 * noise(p, 0.045, 334) - 0.0045 * fold * bend + 0.0008 * crumple(p, 0.05, 335)
    c = 1 + 0.10 * fbm(p, 0.03, 3, 336) + 0.09 * fluff - 0.22 * fold * bend
    wet = st(0.115, 0.045, z + 0.025 * noise(p, 0.04, 337) - 0.02 * st(0.05, 0.12, x))
    top = st(0.004, 0.0, np.abs(z - 0.437) - 0.004)
    return h - 0.0012 * top, c * (1 - 0.38 * wet), 0.97 - 0.25 * wet, np.full(len(p), 0.10)


def fur(p, man, n):
    """short matted pile: strands lying down and a little across, clumped by wet"""
    q = p + 0.010 * np.stack([noise(p, 0.022, 341), noise(p, 0.022, 342), 0 * p[:, 2]], 1)
    a = noise(q * [1, 1, 0.20], 0.0017, 343) + 0.7 * noise(q * [1, 1, 0.24], 0.0032, 344)
    b = fbm(q * [1, 1, 0.55], 0.013, 3, 345)
    h = 0.0011 * a + 0.0030 * b
    c = 1 + 0.20 * a + 0.26 * b
    return h, np.clip(c, 0.35, 1.7), np.full(len(p), 0.97), np.zeros(len(p))


def jacket(p, z, y, x, ay, h, c, cut):
    """the rest of a tunic, jacket or blouse as its army cuts it: front edge, hem, back"""
    f = (x > 0.02) & (z < cut['neck'] - 0.02)
    d = y - 0.017
    h += np.where(f, 0.0016 * st(0.0007, -0.0007, d) * st(-0.050, -0.030, y) + stitch(d + 0.0055, z), 0)
    c *= 1 - 0.24 * np.where(f, np.exp(-(((d - 0.0008) / 0.0013) ** 2)), 0)
    for b in cut['front']:  # buttonholes, across
        e = np.where(f, np.exp(-(((z - b) / 0.0009) ** 2)) * st(0.0125, 0.0115, np.abs(y - 0.004)), 0)
        h -= 0.0006 * e
        c *= 1 - 0.25 * e
    if cut['blouse']:
        e = 1.030
        h += np.where(z < e + 0.004, 0.0012 * st(e + 0.0008, e - 0.0008, z), 0) + stitch(z - e + 0.004, np.arctan2(y, x) * 0.17)
        c *= 1 - 0.2 * np.exp(-(((z - e - 0.001) / 0.0014) ** 2))
    else:
        e = cut['hem']
        h += np.where(z < e + 0.05, stitch(z - e - 0.020, np.arctan2(y, x) * 0.2) + 0.0007 * st(e + 0.0215, e + 0.020, z), 0)
    if cut.get('slash'):  # slanted pocket mouths
        q = np.where((x > 0.0) & (z > 1.10) & (z < 1.26), 1, 0)
        v = (ay - 0.108) * 0.80 + (z - 1.175) * 0.60
        u = -(ay - 0.108) * 0.60 + (z - 1.175) * 0.80
        e = q * (np.abs(u) < 0.062)
        h += e * (0.0016 * st(0.0105, 0.0095, np.abs(v)) + stitch(np.abs(v) - 0.0078, u))
        c *= 1 - 0.22 * e * np.exp(-(((np.abs(v) - 0.0108) / 0.0012) ** 2))
    bk = (x < -0.02) & (ay < 0.17)
    d = z - 1.405 - 0.010 * np.cos(y * 9) if cut.get('yoke') else np.where(z < 1.44, y, 9.0)
    h += np.where(bk, 0.0008 * groove(d, 0.0015) + stitch(d + 0.005, y if cut.get('yoke') else z), 0)
    c *= 1 - 0.12 * np.where(bk, np.exp(-((d / 0.002) ** 2)), 0)
    cr = crumple(p, 0.034, 1)
    h += 0.00085 * cr * (0.55 + 0.45 * noise(p, 0.13, 9))
    c *= 1 + 0.05 * noise(p, 0.09, 11) + 0.045 * noise(p, 0.02, 12) + 0.03 * (cr - 0.3)
    return h, c, np.full(len(p), 0.93), np.ones(len(p))


def jumper(p, z, y, x, ay, h, c, cut):
    """the rest of what goes on over his head: knitted, with a rib round its hem, or woven, with a hem"""
    round_him = np.arctan2(y, x) * 0.17
    e = z - cut['hem']
    if cut['knit']:
        rib = st(0.056, 0.052, e)
        h += rib * 0.0009 * np.cos(round_him * 2 * np.pi / 0.0065) + 0.0006 * groove(e - 0.055, 0.002)
        c *= 1 - 0.10 * rib * (0.5 - 0.5 * np.cos(round_him * 2 * np.pi / 0.0065))
        # its rows of stitches, and the balls that rubbing leaves
        h += 0.00016 * np.cos(z * 2 * np.pi / 0.0042) * (1 - rib) + 0.00030 * np.clip(noise(p, 0.005, 14) - 0.35, 0, 1)
    else:
        h += stitch(e - 0.022, round_him) + 0.0007 * st(0.0235, 0.022, e)
        c *= 1 - 0.14 * np.exp(-(((e - 0.0235) / 0.0014) ** 2))
    cr = crumple(p, 0.042 if cut['knit'] else 0.034, 1)
    h += (0.0005 if cut['knit'] else 0.00085) * cr * (0.55 + 0.45 * noise(p, 0.13, 9))
    c *= 1 + 0.05 * noise(p, 0.09, 11) + 0.045 * noise(p, 0.02, 12) + 0.03 * (cr - 0.3)
    return h, c, np.full(len(p), 0.96 if cut['knit'] else 0.93), np.full(len(p), 0.45 if cut['knit'] else 1.0)


def life_jacket(p, man, cut):
    """its cotton cover: drawn together in small pleats along every seam, slack over the filling, taped round the edge"""
    import sailors

    e, _, seam = sailors.jacket_of(cut['vest'], p)
    near = st(0.0, 0.9, seam)
    pleat = noise(p, 0.0075, 131) + 0.5 * noise(p, 0.004, 132)
    cr = crumple(p, 0.026, 133)
    h = 0.0011 * near * pleat + 0.0008 * cr * (1 - 0.5 * near) - 0.0010 * st(0.80, 0.98, seam)
    edge = np.abs(e - 0.007)
    h += 0.0008 * st(0.0070, 0.0062, edge) + stitch(edge - 0.0055, p[:, 2] + p[:, 1])
    c = 1 - 0.20 * st(0.55, 1.0, seam) - 0.10 * np.exp(-(((edge - 0.0070) / 0.0012) ** 2))
    c *= 1 + 0.06 * noise(p, 0.07, 134) + 0.05 * noise(p, 0.018, 135) + 0.04 * (cr - 0.3)
    return h, c, np.full(len(p), 0.93), np.full(len(p), 0.95)


def pocket(p, flap):
    """a sewn-on pocket or its flap: p in its own measures (across, down, 0), its half width and length at x, y, z of the last column"""
    u, v, k = p.T
    w = np.floor(k) * 0.001
    l = k - np.floor(k)
    e = np.minimum(w - np.abs(u), l - v if not flap else l - v)
    h = stitch(e - 0.0042, u + v) + (stitch(v - 0.0042, u) if flap else 0)
    q = np.stack([u, v, 0 * u], 1)
    cr = crumple(q, 0.03, 88)
    c = 1 - 0.14 * np.exp(-((e / 0.0018) ** 2))
    h += 0.0007 * cr * (0.5 + 0.5 * noise(q, 0.05, 89))
    return h, c * (1 + 0.05 * noise(q, 0.05, 90) + 0.03 * (cr - 0.3)), np.full(len(p), 0.93), np.ones(len(p))


def around(p, man):
    """(how far out from his own shin's middle: angle, height, which side): 0 ahead, 90 his outer side"""
    H = man.head
    k, a = H[man.names.index('calf_r')], H[man.names.index('foot_r')]
    z = p[:, 2]
    f = np.clip((k[2] - z) / (k[2] - a[2]), -0.2, 1.1)
    cx = k[0] * (1 - f) + a[0] * f - 0.012 * np.sin(np.pi * np.clip(f, 0, 1))
    cy = np.abs(k[1]) * (1 - f) + np.abs(a[1]) * f
    return np.arctan2(np.abs(p[:, 1]) - cy, p[:, 0] - cx), z, np.sign(p[:, 1])


def gaiters(p, man, cut):
    th, z, sd = around(p, man)
    h = np.zeros(len(p))
    c = np.ones(len(p))
    r = 0.055
    if cut['leg'] == 'puttees':
        # wound up from the ankle, each turn over the one below
        q = (z + 0.010 * np.sin(th + 0.6) - 0.0062 * th * 1.0) / 0.039
        k = np.floor(q)
        f = q - k
        h = 0.0022 * (1 - f) - 0.0010 * np.exp(-((f / 0.05) ** 2))
        c = (1 - 0.30 * np.exp(-((f / 0.055) ** 2))) * (1 - 0.10 * np.exp(-(((1 - f) / 0.05) ** 2)))
        q2 = np.stack([p[:, 0], p[:, 1], z * 1.0], 1)
        w = noise(q2, 0.0035, 121)
        h += 0.00012 * w + 0.0006 * crumple(q2, 0.022, 122) * 0.6
        c *= 1 + 0.06 * noise(q2, 0.03, 123) + 0.05 * noise(np.stack([k, th * 0, k], 1), 0.7, 124)
        e = np.abs(z - cut['leg_top'] - 0.004)
        h += 0.0010 * st(0.0075, 0.0065, e)
        return h, c, np.full(len(p), 0.95), np.full(len(p), 0.75)
    out = np.pi / 2
    d = np.angle(np.exp(1j * (th - out))) * r
    cr = crumple(p, 0.026, 126)
    h += 0.0007 * cr
    c *= 1 + 0.05 * noise(p, 0.04, 127) + 0.03 * (cr - 0.3)
    if cut['leg'] == 'leggings':
        # laced up the outer side, round hooks
        e = d + 0.012
        h += 0.0016 * st(0.0008, -0.0008, e) * (np.abs(d) < 0.05) + np.where(np.abs(d) < 0.05, stitch(e + 0.006, z), 0)
        c *= 1 - 0.28 * np.exp(-(((e - 0.0008) / 0.0014) ** 2))
        y = ((z / 0.026) % 1 - 0.5) * 0.026
        for s in (-1, 1):
            t = np.exp(-((((d + 0.012 - s * 0.011) / 0.0032) ** 2 + (y / 0.0032) ** 2) ** 2))
            h += 0.0018 * t
            c *= 1 - 0.45 * t
        lace = np.exp(-(((y - (d + 0.012) * 0.55) / 0.0016) ** 2)) * st(0.0125, 0.0115, np.abs(d + 0.012))
        h += 0.0013 * lace
        c *= 1 + 0.35 * lace
        for e in (z - cut['leg_top'] - 0.006, z - 0.112):
            h += stitch(e, d)
        return h, c, np.full(len(p), 0.93), np.full(len(p), 0.9)
    # short anklets: two straps and buckles outside, a leather patch inside
    for e in (0.135, 0.195):
        s = np.exp(-(((z - e) / 0.0085) ** 8))
        h += 0.0020 * s
        c *= 1 + 0.06 * s
        b = np.exp(-((((d - 0.004) / 0.012) ** 2) ** 4)) * np.exp(-((((z - e) / 0.012) ** 2) ** 4))
        i = np.exp(-((((d - 0.004) / 0.008) ** 2) ** 4)) * np.exp(-((((z - e) / 0.0085) ** 2) ** 4))
        k = np.clip(b - i, 0, 1)
        h += 0.0020 * k
        c *= 1 - 0.55 * k
    e = d
    h += 0.0012 * st(0.0008, -0.0008, e) * (np.abs(d) < 0.04)
    c *= 1 - 0.2 * np.exp(-((e / 0.0015) ** 2)) * (np.abs(d) < 0.04)
    q = st(0.030, 0.026, np.abs(np.angle(np.exp(1j * (th + np.pi / 2))) * r))
    h += 0.0008 * q
    c *= 1 - 0.30 * q
    return h, c, np.full(len(p), 0.93), 1 - 0.8 * q


def shoes(p, man, cut):
    """an ankle boot: toe cap, laces up its front, a back stay"""
    H = man.head
    x, y, z = p.T
    an = H[man.names.index('foot_r')]
    s = np.abs(y) - np.abs(an[1])
    v = x - an[0]
    c = np.ones(len(p))
    h = np.zeros(len(p))
    peb = noise(p, 0.0030, 2) + 0.6 * noise(p, 0.0018, 3)
    h += 0.00009 * peb
    t = v - 0.118 + 0.35 * s**2 / 0.04
    h += 0.0011 * st(-0.0007, 0.0007, t) + stitch(t - 0.004, s) + stitch(t - 0.007, s)
    c *= 1 - 0.22 * np.exp(-((t / 0.0016) ** 2))
    on = (z > 0.062) & (v < 0.105) & (v > -0.02)
    w = np.abs(s - 0.10 * v + 0.004)
    e = w - 0.0125
    h += np.where(on, 0.0014 * st(-0.0007, 0.0007, e) + stitch(e - 0.004, z + v), 0)
    c *= 1 - 0.25 * np.where(on, np.exp(-((e / 0.0015) ** 2)), 0)
    a = z * 0.75 - v * 0.75
    y2 = ((a / 0.0125) % 1 - 0.5) * 0.0125
    l = np.where(on & (w < 0.017), np.exp(-(((y2) / 0.0019) ** 2)), 0)
    h += 0.0018 * l
    c *= 1 - 0.35 * l * st(0.017, 0.013, w)
    d = np.where(v < 0, s, 1)
    h += np.where(
        z > 0.05, 0.0010 * np.exp(-((d / 0.006) ** 2)) - 0.0008 * np.exp(-(((np.abs(d) - 0.0085) / 0.0014) ** 2)), 0
    ) * (v < 0)
    cr = crumple(p * [1, 1, 1.5], 0.018, 51)
    h += 0.0005 * cr * st(-0.0, 0.05, v) * st(0.11, 0.07, v)
    c *= 1 + 0.10 * noise(p, 0.03, 52) + 0.08 * (cr - 0.25)
    return h, c, np.clip(0.58 + 0.12 * noise(p, 0.03, 53) - 0.08 * cr, 0.38, 0.95), np.zeros(len(p))


def trousers(p, man, cut=None):
    H = man.head
    x, y, z = p.T
    h = np.zeros(len(p))
    c = np.ones(len(p))
    hip = H[man.names.index('thigh_r')]
    kn = H[man.names.index('calf_r')]
    f = np.clip((z - kn[2]) / (hip[2] - kn[2]), 0, 1)
    cy = np.abs(kn[1]) * (1 - f) + np.abs(hip[1]) * f
    cx = kn[0] * (1 - f) + hip[0] * f
    u = np.abs(y) - cy
    v = x - cx
    th = np.arctan2(u, v)  # 0 front, +90 outer, -90 inner
    r = np.hypot(u, v)
    for a in (np.pi / 2, -np.pi / 2):
        d = np.angle(np.exp(1j * (th - a))) * r
        g = np.exp(-((d / 0.012) ** 2))
        h += 0.0010 * groove(d, 0.0016) + stitch(d - 0.005, z) + g * 0.0010 * noise(p, 0.012, 4)
        c *= 1 - 0.17 * np.exp(-((d / 0.0022) ** 2))
    # knee patch: five sided, sewn on
    if cut is not None:
        cr = crumple(p, 0.036, 31)
        h += 0.0009 * cr * (0.55 + 0.45 * noise(p, 0.14, 39))
        c *= 1 + 0.05 * noise(p, 0.1, 41) + 0.045 * noise(p, 0.02, 42) + 0.03 * (cr - 0.3)
        if cut['sea']:  # pockets sewn on before and behind, and a deep hem
            front = v > -0.01
            wide, deep = np.abs(th * r - 0.020) - 0.075, np.abs(z - 0.900) - 0.088
            wide = np.where(front, wide, np.abs(np.angle(np.exp(1j * (th - np.pi))) * r + 0.005) - 0.070)
            q = np.maximum(wide, np.where(front, deep, np.abs(z - 0.895) - 0.075))
            h += 0.0008 * st(0.0008, -0.0008, q) + stitch(q + 0.004, z + th * r) + stitch(q + 0.009, z + th * r)
            c *= 1 - 0.18 * np.exp(-(((q - 0.0006) / 0.0014) ** 2))
            e = z - cut['leg_top'] - 0.030
            h += stitch(e, th * r) + 0.0007 * st(0.0015, 0.0, e)
            c *= 1 - 0.12 * np.exp(-(((e - 0.0015) / 0.0014) ** 2))
        return h, c, np.full(len(p), 0.94), np.ones(len(p))
    d = th * r
    w = 0.062 * (1 - 0.0 * z)
    top = kn[2] + 0.135 - np.abs(d) * 0.55
    bot = kn[2] - 0.10
    q = np.minimum(np.minimum(w - np.abs(d), top - z), z - bot)
    on = v > -0.01
    h += np.where(on, 0.0013 * st(-0.0008, 0.0012, q) + stitch(q - 0.0042, z + d), 0)
    c *= 1 - 0.15 * np.where(on, np.exp(-(((q + 0.0006) / 0.0014) ** 2)), 0)
    c *= 1 - 0.05 * np.where(on, st(0, 0.01, q), 0)
    cr = crumple(p, 0.036, 31)
    h += 0.0009 * cr * (0.55 + 0.45 * noise(p, 0.14, 39))
    c *= 1 + 0.05 * noise(p, 0.1, 41) + 0.045 * noise(p, 0.02, 42) + 0.03 * (cr - 0.3)
    return h, c, np.full(len(p), 0.94), np.ones(len(p))


def boots(p, man, cut=None):
    if cut is not None and cut['leg'] != 'boots':
        return shoes(p, man, cut)
    H = man.head
    x, y, z = p.T
    an = H[man.names.index('foot_r')]
    s = np.abs(y) - np.abs(an[1])
    v = x - an[0]
    c = np.ones(len(p))
    h = np.zeros(len(p))
    sh = st(0.135, 0.165, z)
    peb = noise(p, 0.0032, 2) + 0.6 * noise(p, 0.0019, 3)
    h += 0.00016 * peb * sh + 0.00006 * peb * (1 - sh)
    d = np.where(v < -0.0, s, 1)
    h += np.where(
        z > 0.05, 0.0010 * np.exp(-((d / 0.006) ** 2)) - 0.0009 * np.exp(-(((np.abs(d) - 0.0085) / 0.0014) ** 2)), 0
    ) * (
        v < 0
    )  # back stay
    q = z - (0.150 - 0.055 * st(-0.02, 0.10, v) + 0.00 * s)
    h += 0.0011 * st(0.0008, -0.0008, q) + stitch(q + 0.004, v + s)
    c *= 1 - 0.25 * np.exp(-((q / 0.0016) ** 2))  # vamp laid over the shaft
    cr = crumple(p * [1, 1, 1.5], 0.022, 51)
    h += 0.0005 * cr * st(0.24, 0.14, z)
    c *= 1 + 0.10 * noise(p, 0.03, 52) + 0.10 * (cr - 0.25) * st(0.26, 0.14, z)
    r = 0.62 + 0.16 * sh + 0.10 * noise(p, 0.03, 53) - 0.10 * cr * st(0.24, 0.14, z)
    return h, c, np.clip(r, 0.4, 0.95), np.zeros(len(p))


def canvas(p, man, n):
    h = 0.0005 * crumple(p, 0.03, 61) + 0.0004 * noise(p, 0.012, 62)
    return h, 1 + 0.07 * noise(p, 0.03, 63) + 0.05 * noise(p, 0.008, 64), np.full(len(p), 0.92), np.full(len(p), 0.9)


def wool(p, man, n):
    q = fbm(p, 0.004, 2, 71)
    return (
        0.00035 * q + 0.0013 * crumple(p, 0.05, 72),
        1 + 0.10 * fbm(p, 0.02, 3, 73) + 0.07 * q,
        np.full(len(p), 0.98),
        np.full(len(p), 0.55),
    )


def wood(p, man, n):
    g = noise(p * [0.09, 1, 1], 0.0024, 81) + 0.6 * noise(p * [0.05, 1, 1], 0.0045, 82)
    b = noise(p * [0.12, 1, 1], 0.02, 83)
    w = st(0.35, 0.8, fbm(p, 0.05, 2, 85))
    return 0.00007 * g, 1 + 0.17 * g * 0.6 + 0.13 * b + 0.10 * w, 0.55 + 0.10 * g + 0.12 * w, np.zeros(len(p))


def steel(p, man, n):
    b = fbm(p, 0.012, 3, 91)
    return 0.00004 * noise(p, 0.0025, 92), 1 + 0.12 * b, 0.42 + 0.13 * b, np.zeros(len(p))


def leather(p, man, n):
    q = noise(p, 0.0035, 95) + 0.5 * noise(p, 0.002, 96)
    cr = crumple(p, 0.018, 97)
    return (
        0.00012 * q + 0.00022 * cr,
        1 + 0.12 * fbm(p, 0.02, 2, 98) + 0.12 * (cr - 0.3),
        0.60 + 0.12 * noise(p, 0.02, 99),
        np.zeros(len(p)),
    )


def helmet(p, man, n):
    q = noise(p, 0.0022, 101)
    d = np.clip(noise(p, 0.045, 102) - 0.45, 0, 1)
    z = p[:, 2]
    rim = st(z.min() + 0.035, z.min() + 0.004, z)
    sc = st(0.70, 0.80, noise(p, 0.007, 103) + 0.5 * noise(p, 0.0028, 104) + 0.42 * rim - 0.10)
    return (
        0.00005 * q - 0.0018 * d - 0.00010 * sc,
        1 + 0.10 * fbm(p, 0.04, 3, 105) - 0.30 * sc,
        0.66 + 0.10 * fbm(p, 0.03, 2, 106) - 0.12 * sc,
        np.zeros(len(p)),
    )


def skin(p, man, n):
    x, y, z = p.T
    h = 0.00010 * noise(p, 0.0016, 111) + 0.00008 * noise(p, 0.0009, 112)
    c = 1 + 0.05 * fbm(p, 0.012, 2, 113)
    return h, c, 0.60 + 0.08 * noise(p, 0.01, 114), np.zeros(len(p))


# how much of his skin's brightness his hair keeps in the picture; its own colour, a man at a time, is his face's tint
# (faces.py). The picture alone once made it a tenth: with the tint on top every man's hair was as black as coal.
HAIR_KEEPS = 0.5


def hair(p, man):
    """short back and sides, brows and a day's beard: how much hair covers each place of his head. An army barber's cut:
    clipped to the skin at the nape and over the ears, full only where a cap sits"""
    x, y, z = p.T
    o = man.head[man.names.index('head')]
    x = x - (o[0] - 0.047) * 1.0
    line = np.interp(
        x,
        [-0.06, -0.02, 0.024, 0.029, 0.063, 0.066, 0.074, 0.088, 0.094],
        [1.568, 1.574, 1.588, 1.650, 1.650, 1.630, 1.632, 1.690, 1.714],
    )
    q = z - line + 0.0035 * noise(p, 0.008, 131) + 0.0020 * noise(p, 0.003, 132)
    low = st(0.0, 0.062, z - np.interp(x, [-0.06, -0.02, 0.03, 0.075], [1.566, 1.572, 1.610, 1.632]))
    ear = (np.abs(y) > 0.0735) & (x > 0.026) & (x < 0.070) & (z < 1.652)
    k = st(-0.002, 0.010, q) * (0.34 + 0.66 * low) * ~ear
    b = np.abs(y)
    a = (
        st(
            0.0055,
            0.0025,
            np.abs(z - 1.6625 - 0.0035 * (1 - ((b - 0.032) / 0.020) ** 2) + 0.004 * np.clip((b - 0.045) / 0.01, 0, 1)),
        )
        * st(0.012, 0.017, b)
        * st(0.054, 0.046, b)
        * (x > 0.105)
        * (0.8 + 0.4 * noise(p * [1, 1, 0.4], 0.004, 133))
    )
    beard = st(1.590, 1.572, z) * st(0.050, 0.068, x) * st(1.500, 1.520, z) * 0.16 * (1 + 0.5 * noise(p, 0.004, 134))
    return np.clip(k, 0, 1), np.clip(a, 0, 1), beard


def face(p, man, n):
    h, c, r, w = skin(p, man, n)
    k, b, s = hair(p, man)
    st_ = noise(p * [1, 1, 0.22], 0.0016, 135) + 0.6 * noise(p * [1, 1, 0.3], 0.0030, 136)
    h = h + k * (0.0009 + 0.00035 * st_) + b * 0.0004
    c = c * (1 - k + k * HAIR_KEEPS * (0.76 + 0.30 * st_)) * (1 - 0.72 * b) * (1 - s)
    return h, np.maximum(c, 0.02), r * (1 - k) + 0.78 * k, w


def detail(kind, name, p, n, man, cut=None):
    if cut is not None and cut['quilt']:
        if name in ('tunic', 'trousers'):
            return (padded_jacket if name == 'tunic' else padded_trousers)(p, man, cut)
        if name == 'collar':  # rows of stitches round it
            h, c = quilted(p, p[:, 2] + 0.17 * p[:, 0], np.arctan2(p[:, 1], p[:, 0]) * 0.07, 0.020, 351)
            return h * 0.5, c, np.full(len(p), 0.95), np.ones(len(p))
    if name == 'boots' and cut is not None and cut['felt']:
        return felt_boots(p, man)
    if name in ('tunic', 'trousers', 'boots'):
        return globals()[name](p, man, cut)
    if name == 'gaiters':
        return gaiters(p, man, cut)
    if name == 'vest':
        return life_jacket(p, man, cut)
    if name.startswith(('pocket', 'map_pocket')):
        return pocket(p, False)
    if name.startswith(('flap', 'map_flap')):
        return pocket(p, True)
    if name.startswith(('collar', 'cuff')):
        h, c, r, w = canvas(p, man, n)
        return h * 0.6, c, r, np.ones(len(p))
    if name.startswith('board'):
        h, c, r, w = canvas(p, man, n)
        return h * 0.3, c, r, w
    return dict(
        canvas=canvas,
        wool=wool,
        felt=wool,
        fur=fur,
        wood=wood,
        steel=steel,
        leather=leather,
        sole=leather,
        helmet=helmet,
        skin=skin,
        face=face,
        kirza=leather,
        cloth=canvas,
        board=canvas,
    ).get(kind, canvas)(p, man, n)


# ---- what the war leaves on him
def wear(kind, name, p, n, ao, cav, cut=None):
    """(bleach, dirt) a place: how far sun and rubbing have paled him, and how much soil lies on him"""
    x, y, z = p.T
    up = np.clip(n[:, 2], 0, 1)
    a = fbm(p, 0.10, 3, 201)
    b = fbm(p, 0.028, 3, 202)
    c = noise(p, 0.007, 203)
    b = b * (0.55 if kind == 'kirza' else 1.0)
    f = np.zeros(len(p))
    mu = np.zeros(len(p))
    if kind in ('cloth', 'board', 'canvas', 'felt', 'wool', 'fur', 'kapok'):
        f = np.clip(0.40 + 0.55 * up * st(1.15, 1.45, z) + 0.22 * a + 0.9 * (cav - 0.82), 0, 1)
    if kind in ('kirza', 'leather'):
        f = np.clip(0.10 + 0.5 * st(0.80, 0.97, cav) * (0.6 + b), 0, 1) * 0.6
    if kind == 'wood':
        f = np.clip(0.1 + 0.5 * b, 0, 1) * 0.5
    if kind == 'steel':
        f = np.clip(0.15 + 0.7 * b, 0, 1) * 0.5
    if kind == 'helmet':
        f = np.clip(0.25 + 0.5 * up + 0.3 * b, 0, 1)
    if kind not in ('face', 'flat', 'skin'):
        knee = np.exp(-(((z - 0.50) / 0.075) ** 2)) * st(-0.0, 0.08, x) * 0.62
        seat = np.exp(-(((z - 0.86) / 0.10) ** 2)) * st(0.02, -0.10, x) * 0.30
        low = st(0.40, 0.0, z) * 0.95 + st(0.80, 0.30, z) * 0.22
        mu = (
            (low + (knee + seat) * (name == 'trousers') + 0.13)
            * (0.80 + 0.9 * b + 0.35 * a + 0.25 * c)
            * (st(0.97, 0.6, cav) * 0.5 + 0.65)
        )
        if cut is not None and cut['sea']:  # grease where he wipes his hands and leans, salt and damp at his feet
            wiped = np.exp(-(((z - 0.80) / 0.13) ** 2)) * st(-0.02, 0.06, x) * 0.75 * (name == 'trousers')
            leant = np.exp(-(((z - 1.20) / 0.12) ** 2)) * st(0.02, 0.10, x) * 0.45
            mu = (wiped + leant + knee * 0.8 + st(0.22, 0.02, z) * 0.30 + 0.10) * np.clip(0.45 + 1.7 * b + 0.8 * a, 0, 1.6)
        if kind in ('wood', 'steel'):
            mu = np.clip(0.07 + 0.10 * b + 0.25 * st(0.95, 0.7, cav), 0, 0.4)
        if kind == 'helmet':
            mu = 0.13 + 0.16 * up * (0.6 + b) + 0.10 * c
    if kind == 'skin':
        mu = np.clip(0.16 + 0.2 * b + 0.4 * st(0.95, 0.7, cav), 0, 0.5)
    if kind == 'face':
        mu = np.clip(0.05 + 0.10 * b + 0.18 * st(0.9, 0.6, cav), 0, 0.3)
    return np.clip(f, 0, 1), np.clip(mu, 0, 0.95)
