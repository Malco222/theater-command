"""The other armies' rifles, from their real measures, in the frame of guns.py: x forward from the butt plate at -.052,
the barrel's line at z 1.072, y .516. rifle(kind) gives {piece: (paint, points, triangles)}; the pieces called bolt, cock,
handle and knob move with the bolt; bay_* are the fixed bayonet, sling the sling."""

import numpy as np
from guns import Y, Z, block, guard, loft, ring, rod
from parts import dome, slab, tube

WOOD, STEEL, CANVAS, LEATHER = 8, 9, 4, 12


def butt(top=1.058, low=0.938, wide=0.0205, grip=0.968, wrist=1.0465, wrist_low=1.000):
    """stock sections from the plate to behind the action, with half a pistol grip"""
    return [
        (-0.052, top, low, wide - 0.001),
        (-0.045, top + 0.0005, low - 0.001, wide),
        (0.02, top - 0.001, low + 0.011, wide + 0.001),
        (0.09, top - 0.005, grip - 0.007, wide),
        (0.135, top - 0.008, grip, wide - 0.0005),
        (0.165, wrist + 0.0015, grip + 0.010, wide - 0.0015),
        (0.195, wrist, wrist_low - 0.003, wide - 0.0025),
        (0.225, wrist + 0.0005, wrist_low + 0.004, wide - 0.0027),
    ]


def body(end=0.905, slim=0.0170, low=(1.0085, 1.012, 1.026, 1.036, 1.049)):
    """the rest of a one-piece stock, its upper wood over the barrel"""
    k = (end - 0.482) / 5
    x = [0.482 + k * i for i in range(6)]
    z = np.interp(x, [0.482, 0.60, end], [low[2], low[3], low[4]])
    w = np.linspace(0.0222, slim, 6)
    return (
        [
            (0.262, 1.055, low[0] - 0.002, 0.0190),
            (0.30, 1.0635, low[0], 0.0215),
            (0.34, 1.0665, low[0] + 0.0005, 0.0225),
            (0.42, 1.0665, low[1], 0.0225),
            (0.470, 1.068, low[1] + 0.010, 0.0222),
        ]
        + [(a, 1.0895 - 0.0045 * i / 5, b, c) for i, (a, b, c) in enumerate(zip(x, z, w))]
        + [(end + 0.012, 1.080, low[4] + 0.005, slim - 0.003)]
    )


def sling(a, b, sag=0.050, y=Y + 0.004, w=0.0145, side=False, n=20):
    s = np.linspace(0, 1, n)[:, None]
    a, b = np.array([a[0], y, a[1]]), np.array([b[0], y, b[1]])
    m = a + (b - a) * s - np.array([0, 0, sag]) * (4 * s * (1 - s)) * (1 - 0.25 * s)
    d = np.gradient(m, axis=0)
    d /= np.linalg.norm(d, axis=1, keepdims=True)
    flat = np.tile([0, 1.0, 0], (n, 1))
    n0 = np.cross(d, flat)
    t = np.sin(s * np.pi) * 0.5 + (np.pi / 2 * (1 - np.sin(s * np.pi)) if side else 0)
    q = flat * np.cos(t) + n0 * np.sin(t)
    return slab(m, q, np.cross(d, q), w, 0.0022)


def straight(x, long=0.052):
    y = np.array([Y + 0.006, Y + long - 0.010])
    k = np.linspace(Y + long - 0.013, Y + long + 0.007, 5)
    return {
        'handle': (STEEL, *tube(np.c_[0 * y + x, y, [Z, Z - 0.002]], [0.0060, 0.0046], 10, [0, 0, 1.0])),
        'knob': (STEEL, *tube(np.c_[0 * k + x, k, 0 * k + Z - 0.0025], [0.005, 0.0092, 0.0108, 0.0092, 0.004], 12, [0, 0, 1.0])),
    }


