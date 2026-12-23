"""The shape of the new B-17G, as plain functions: give a point on her skin, get its place in metres.

Axes are the game's: x forward, y right (starboard), z up. The main lines (stations, wing plan, fin, engine places) are
the ones the game's first fine B-17 was measured to from a three-view drawing of the real machine, so her gun, engine
and crew places stay where the game already looks for them. Everything built on those lines is new.
"""
import numpy as np
from scipy.interpolate import PchipInterpolator as Pch


def table(rows):
    """Smooth curves through a table whose first column is the station (any order)."""
    a = np.array(sorted(rows, key=lambda r: r[0]), float)
    fs = [Pch(a[:, 0], a[:, k], extrapolate=True) for k in range(1, a.shape[1])]
    lo, hi = a[0, 0], a[-1, 0]
    return lambda x: [f(np.clip(x, lo, hi)) for f in fs]


def smax(a, b, k):
    h = np.maximum(k - np.abs(a - b), 0.0) / k
    return np.maximum(a, b) + h * h * k * 0.25


def smin(a, b, k):
    return -smax(-a, -b, k)


def step(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


# ------------------------------------------------------------------------------------------------ fuselage
NOSE_RING = 7.53
# x, centre height, half width, half height
_hull = table([(7.53, 0.107, 0.655, 0.735), (7.177, 0.132, 0.745, 0.80), (6.674, 0.15, 0.852, 0.893), (6.171, 0.15, 0.93, 0.972),
               (5.501, 0.125, 1.02, 1.082), (4.663, 0.075, 1.105, 1.158), (3.825, 0.04, 1.143, 1.187), (0.472, 0.03, 1.143, 1.18),
               (-2.88, 0.02, 1.143, 1.17), (-4.053, -0.0, 1.085, 1.125), (-5.394, 0.0, 0.965, 1.045), (-6.8, 0.012, 0.843, 0.946),
               (-8.747, 0.05, 0.68, 0.785), (-10.42, 0.08, 0.53, 0.635), (-11.2, 0.092, 0.465, 0.565), (-12.3, 0.105, 0.40, 0.485),
               (-13.2, 0.108, 0.345, 0.41), (-13.78, 0.105, 0.30, 0.345), (-14.2, 0.10, 0.235, 0.265), (-14.36, 0.10, 0.17, 0.185)])
# the raised deck: cabin, turret bay, radio room.  x, roof height, half width, squareness
_deck = table([(5.62, 1.30, 0.86, 3.4), (5.0, 1.66, 0.90, 3.4), (4.75, 1.708, 0.91, 3.3), (4.3, 1.72, 0.915, 3.1), (3.66, 1.718, 0.90, 2.8), (2.4, 1.715, 0.84, 2.5),
               (1.14, 1.70, 0.79, 2.4), (0.47, 1.665, 0.77, 2.35), (-0.2, 1.60, 0.75, 2.3), (-0.87, 1.505, 0.72, 2.3), (-1.54, 1.37, 0.66, 2.2),
               (-2.1, 1.22, 0.56, 2.1), (-2.7, 1.02, 0.42, 2.0), (-3.2, 0.8, 0.3, 2.0)])
_DECK_FOOT = 0.35
# the tail gunner's cabin
_cab = table([(-10.5, 0.58, 0.28, 2.6), (-11.0, 0.80, 0.32, 3.2), (-11.4, 0.935, 0.35, 4.0), (-11.8, 0.985, 0.355, 4.6), (-12.8, 0.985, 0.335, 5.0), (-13.0, 0.97, 0.33, 5.0)])


def _ray(dy, dz, cz, foot, w, top, n):
    """How far out along the ray (dy, dz) from (0, cz) to the closed curve |y/w|^n + |(z-foot)/(top-foot)|^n = 1."""
    lo = np.zeros(np.broadcast(dy, dz, cz, foot, w, top, n).shape)
    hi = lo + 3.0
    h = np.maximum(top - foot, 1e-3)
    for _ in range(30):
        m = 0.5 * (lo + hi)
        f = np.abs(m * dy / w) ** n + np.abs((cz + m * dz - foot) / h) ** n - 1.0
        lo = np.where(f < 0, m, lo)
        hi = np.where(f < 0, hi, m)
    return 0.5 * (lo + hi)


# the windscreen: two flat panes meeting on her centre line, and the flat rear wall of the tail cabin
SCREEN_AT = np.array([5.56, 0.0, 1.235])     # the foot of the centre post
SCREEN_TOP = np.array([4.92, 0.0, 1.70])
_sweep = np.radians(24.0)


def _screen_normal():
    up = SCREEN_TOP - SCREEN_AT
    side = np.array([-np.sin(_sweep), np.cos(_sweep), 0.0])      # along the foot of the starboard pane
    n = np.cross(up, side)
    n /= np.linalg.norm(n)
    return n if n[0] > 0 else -n


SCREEN_N = _screen_normal()


def hull_r(x, th):
    """Distance from her axis to her skin at station x, angle th (0 = top, + to starboard)."""
    cz, a, b = _hull(x)
    s, c = np.sin(th), np.cos(th)
    r = 1.0 / np.sqrt((s / a) ** 2 + (c / b) ** 2)
    up = c > -0.35
    # deck
    top, w, n = _deck(x)
    on = (x < 5.64) & (x > -3.2) & up
    if np.any(on):
        rd = _ray(s, c, cz, _DECK_FOOT, w, top, n)
        # the windscreen's two panes
        ax = SCREEN_N[0] * (SCREEN_AT[0] - x) + SCREEN_N[2] * (SCREEN_AT[2] - cz)
        den = SCREEN_N[1] * np.abs(s) + SCREEN_N[2] * c
        rp = np.where(den > 1e-6, ax / np.maximum(den, 1e-6), 9.0)
        rp = np.where(rp < 0, 0.0, rp)
        rd = smin(rd, rp, 0.035)
        r = np.where(on, smax(r, rd, 0.10 + 0.16 * step(2.6, -1.5, x)), r)
    # tail cabin
    top, w, n = _cab(x)
    on = (x < -10.5) & (x > -13.40) & up
    if np.any(on):
        rd = _ray(s, c, cz, 0.0, w, top, n)
        # its rear wall leans: a flat pane from (-13.02, .98) to (-13.30, .40)
        nx, nz = -0.58, 0.28
        L = np.hypot(nx, nz)
        ax = (nx * (-13.02 - x) + nz * (0.98 - cz)) / L
        den = nz * c / L
        rp = np.where(den > 1e-6, ax / np.maximum(den, 1e-6), 9.0)
        rp = np.where(rp < 0, 0.0, rp)
        rd = smin(rd, rp, 0.045)
        r = np.where(on, smax(r, rd, 0.09), r)
    return r


def hull(x, th):
    x, th = np.broadcast_arrays(np.asarray(x, float), np.asarray(th, float))
    r = hull_r(x, th)
    cz = _hull(x)[0]
    return np.stack([x, r * np.sin(th), cz + r * np.cos(th)], -1)


def hull_centre(x):
    return _hull(np.asarray(x, float))[0]


# the clear nose: a blunt cone, its tip a little low
NOSE_TIP = 8.30


def nose(t, th):
    """t: 0 at the ring, 1 at the tip."""
    t, th = np.broadcast_arrays(np.asarray(t, float), np.asarray(th, float))
    a = t * np.pi / 2
    x = NOSE_RING + (NOSE_TIP - NOSE_RING) * np.sin(a) ** 1.12
    r = np.cos(a) ** 0.84
    cz = 0.107 + 0.045 * t
    return np.stack([x, 0.655 * r * np.sin(th), cz + 0.735 * r * np.cos(th)], -1)


# ------------------------------------------------------------------------------------------------ wing
_wing = table([(0.0, 3.84, -2.17, -0.50, 1.02), (3.0, 3.41, -1.86, -0.265, 0.84), (6.08, 2.965, -1.53, -0.022, 0.665), (9.0, 2.545, -1.225, 0.208, 0.515),
               (12.0, 2.115, -0.905, 0.445, 0.375), (14.0, 1.80, -0.69, 0.603, 0.282)])
SEMI = 15.81
_FUS_SIDE = 1.08


def _tip(y):
    """How much of the chord is left as the tip rounds off: ahead and behind of its middle."""
    q = np.clip((y - 13.7) / (SEMI - 13.7), 0, 1)
    return np.sqrt(np.maximum(1 - q ** 2.6, 0.0))


def wing_plan(y):
    le, te, z, t = _wing(np.minimum(y, 14.0))
    ex = np.maximum(y - 14.0, 0)
    le = le - 0.148 * ex
    te = te + 0.106 * ex
    z = z + 0.0788 * ex
    t = t - 0.04 * ex
    k = _tip(y)
    mid = 0.60
    le = mid + (le - mid) * k
    te = mid + (te - mid) * k
    return le, te, z, t * np.maximum(k, 0.0) ** 0.8


def foil(c):
    """Half thickness of a NACA four-figure section, 1 at its deepest."""
    c = np.clip(c, 0, 1)
    return (0.2969 * np.sqrt(c) - 0.1260 * c - 0.3516 * c ** 2 + 0.2843 * c ** 3 - 0.1036 * c ** 4) / 0.10003 * 0.2 / 0.4 * 1.0


_FM = foil(np.linspace(0, 1, 2001)).max()
_INC = np.radians(1.2)


def wing(y, c, top):
    """y: distance out (0 to SEMI); c: 0 leading edge, 1 trailing edge; top: +1 upper, -1 lower. Starboard wing."""
    y, c = np.broadcast_arrays(np.asarray(y, float), np.asarray(c, float))
    le, te, z, t = wing_plan(y)
    out = np.maximum(y - _FUS_SIDE, 0)
    root = np.exp(-(out / 0.36) ** 1.25)
    te = te - 0.62 * root
    ch = le - te
    h = 0.5 * t * foil(c) / _FM
    x = le - c * ch
    fil = np.exp(-(out / 0.26) ** 1.1)
    grow = fil * (0.055 + 0.21 * step(0.1, 0.75, c)) * np.where(top > 0, 1.0, 0.55) * step(0.0, 0.05, c)
    grow = grow * (1 - 0.75 * step(0.8, 1.0, c))
    zz = z + top * (h + grow) + (x - 1.0) * np.tan(_INC)
    # trailing edge of real thickness
    zz = zz + top * 0.004 * step(0.7, 1, c)
    return np.stack([x, y, zz], -1)


HINGE_AIL = 0.765         # chord fractions
HINGE_FLAP = 0.80
AIL = (8.52, 14.72)
FLAP = (1.62, 8.44)

# ------------------------------------------------------------------------------------------------ tail
_tp = table([(0.0, -8.4, -11.95, 0.42), (5.0, -9.44, -11.36, 0.225)])


def tail_plan(y):
    le, te, t = _tp(np.minimum(y, 5.0))
    ex = np.maximum(y - 5.0, 0)
    le, te, t = le - 0.208 * ex, te + 0.118 * ex, t - 0.039 * ex
    q = np.clip((y - 4.9) / (6.55 - 4.9), 0, 1)
    k = np.sqrt(np.maximum(1 - q ** 2.4, 0))
    mid = -10.55
    return mid + (le - mid) * k, mid + (te - mid) * k, t * k ** 0.8


TAIL_SEMI = 6.55
TAIL_Z = 0.43


def tailplane(y, c, top):
    y, c = np.broadcast_arrays(np.asarray(y, float), np.asarray(c, float))
    le, te, t = tail_plan(y)
    out = np.maximum(y - 0.55, 0)
    fil = np.exp(-(out / 0.16) ** 1.2) * 0.07 * step(0.05, 0.5, c) * (1 - 0.7 * step(0.8, 1, c))
    x = le - c * (le - te)
    return np.stack([x, y, TAIL_Z + top * (0.5 * t * foil(c) / _FM + fil + 0.003 * step(.7, 1, c))], -1)


HINGE_ELEV = 0.60
ELEV = (0.62, 6.2)

# the fin, slice by slice up from her back: height, leading edge, trailing edge, thickness
_fin_le = Pch([0.5, 0.95, 1.12, 1.22, 1.34, 1.50, 1.72, 2.0, 2.44, 2.86, 3.53, 4.0, 4.27],
              [-2.29, -2.3, -3.2, -4.3, -5.6, -6.85, -7.85, -8.42, -8.86, -9.17, -9.58, -9.80, -9.90])
_fin_te = Pch([0.5, 0.97, 2.44, 2.86, 3.53, 4.27], [-12.80, -12.76, -12.56, -12.46, -12.32, -12.17])
_fin_t = Pch([0.5, 1.2, 2.44, 3.53, 4.27, 5.06], [0.33, 0.32, 0.31, 0.25, 0.20, 0.13])
FIN_TOP = 5.07


def fin_plan(z):
    zz = np.minimum(z, 4.27)
    le, te = _fin_le(zz), _fin_te(zz)
    ex = np.maximum(z - 4.27, 0)
    le, te = le - 0.22 * ex, te + 0.20 * ex
    q = np.clip((z - 3.9) / (FIN_TOP - 3.9), 0, 1)
    k = np.sqrt(np.maximum(1 - q ** 2.5, 0))
    mid = -11.05
    return mid + (le - mid) * k, mid + (te - mid) * k, _fin_t(np.minimum(z, FIN_TOP)) * k ** 0.7


def fin(z, c, side):
    """z height; c 0 at the leading edge, 1 at the trailing; side +1 starboard."""
    z, c = np.broadcast_arrays(np.asarray(z, float), np.asarray(c, float))
    le, te, t = fin_plan(z)
    ch = le - te
    d = c * ch                       # metres back from the leading edge
    nose_len = np.minimum(1.15, 0.36 * ch)
    f = np.sqrt(np.clip(1 - (1 - np.clip(d / nose_len, 0, 1)) ** 2, 0, 1))
    back = np.clip((ch - d) / np.maximum(np.minimum(0.62 * ch, 2.3), 1e-3), 0, 1)
    f = f * (0.055 + 0.945 * (1 - (1 - back) ** 1.65))
    return np.stack([le - d, side * 0.5 * t * f, z], -1)


def rudder_hinge(z):
    return -11.3718 + 0.1325 * (z - 2.9638)


# ------------------------------------------------------------------------------------------------ engines
class Engine:
    def __init__(s, y, z, lip, prop, inner):
        s.y, s.z, s.lip, s.prop, s.inner = y, z, lip, prop, inner
        s.flap = lip - 1.10             # the front of the cowl flaps
        s.back = s.flap - 0.27


ENG = {True: Engine(3.06, -0.10, 5.44, 5.58, True), False: Engine(6.08, 0.05, 4.98, 5.12, False)}
COWL_R = 0.725


def cowl(e, t, th):
    """Outer skin of the engine cowl: t in metres back from its lip."""
    t, th = np.broadcast_arrays(np.asarray(t, float), np.asarray(th, float))
    r = COWL_R - 0.115 * np.clip(1 - t / 0.42, 0, 1) ** 2.3 - 0.012 * step(0.7, 1.1, t)
    return np.stack([e.lip - t, e.y + r * np.sin(th), e.z + r * np.cos(th)], -1)


def nacelle(e, u, th):
    """The body behind the cowl. u: 0 behind the cowl flaps, 1 at its tail on the wing."""
    u, th = np.broadcast_arrays(np.asarray(u, float), np.asarray(th, float))
    x0 = e.back + 0.24
    x1 = 0.35 if e.inner else 0.15
    x = x0 + (x1 - x0) * u
    zt = wing(np.array([e.y]), np.array([0.62]), 1)[0, 2]
    s = u
    w = (COWL_R - 0.035) * (1 - s ** 1.75) + 0.0
    zc = e.z + (zt - 0.05 - e.z) * step(0.25, 1.0, s)
    top = (COWL_R - 0.035) * (1 - s ** 1.75)
    bot = (COWL_R - 0.035) * (1.0 + (0.10 if e.inner else 0.02) * np.sin(np.pi * np.clip(s / 0.7, 0, 1))) * (1 - s ** 2.2)
    c = np.cos(th)
    h = np.where(c > 0, top, bot)
    return np.stack([x, e.y + w * np.sin(th), zc + h * c], -1)


def normal(f, u, v, e=1e-4):
    """Outward-or-inward unit normal of a surface f(u, v) by small steps."""
    a = f(u + e, v) - f(u - e, v)
    b = f(u, v + e) - f(u, v - e)
    n = np.cross(a, b)
    L = np.linalg.norm(n, axis=-1, keepdims=True)
    return n / np.maximum(L, 1e-12)
