"""The ground the men are drawn on, and the grade of the picture"""

import numpy as np
from PIL import Image

from scene import mesh


def field(seed=4, near=1200, wide=30, deep=45, back=-4, clear=()):
    r = np.random.default_rng(seed)
    n = 1024
    f = np.fft.fftfreq(n) * n
    k = np.hypot(*np.meshgrid(f, f))
    q = lambda s, w: (lambda a: a / a.std())(
        np.fft.ifft2(np.fft.fft2(r.normal(size=(n, n))) * np.exp(-(((k - s) / w) ** 2))).real
    )
    a = q(0, 7) * 0.5 + q(12, 12) * 0.4 + q(60, 50) * 0.45 + q(200, 140) * 0.4
    im = np.clip(np.array([0.700, 0.655, 0.520]) + a[..., None] * np.array([0.030, 0.032, 0.036]), 0, 1)
    Image.fromarray((im * 255).astype('u1')).save('ground.png', compress_level=1)
    p = np.array([[-20, -120, 0], [260, -120, 0], [260, 120, 0], [-20, 120, 0.0]])
    G = mesh(
        p,
        np.array([[0, 1, 2], [0, 2, 3]]),
        np.tile([0, 0, 1.0], (4, 1)),
        None,
        p[:, :2] / 6.0,
        order=[0, 2, 1],
        map='/ground.png',
        cast=False,
    )
    P = []
    T_ = []
    C = []
    N_ = []
    k = 0
    x = back + (deep - back) * r.random(near) ** 1.5
    y = (r.random(near) - 0.5) * wide * (0.35 + x.clip(0) / deep * 1.6)
    for a, b in zip(x, y):
        if any(np.hypot(a - c[0], b - c[1]) < 0.35 for c in clear):
            continue
        s = r.uniform(0.5, 1.25)
        hue = r.random()
        for _ in range(int(r.integers(7, 14))):
            an = r.uniform(0, 6.28)
            le = r.uniform(0.10, 0.24) * s
            w = 0.0035 * s
            d = np.array([np.cos(an), np.sin(an), 0])
            o = np.array([a, b, 0]) + d * r.uniform(0, 0.05) * s
            sd = np.array([-d[1], d[0], 0]) * w
            lean = r.uniform(0.15, 0.6)
            m1 = o + d * le * lean * 0.35 + [0, 0, le * 0.6]
            tp = o + d * le * lean + [0, 0, le]
            P += [o - sd, o + sd, m1 - sd * 0.8, m1 + sd * 0.8, tp]
            T_ += [(k, k + 1, k + 2), (k + 1, k + 3, k + 2), (k + 2, k + 3, k + 4)]
            c0 = np.array([0.40, 0.40, 0.22]) * (0.8 + 0.4 * hue)
            C += [c0 * 0.7] * 2 + [c0] * 2 + [c0 * 1.35 + 0.05]
            N_ += [[0, 0, 1.0]] * 5
            k += 5
    return [G, mesh(np.array(P), np.array(T_), np.array(N_), np.clip(np.array(C), 0, 1), double=True)]


def grade(fn, out, q=93):
    a = np.asarray(Image.open(fn).convert('RGB')).astype('f4') / 255
    g = a @ np.array([0.3, 0.59, 0.11], 'f4')
    a = g[..., None] + (a - g[..., None]) * 0.80
    Image.fromarray((np.clip(a * 0.97 + 0.02, 0, 1) * 255).astype('u1')).save(out, quality=q)