def turned_down(x, forward=0.0):
    q = np.array(
        [
            [x, Y + 0.006, Z - 0.001],
            [x, Y + 0.020, Z - 0.003],
            [x + forward * 0.4, Y + 0.030, Z - 0.012],
            [x + forward, Y + 0.036, Z - 0.026],
        ]
    )
    c = q[-1] + [0, 0.002, -0.008]
    d = np.array([0, 0.25, -1.0])
    d /= np.linalg.norm(d)
    k = c + np.linspace(-0.010, 0.010, 5)[:, None] * d
    return {
        'handle': (STEEL, *tube(q, [0.0062, 0.0058, 0.0050, 0.0046], 10, [1.0, 0, 0])),
        'knob': (STEEL, *tube(k, [0.005, 0.0090, 0.0104, 0.0090, 0.004], 12, [1.0, 0, 0])),
    }


def blade(x0, long, w=0.0115, grip=0.105, hook=False, z=Z - 0.0235):
    """a sword or knife bayonet, edge down, its grip under the barrel"""
    s = np.array([0, 0.55, 0.82, 0.93, 1.0])
    m = np.c_[x0 + s * long, 0 * s + Y, 0 * s + z + np.array([0, 0, 0, 0.002, 0.005])]
    n = len(s)
    b = slab(m, np.tile([0, 0, 1.0], (n, 1)), np.tile([0, 1.0, 0], (n, 1)), w * np.array([1, 0.95, 0.85, 0.55, 0.08]), 0.0066)
    g = loft(
        [
            (x0 - grip, z + 0.011, z - 0.012, 0.0085),
            (x0 - grip * 0.5, z + 0.011, z - 0.010, 0.0088),
            (x0 - 0.004, z + 0.011, z - 0.011, 0.0085),
        ],
        seg=12,
    )
    a = block((x0 - 0.006, Y - 0.007, z - (0.026 if hook else 0.016)), (x0, Y + 0.007, z + 0.034))
    return {'bay_spike': (STEEL, *b), 'bay_socket': (WOOD, *g), 'bay_arm': (STEEL, *a)}


def spike(x0, long, r=0.0048):
    s = np.linspace(0, 1, 6)
    return {
        'bay_spike': (
            STEEL,
            *tube(np.c_[x0 + s * long, 0 * s + Y, 0 * s + Z], r * np.array([0.9, 1, 1, 0.95, 0.7, 0.15]), 6, [0, 0, 1.0]),
        ),
        'bay_socket': (STEEL, *rod(x0 - 0.035, x0 + 0.012, 0.0118, seg=12)),
        'bay_arm': (STEEL, *block((x0 - 0.020, Y - 0.004, Z - 0.020), (x0 - 0.006, Y + 0.004, Z - 0.008))),
    }


def common(o, muzzle, sight, bands, plate_low, receiver=(0.285, 0.475), barrel_from=0.47):
    """what every rifle has: plate, receiver, barrel, guard, trigger, front sight, bands"""
    o['plate'] = (STEEL, *block((-0.056, Y - 0.0185, plate_low + 0.0015), (-0.0505, Y + 0.0185, 1.0565)))
    o.setdefault('receiver', (STEEL, *rod(*receiver, 0.0158, seg=14)))
    o['barrel'] = (STEEL, *rod(barrel_from, muzzle, [0.0098, 0.0088, 0.0082, 0.0078], seg=12, n=4))
    o.setdefault('guard', (STEEL, *guard(0.238, 0.322, 1.010, 0.985)))
    o['trigger'] = (STEEL, *block((0.281, Y - 0.002, 0.990), (0.286, Y + 0.002, 1.012)))
    x, hood = sight
    o['fore'] = (STEEL, *block((x - 0.012, Y - 0.0065, 1.0785), (x + 0.012, Y + 0.0065, 1.0840)))
    if hood == 'hood':
        o['hood'] = (STEEL, *rod(x - 0.011, x + 0.011, 0.0088, z=1.0930, seg=10))
    else:
        o['hood'] = (STEEL, *block((x - 0.002, Y - 0.0012, 1.083), (x + 0.003, Y + 0.0012, 1.0965)))
        if hood == 'ears':
            for sg in (-1, 1):
                o['ear_l' if sg < 0 else 'ear_r'] = (
                    STEEL,
                    *block((x - 0.007, Y + sg * 0.0068 - 0.001, 1.081), (x + 0.007, Y + sg * 0.0068 + 0.001, 1.0995)),
                )
    for i, (x, t, b, w) in enumerate(bands):
        o[f'band{i}'] = (STEEL, *ring(x, t, b, w))
    return o


