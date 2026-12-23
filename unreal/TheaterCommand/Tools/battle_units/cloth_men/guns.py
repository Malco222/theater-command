"""Rifles made from their real measures: stock lofted from sections, metal, bands, sights and sling. x forward from the butt plate at -.052, barrel line at z 1.072, y .516"""

import numpy as np

from parts import grid_tris, slab, tube

Y, Z = 0.516, 1.072


def loft(S, seg=18, pw=2.4):
    """sections (x, top, bottom, half width) joined smoothly"""
    from scipy.interpolate import PchipInterpolator as I

    S = np.array(S, float)
    xs = np.unique(np.concatenate([S[:, 0], np.arange(S[0, 0], S[-1, 0], 0.022)]))
    T, B, W = (I(S[:, 0], S[:, k])(xs) for k in (1, 2, 3))
    a = np.arange(seg) / seg * 2 * np.pi
    c, s = np.cos(a), np.sin(a)
    se = lambda v: np.sign(v) * np.abs(v) ** (2 / pw)
    p = np.stack(
        [np.repeat(xs, seg), (Y + W[:, None] * se(c)).ravel(), ((T + B)[:, None] / 2 + (T - B)[:, None] / 2 * se(s)).ravel()], 1
    )
    n = len(xs)
    t = grid_tris(n, seg, close_v=True)
    k = len(p)
    p = np.vstack([p, [[xs[0], Y, (T[0] + B[0]) / 2], [xs[-1], Y, (T[-1] + B[-1]) / 2]]])
    t = np.vstack(
        [
            t,
            [(k, j, (j + 1) % seg) for j in range(seg)],
            [(k + 1, (n - 1) * seg + (j + 1) % seg, (n - 1) * seg + j) for j in range(seg)],
        ]
    )
    import trimesh

    m = trimesh.Trimesh(p, t, process=False)
    return p, (t if m.volume > 0 else t[:, ::-1])


def rod(x0, x1, r, z=Z, y=Y, seg=12, n=2):
    xs = np.linspace(x0, x1, n)
    r = np.broadcast_to(r, n) if np.ndim(r) == 0 else np.interp(np.linspace(0, 1, n), np.linspace(0, 1, len(r)), r)
    return tube(np.c_[xs, 0 * xs + y, 0 * xs + z], r, seg, [0, 0, 1.0])


def block(lo, hi, bev=0.0):
    import trimesh

    lo, hi = np.array(lo, float), np.array(hi, float)
    m = trimesh.creation.box(hi - lo)
    m.apply_translation((lo + hi) / 2)
    return np.array(m.vertices), np.array(m.faces)


def ring(x, ztop, zbot, hw, w=0.011, o=0.0016):
    return loft([(x, ztop + o, zbot - o, hw + o), (x + w, ztop + o, zbot - o, hw + o)], pw=2.4)


def guard(x0, x1, z0, z1, w=0.0055):
    s = np.linspace(0, 1, 13)
    x = x0 + (x1 - x0) * s
    z = z0 - (z0 - z1) * np.sin(np.pi * np.clip(s, 0, 1)) ** 0.45
    n = np.c_[np.gradient(z), 0 * s, -np.gradient(x)]
    n /= np.linalg.norm(n, axis=1, keepdims=True)
    return slab(np.c_[x, 0 * x + Y, z], np.tile([0, 1.0, 0], (13, 1)), n, w, 0.0022)