def tangent_sight(o, x=0.500, long=0.080):
    o['rear'] = (STEEL, *block((x, Y - 0.0090, 1.086), (x + long, Y + 0.0090, 1.0945)))
    o['leaf'] = (STEEL, *block((x + 0.006, Y - 0.0062, 1.0945), (x + long + 0.003, Y + 0.0062, 1.0980)))
    o['notch'] = (STEEL, *block((x - 0.002, Y - 0.0075, 1.093), (x + 0.004, Y + 0.0075, 1.1030)))


def bolt(turn, x):
    return {
        'bolt': (STEEL, *rod(x - 0.070, x + 0.006, 0.0110, seg=12)),
        'cock': (STEEL, *rod(x - 0.095, x - 0.066, 0.0108, seg=12)),
        **turn,
    }


def k98(straight_bolt=False):
    o = {'stock': (WOOD, *loft(butt() + body(0.885, 0.0172)))}
    common(
        o,
        1.058,
        (1.032, 'hood'),
        [(0.655, 1.0880, 1.0390, 0.0205), (0.862, 1.0858, 1.0475, 0.0178), (0.820, 1.0862, 1.0465, 0.0182)],
        0.938,
    )
    o['mag'] = (STEEL, *block((0.322, Y - 0.0095, 1.004), (0.405, Y + 0.0095, 1.011)))
    tangent_sight(o)
    o['disc'] = (STEEL, *dome(np.array([0.030, Y - 0.0208, 1.004]), np.array([0, -1.0, 0]), 0.0115, 0.002))
    o['disc2'] = (STEEL, *dome(np.array([0.030, Y + 0.0208, 1.004]), np.array([0, 1.0, 0]), 0.0115, 0.002))
    o['sling'] = (LEATHER, *sling((0.030, 1.004), (0.660, 1.060), sag=0.058, y=Y - 0.0245, side=True))
    o.update(bolt(straight(0.312) if straight_bolt else turned_down(0.312), 0.312))
    o.update(blade(1.050, 0.250))
    return o


def garand():
    s = butt(1.062, 0.935, 0.0215, 0.970, 1.047, 1.001)
    s += [
        (0.262, 1.058, 1.005, 0.0200),
        (0.30, 1.064, 1.004, 0.0225),
        (0.34, 1.0665, 1.003, 0.0235),
        (0.46, 1.067, 1.006, 0.0235),
        (0.50, 1.067, 1.014, 0.0228),
        (0.58, 1.066, 1.023, 0.0220),
        (0.655, 1.066, 1.029, 0.0212),
        (0.668, 1.064, 1.033, 0.0190),
    ]
    o = {'stock': (WOOD, *loft(s))}
    o['receiver'] = (
        STEEL,
        *loft(
            [
                (0.262, 1.080, 1.055, 0.0150),
                (0.275, 1.094, 1.050, 0.0185),
                (0.40, 1.093, 1.050, 0.0190),
                (0.478, 1.092, 1.052, 0.0180),
                (0.490, 1.086, 1.056, 0.0140),
            ],
            seg=16,
            pw=3.5,
        ),
    )
    common(o, 1.048, (1.012, 'ears'), [(0.668, 1.0935, 1.0310, 0.0190), (0.862, 1.0905, 1.0420, 0.0170)], 0.935, barrel_from=0.48)
    o['guard'] = (STEEL, *guard(0.236, 0.325, 1.006, 0.981))
    o['wood_rear'] = (
        WOOD,
        *loft(
            [
                (0.492, 1.0905, 1.066, 0.0185),
                (0.50, 1.0925, 1.062, 0.0200),
                (0.658, 1.0925, 1.060, 0.0186),
                (0.667, 1.090, 1.064, 0.0165),
            ]
        ),
    )
    o['wood_fore'] = (
        WOOD,
        *loft(
            [
                (0.680, 1.0900, 1.046, 0.0170),
                (0.688, 1.0920, 1.042, 0.0180),
                (0.850, 1.0895, 1.045, 0.0165),
                (0.861, 1.087, 1.049, 0.0145),
            ]
        ),
    )
    o['gas'] = (STEEL, *rod(0.872, 1.018, [0.0112, 0.0108, 0.0100, 0.0108], z=1.0520, seg=12, n=4))
    o['gas_ring'] = (STEEL, *ring(0.985, 1.0830, 1.0400, 0.0105, w=0.030))
    o['rear'] = (STEEL, *block((0.272, Y - 0.0080, 1.092), (0.300, Y + 0.0080, 1.1050)))
    o['leaf'] = (STEEL, *block((0.270, Y - 0.0055, 1.103), (0.276, Y + 0.0055, 1.1120)))
    o['notch'] = (STEEL, *tube(np.c_[[0.286] * 2, [Y - 0.022, Y + 0.022], [1.098] * 2], [0.0068, 0.0068], 10, [0, 0, 1.0]))
    o['sling'] = (CANVAS, *sling((0.050, 0.944), (0.672, 1.022), sag=0.034, w=0.0155))
    o['bolt'] = (STEEL, *loft([(0.330, 1.0905, 1.074, 0.0100), (0.440, 1.0905, 1.074, 0.0100)], seg=10))
    o['handle'] = (
        STEEL,
        *loft([(0.395, 1.066, 1.050, 0.0035), (0.420, 1.068, 1.049, 0.0040), (0.660, 1.062, 1.050, 0.0030)], seg=10, pw=5),
    )
    o['handle'] = (STEEL, o['handle'][1] + [0, 0.0245, 0], o['handle'][2])
    k = np.array([[0.408, Y + 0.020, 1.063], [0.404, Y + 0.036, 1.066], [0.403, Y + 0.044, 1.066]])
    o['knob'] = (STEEL, *tube(k, [0.0062, 0.0068, 0.0045], 10, [0, 0, 1.0]))
    o.update(blade(1.042, 0.254, w=0.0125))
    return o


def enfield():
    s = [
        (-0.052, 1.056, 0.936, 0.0200),
        (-0.045, 1.0565, 0.935, 0.0210),
        (0.02, 1.053, 0.946, 0.0220),
        (0.08, 1.048, 0.960, 0.0212),
        (0.125, 1.045, 0.967, 0.0205),
        (0.155, 1.044, 0.976, 0.0198),
        (0.185, 1.044, 0.994, 0.0188),
        (0.212, 1.046, 1.002, 0.0185),
        (0.220, 1.045, 1.004, 0.0170),
    ]
    o = {'stock': (WOOD, *loft(s))}
    f = [
        (0.300, 1.060, 1.013, 0.0190),
        (0.310, 1.062, 1.011, 0.0222),
        (0.42, 1.063, 1.014, 0.0225),
        (0.472, 1.065, 1.018, 0.0222),
        (0.482, 1.0900, 1.021, 0.0222),
        (0.60, 1.0900, 1.031, 0.0214),
        (0.72, 1.0890, 1.038, 0.0202),
        (0.84, 1.0880, 1.044, 0.0192),
        (0.925, 1.0870, 1.048, 0.0184),
        (0.938, 1.083, 1.053, 0.0150),
    ]
    o['forestock'] = (WOOD, *loft(f))
    o['receiver'] = (
        STEEL,
        *loft(
            [
                (0.213, 1.048, 1.000, 0.0175),
                (0.226, 1.056, 1.000, 0.0190),
                (0.250, 1.082, 1.003, 0.0170),
                (0.300, 1.086, 1.008, 0.0175),
                (0.470, 1.087, 1.050, 0.0165),
                (0.480, 1.084, 1.054, 0.0140),
            ],
            seg=16,
            pw=3.2,
        ),
    )
    common(
        o,
        1.078,
        (1.056, 'ears'),
        [(0.612, 1.0905, 1.0310, 0.0218), (0.915, 1.0875, 1.0470, 0.0188), (0.300, 1.063, 1.010, 0.0226)],
        0.936,
    )
    o['guard'] = (STEEL, *guard(0.226, 0.318, 1.004, 0.980))
    o['mag'] = (
        STEEL,
        *loft(
            [
                (0.318, 1.018, 0.984, 0.0100),
                (0.330, 1.018, 0.966, 0.0112),
                (0.388, 1.018, 0.956, 0.0112),
                (0.402, 1.018, 0.966, 0.0096),
            ],
            seg=14,
            pw=6,
        ),
    )
    o['rear'] = (STEEL, *block((0.240, Y - 0.0120, 1.082), (0.262, Y + 0.0120, 1.0930)))
    o['leaf'] = (STEEL, *block((0.240, Y - 0.0085, 1.093), (0.2435, Y + 0.0085, 1.1100)))
    o['sling'] = (CANVAS, *sling((0.038, 0.944), (0.618, 1.026), sag=0.040, w=0.0155))
    o.update(bolt(turned_down(0.274), 0.274))
    o.update(spike(1.078, 0.205))
    return o