def mosin():
    """91/30: long, straight stock, magazine ahead of the guard, sling through slots"""
    o = {}
    o['stock'] = (
        8,
        *loft(
            [
                (-0.052, 1.058, 0.941, 0.0195),
                (-0.045, 1.0585, 0.940, 0.0205),
                (0.02, 1.057, 0.951, 0.0215),
                (0.09, 1.053, 0.969, 0.0208),
                (0.15, 1.049, 0.988, 0.0192),
                (0.19, 1.046, 1.0005, 0.0178),
                (0.225, 1.0465, 1.006, 0.0176),
                (0.262, 1.054, 1.0075, 0.0188),
                (0.30, 1.0635, 1.011, 0.0212),
                (0.34, 1.0665, 1.0135, 0.0225),
                (0.42, 1.0665, 1.019, 0.0225),
                (0.470, 1.068, 1.027, 0.0222),
                (0.482, 1.090, 1.030, 0.0222),
                (0.60, 1.0895, 1.037, 0.0212),
                (0.72, 1.0885, 1.0425, 0.0196),
                (0.84, 1.087, 1.047, 0.0178),
                (0.96, 1.0855, 1.0505, 0.0162),
                (1.055, 1.084, 1.053, 0.0148),
                (1.068, 1.080, 1.058, 0.012),
            ]
        ),
    )
    o['plate'] = (9, *block((-0.056, Y - 0.0185, 0.9425), (-0.0505, Y + 0.0185, 1.057)))
    o['receiver'] = (9, *rod(0.285, 0.475, 0.0158, seg=14))
    o['tang'] = (9, *block((0.215, Y - 0.007, 1.044), (0.29, Y + 0.007, 1.066)))
    o['barrel'] = (9, *rod(0.47, 1.180, [0.0098, 0.0088, 0.0082, 0.0078], seg=12, n=4))
    o['mag'] = (
        9,
        *loft(
            [
                (0.318, 1.02, 1.004, 0.0085),
                (0.330, 1.02, 0.990, 0.0098),
                (0.392, 1.02, 0.984, 0.0098),
                (0.404, 1.02, 1.006, 0.0085),
            ],
            seg=12,
            pw=5,
        ),
    )
    o['guard'] = (9, *guard(0.238, 0.322, 1.012, 0.987))
    o['trigger'] = (9, *block((0.281, Y - 0.002, 0.992), (0.286, Y + 0.002, 1.014)))
    o['rear'] = (9, *block((0.505, Y - 0.0095, 1.086), (0.590, Y + 0.0095, 1.0955)))
    o['leaf'] = (9, *block((0.512, Y - 0.0065, 1.0955), (0.594, Y + 0.0065, 1.0985)))
    o['notch'] = (9, *block((0.503, Y - 0.008, 1.094), (0.509, Y + 0.008, 1.1035)))
    o['fore'] = (9, *block((1.142, Y - 0.0065, 1.078), (1.166, Y + 0.0065, 1.0835)))
    o['hood'] = (9, *rod(1.144, 1.164, 0.0088, z=1.0925, seg=10))
    for x, t, b, w in ((0.655, 1.089, 1.040, 0.0205), (0.945, 1.0857, 1.050, 0.0164)):
        o[f'band{x}'] = (9, *ring(x, t, b, w))
    s = np.linspace(0, 1, 22)
    a, b = np.array([0.062, Y + 0.004, 0.957]), np.array([0.735, Y + 0.004, 1.036])
    m = a + (b - a) * s[:, None] - np.array([0, 0, 0.052]) * (4 * s * (1 - s))[:, None] * (1 - 0.25 * s[:, None])
    d = np.gradient(m, axis=0)
    d /= np.linalg.norm(d, axis=1, keepdims=True)
    sd = np.tile([0, 1.0, 0], (22, 1))
    tw = np.sin(s * np.pi) * 0.5
    n = np.cross(d, sd)
    sd2 = sd * np.cos(tw)[:, None] + n * np.sin(tw)[:, None]
    n2 = np.cross(d, sd2)
    o['sling'] = (6, *slab(m, sd2, n2, 0.0145, 0.0022))
    for x, z in ((0.062, 0.962), (0.735, 1.044)):
        o[f'slot{x}'] = (
            9,
            *loft(
                [
                    (x - 0.012, z + 0.006, z - 0.006, 0.0222 if x < 0.1 else 0.0200),
                    (x + 0.012, z + 0.006, z - 0.006, 0.0222 if x < 0.1 else 0.0200),
                ],
                seg=12,
            ),
        )
    return o


def mosin_bolt():
    """moves with the bolt bone: body, cocking knob, the straight handle"""
    o = {'bolt': (9, *rod(0.232, 0.300, 0.0112, seg=12)), 'cock': (9, *rod(0.214, 0.236, 0.0128, seg=12))}
    ys = np.array([Y + 0.006, Y + 0.046])
    o['handle'] = (9, *tube(np.c_[0 * ys + 0.318, ys, [Z, Z - 0.002]], [0.0062, 0.0048], 10, [0, 0, 1.0]))
    ys = np.linspace(Y + 0.043, Y + 0.063, 5)
    o['knob'] = (
        9,
        *tube(np.c_[0 * ys + 0.318, ys, 0 * ys + Z - 0.0025], [0.005, 0.0095, 0.0112, 0.0095, 0.004], 12, [0, 0, 1.0]),
    )
    return o