def mas():
    o = {'stock': (WOOD, *loft(butt(1.057, 0.940, 0.0205, 0.968, 1.045, 0.999) + [(0.240, 1.046, 1.003, 0.0165)]))}
    o['forestock'] = (
        WOOD,
        *loft(
            [
                (0.408, 1.082, 1.010, 0.0180),
                (0.418, 1.0885, 1.008, 0.0212),
                (0.52, 1.0895, 1.018, 0.0220),
                (0.62, 1.0885, 1.028, 0.0208),
                (0.72, 1.0870, 1.038, 0.0190),
                (0.792, 1.0855, 1.044, 0.0178),
                (0.802, 1.081, 1.049, 0.0150),
            ]
        ),
    )
    o['receiver'] = (
        STEEL,
        *loft(
            [
                (0.232, 1.048, 1.000, 0.0165),
                (0.246, 1.080, 0.994, 0.0178),
                (0.300, 1.0875, 0.990, 0.0186),
                (0.402, 1.0875, 0.990, 0.0186),
                (0.412, 1.083, 0.998, 0.0160),
            ],
            seg=16,
            pw=3.6,
        ),
    )
    common(o, 0.968, (0.942, 'ears'), [(0.602, 1.0895, 1.0270, 0.0212), (0.796, 1.0860, 1.0430, 0.0182)], 0.940, barrel_from=0.41)
    o['guard'] = (STEEL, *guard(0.236, 0.318, 0.996, 0.972))
    o['nose'] = (STEEL, *rod(0.802, 0.872, [0.0150, 0.0128, 0.0112], seg=14, n=3))
    o['rear'] = (STEEL, *block((0.292, Y - 0.0090, 1.086), (0.330, Y + 0.0090, 1.0970)))
    o['sling'] = (LEATHER, *sling((0.036, 1.000), (0.606, 1.058), sag=0.052, y=Y - 0.0240, side=True))
    o.update(bolt(turned_down(0.318, 0.022), 0.318))
    o.update(spike(0.968, 0.300, 0.0042))
    return o


def carcano():
    s = [
        (-0.052, 1.056, 0.943, 0.0192),
        (-0.045, 1.0565, 0.942, 0.0202),
        (0.02, 1.055, 0.953, 0.0212),
        (0.09, 1.051, 0.967, 0.0205),
        (0.14, 1.048, 0.977, 0.0196),
        (0.17, 1.046, 0.986, 0.0186),
        (0.198, 1.045, 0.999, 0.0176),
        (0.225, 1.0455, 1.005, 0.0174),
    ]
    o = {'stock': (WOOD, *loft(s + body(1.085, 0.0150, (1.0095, 1.014, 1.028, 1.037, 1.053))))}
    common(o, 1.228, (1.196, 'post'), [(0.700, 1.0885, 1.0405, 0.0196), (1.060, 1.0850, 1.0520, 0.0156)], 0.943)
    o['guard'] = (STEEL, *guard(0.238, 0.300, 1.010, 0.984))
    o['mag'] = (
        STEEL,
        *loft(
            [
                (0.298, 1.016, 0.990, 0.0095),
                (0.306, 1.016, 0.974, 0.0108),
                (0.372, 1.016, 0.966, 0.0108),
                (0.390, 1.016, 0.990, 0.0095),
            ],
            seg=14,
            pw=6,
        ),
    )
    tangent_sight(o, 0.500, 0.070)
    o['sling'] = (LEATHER, *sling((0.060, 0.950), (0.705, 1.033), sag=0.042))
    o.update(bolt(straight(0.306, 0.055), 0.306))
    o.update(blade(1.222, 0.300, w=0.0105))
    return o


def arisaka():
    o = {
        'stock': (
            WOOD,
            *loft(butt(1.057, 0.941, 0.0202, 0.970, 1.0455, 1.001) + body(1.050, 0.0152, (1.0085, 1.012, 1.026, 1.036, 1.052))),
        )
    }
    common(o, 1.216, (1.186, 'ears'), [(0.690, 1.0885, 1.0400, 0.0200), (1.020, 1.0852, 1.0510, 0.0158)], 0.941)
    o['mag'] = (STEEL, *block((0.318, Y - 0.0095, 1.003), (0.402, Y + 0.0095, 1.0105)))
    a = np.linspace(-0.15, np.pi + 0.15, 11)
    c = np.stack(
        [np.stack([0 * a + x, Y + 0.0195 * np.cos(a), Z + 0.0195 * np.sin(a)], 1) for x in (0.268, 0.274, 0.462, 0.468)], 1
    )
    from parts import grid_tris

    p = np.vstack([c.reshape(-1, 3), (np.array([[0, Y, Z]]) + (c.reshape(-1, 3) - [0, Y, Z]) * [1, 0.93, 0.93])])
    t = grid_tris(11, 4)
    o['cover'] = (STEEL, p, np.vstack([t, t[:, ::-1] + 44]))
    tangent_sight(o, 0.505, 0.060)
    o['sling'] = (LEATHER, *sling((0.055, 0.948), (0.695, 1.032), sag=0.044))
    o.update(bolt(straight(0.304, 0.056), 0.304))
    o.update(blade(1.205, 0.400, w=0.0110, grip=0.115, hook=True))
    return o


def mosin():
    import guns
    from extras import bayonet

    return {**guns.mosin(), **guns.mosin_bolt(), **bayonet()}


RIFLES = dict(k98=k98, garand=garand, enfield=enfield, mas=mas, carcano=carcano, arisaka=arisaka, mosin=mosin)


def rifle(kind):
    return RIFLES[kind]()


if __name__ == '__main__':
    from gunview import hard
    from scene import mesh, view

    c = {
        WOOD: np.array([0.36, 0.22, 0.13]),
        STEEL: np.array([0.17, 0.175, 0.18]),
        CANVAS: np.array([0.58, 0.54, 0.40]),
        LEATHER: np.array([0.17, 0.12, 0.09]),
        6: np.array([0.55, 0.52, 0.38]),
    }
    ms = []
    for i, k in enumerate(RIFLES):
        for n, (pn, p, t) in rifle(k).items():
            q, T, f = hard(p, t)
            ms.append(mesh(q + [0, 0, 0.95 - 0.19 * i], T, f, np.tile(c[pn], (len(q), 1)), order=[0, 2, 1]))
        print(k, sum(len(v[2]) for v in rifle(k).values()))
    view('v1.json', ms, [0.60, 3.6, 1.45], [0.60, 0.5, 1.42], fov=24, w=1500, h=1300, sun_from=[0.35, 0.8, 0.6])
