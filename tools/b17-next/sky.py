"""The air she flies in: one round picture of sky, sun and a sea of cloud, worked out by marching rays through made-up
cloud. It lights her, shows in her glass and stands behind her.   python sky.py OUT.npy WIDTH [sun height] [sun bearing]
Rows run from straight up to straight down, columns from bearing 0 (her nose, +x) round by +y (her starboard)."""
import sys, time
import numpy as np
from numba import njit, prange


@njit(inline="always")
def h3(i, j, k):
    n = (i * 73856093) ^ (j * 19349663) ^ (k * 83492791)
    n = (n ^ (n >> 13)) * 1274126177
    return ((n ^ (n >> 16)) & 0xFFFFFF) / 16777215.0


@njit(inline="always")
def vn(x, y, z):
    i, j, k = int(np.floor(x)), int(np.floor(y)), int(np.floor(z))
    u, v, w = x - i, y - j, z - k
    u = u * u * u * (u * (u * 6 - 15) + 10); v = v * v * v * (v * (v * 6 - 15) + 10); w = w * w * (3 - 2 * w)
    a = h3(i, j, k) * (1 - u) + h3(i + 1, j, k) * u; b = h3(i, j + 1, k) * (1 - u) + h3(i + 1, j + 1, k) * u
    c = h3(i, j, k + 1) * (1 - u) + h3(i + 1, j, k + 1) * u; d = h3(i, j + 1, k + 1) * (1 - u) + h3(i + 1, j + 1, k + 1) * u
    return (a * (1 - v) + b * v) * (1 - w) + (c * (1 - v) + d * v) * w


@njit(inline="always")
def fbm(x, y, z, o):
    s, a, t = 0.0, 0.5, 0.0
    for _ in range(o):
        s += a * vn(x, y, z); t += a; a *= 0.5
        x, y, z = 1.62 * x + 1.18 * y + 3.1, -1.18 * x + 1.62 * y + 7.7, z * 2.02 + 1.9
    return s / t


BASE, TOP, EYE = 900.0, 3300.0, 6200.0          # cloud from here to here; she flies here (metres)


@njit(inline="always")
def ss(a, b, x):
    t = min(max((x - a) / (b - a), 0.0), 1.0)
    return t * t * (3 - 2 * t)


@njit(inline="always")
def cloud(x, y, z, o):
    if z < BASE or z > TOP: return 0.0
    cov = ss(0.34, 0.66, fbm(x / 11000 + 5.2, y / 11000 + 1.3, 0.5, 3))                       # where the weather is thick
    big = ss(0.30, 0.70, fbm(x / 2600 + 40, y / 2600 + 9, 4.0, 3))
    tow = ss(0.62, 0.80, fbm(x / 3400 + 17, y / 3400 + 61, 1.0, 2)) * cov                       # heaps that stand up out of it
    f = 0.92 * (0.50 * cov + 0.50 * big) - 0.20 + 0.42 * tow
    if f <= -0.05: return 0.0
    hgt = BASE + (TOP - BASE) * min(f * 1.02, 1.0)      # how high it stands here
    sh = (hgt - z) / 560.0
    if sh < -0.50: return 0.0
    if o < 4: return min(max(sh * 1.3 + 1.35 * (fbm(x / 640, y / 640, z / 520, 2) - 0.5), 0.0), 1.0)
    d = sh * 1.3 + 1.75 * (fbm(x / 640, y / 640, z / 520, o) - 0.5)
    d *= ss(BASE, BASE + 160, z)
    return min(max(d, 0.0), 1.0)


@njit(inline="always")
def land(X, Y):
    """fields, woods and a river, seen from a long way up"""
    wx, wy = X + 260 * (vn(X / 700, Y / 700, 1.0) - 0.5), Y + 260 * (vn(X / 700, Y / 700, 5.0) - 0.5)
    b1 = 1e9; bi = bj = 0; b2 = 1e9
    gi, gj = int(np.floor(wx / 310)), int(np.floor(wy / 230))
    for i in range(gi - 1, gi + 2):
        for j in range(gj - 1, gj + 2):
            cx, cy = (i + 0.15 + 0.7 * h3(i, j, 1)) * 310, (j + 0.15 + 0.7 * h3(i, j, 2)) * 230
            d = abs(wx - cx) * 0.8 + abs(wy - cy)
            if d < b1: b2 = b1; b1 = d; bi = i; bj = j
            elif d < b2: b2 = d
    q = h3(bi, bj, 3); v = 0.75 + 0.5 * h3(bi, bj, 4)
    if q < 0.45: r, g, b = 0.060 * v, 0.085 * v, 0.030 * v
    elif q < 0.72: r, g, b = 0.135 * v, 0.115 * v, 0.055 * v
    else: r, g, b = 0.090 * v, 0.066 * v, 0.040 * v
    if b2 - b1 < 14: r, g, b = 0.030, 0.042, 0.020
    w = ss(0.56, 0.60, fbm(X / 2100, Y / 2100, 9.0, 5))
    r = r * (1 - w) + 0.016 * w; g = g * (1 - w) + 0.026 * w; b = b * (1 - w) + 0.014 * w
    rv = abs(fbm(X / 9000 + 3, Y / 9000, 12.0, 4) - 0.5)
    w = ss(0.010, 0.007, rv)
    return r * (1 - w) + 0.10 * w, g * (1 - w) + 0.13 * w, b * (1 - w) + 0.17 * w


@njit(inline="always")
def air(dz, mu):
    """clear sky toward a height dz, mu = how nearly toward the sun"""
    h = max(dz, 0.0)
    k = np.exp(-h * 6.5); k2 = np.exp(-h * 45)
    r = 0.024 + 0.10 * k + 0.40 * k2; g = 0.090 + 0.24 * k + 0.30 * k2; b = 0.32 + 0.44 * k + 0.02 * k2
    g1 = 0.76; ph = (1 - g1 * g1) / (1 + g1 * g1 - 2 * g1 * mu) ** 1.5
    m = 0.034 * ph * (0.35 + 0.65 * k)
    return r + m * 1.0, g + m * 0.86, b + m * 0.66


@njit(parallel=True)
def render(D, sun, out, SC):
    ext = 0.018
    H, W = out.shape[0], out.shape[1]
    for r in prange(H):
        for c in range(W):
            dx, dy, dz = D[r, c, 0], D[r, c, 1], D[r, c, 2]
            mu = dx * sun[0] + dy * sun[1] + dz * sun[2]
            a = air(dz, mu)
            R, G, B = a
            # thin high ice cloud
            if dz > 0.01:
                t = 4200 / dz; X, Y = dx * t, dy * t
                f = fbm(X / 5200 + 3, Y / 1500, 7.0, 6); f2 = fbm(X / 14000, Y / 9000, 2.0, 3)
                ci = 0.42 * ss(0.50, 0.80, f) * ss(0.42, 0.66, f2) * ss(0.01, 0.20, dz)
                R = R * (1 - ci) + ci * (1.05 + 0.5 * mu); G = G * (1 - ci) + ci * (1.05 + 0.45 * mu); B = B * (1 - ci) + ci * (1.10 + 0.4 * mu)
            if dz < -0.002:
                t0 = (EYE - TOP) / -dz; t1 = min((EYE - BASE) / -dz, 160000.0)
                # ground haze under it all
                hz = np.exp(-(EYE / -dz) / 60000)
                gx, gy = dx * EYE / -dz + 1000, dy * EYE / -dz - 3000
                lr, lg, lb = land(gx, gy)
                od = 0.0; l = (BASE - 0.0) / max(sun[2], 0.1)                    # the clouds' shadows on it
                for q in range(6):
                    l += 330.0 / max(sun[2], 0.1); od += cloud(gx + sun[0] * l, gy + sun[1] * l, sun[2] * l, 3)
                lt = 0.35 + 1.9 * sun[2] * np.exp(-od * 1.6)
                hz = 0.62 * np.exp(-(EYE / -dz) / 30000)
                gr, gg, gb = lr * lt * hz + (1 - hz) * a[0] * 0.80, lg * lt * hz + (1 - hz) * a[1] * 0.80, lb * lt * hz + (1 - hz) * a[2] * 0.80
                Tr = 1.0; Cr = Cg = Cb = 0.0
                if t0 < 160000:
                    n = 110; st = (t1 - t0) / n
                    st = min(st, 260.0 + t0 * 0.02)
                    t = t0 + st * h3(r, c, 5)
                    far = 0.0; seen = 0.0
                    while t < t1 and Tr > 0.01:
                        x, y, z = dx * t + 1000, dy * t - 3000, EYE + dz * t
                        d = cloud(x, y, z, 4 if t > 30000 else 6)
                        if d > 0.002:
                            od = 0.0; s = 55.0; l = 0.0
                            for q in range(5):
                                l += s; od += cloud(x + sun[0] * l, y + sun[1] * l, z + sun[2] * l, 3 if q > 1 else 5) * s; s *= 1.75
                            od *= ext * 0.62
                            g1 = 0.55; ph = 0.75 * (1 - g1 * g1) / (1 + g1 * g1 - 2 * g1 * mu) ** 1.5 + 0.55
                            dirl = (np.exp(-od) + 0.42 * np.exp(-od * 0.25) + 0.16 * np.exp(-od * 0.07)) * ph * 0.92
                            pw = 1 - 0.55 * np.exp(-d * 5.0)
                            hh = min(max((z - BASE) / (TOP - BASE), 0.0), 1.0)
                            am = 0.13 + 0.40 * hh
                            lr = dirl * SC[0] * pw + am * 0.62; lg = dirl * SC[1] * pw + am * 0.76; lb = dirl * SC[2] * pw + am * 1.0
                            al = 1 - np.exp(-d * ext * st)
                            Cr += Tr * al * lr; Cg += Tr * al * lg; Cb += Tr * al * lb
                            far += Tr * al * t; seen += Tr * al
                            Tr *= 1 - al
                        t += st * (1.0 if d > 0.002 else 1.35)
                    if seen > 0.001:
                        hz = np.exp(-(far / seen) / 52000); hz = 1 - (1 - hz) * 0.93
                        Cr = Cr * hz + seen * (1 - hz) * a[0] * 1.05; Cg = Cg * hz + seen * (1 - hz) * a[1] * 1.03; Cb = Cb * hz + seen * (1 - hz) * a[2]
                    R, G, B = Cr + Tr * gr, Cg + Tr * gg, Cb + Tr * gb
                else:
                    pass
                hb = np.exp(-max(-dz - 0.002, 0) * 60)       # the edge of the world melts
                R = R * (1 - hb) + hb * a[0]; G = G * (1 - hb) + hb * a[1]; B = B * (1 - hb) + hb * a[2]
            out[r, c, 0] = R; out[r, c, 1] = G; out[r, c, 2] = B


WARM = (1.0, 0.94, 0.83)


def sunward(el, az):
    a, e = np.radians(az), np.radians(el)
    return np.array([np.cos(e) * np.cos(a), np.cos(e) * np.sin(a), np.sin(e)])


def around(W):
    H = W // 2
    el = np.pi / 2 - (np.arange(H) + 0.5) / H * np.pi; az = (np.arange(W) + 0.5) / W * 2 * np.pi
    return np.stack([np.cos(el)[:, None] * np.cos(az), np.cos(el)[:, None] * np.sin(az), np.broadcast_to(np.sin(el)[:, None], (H, W))], -1)


def through(at, to, lens, w, h, roll=0.0, turn=0.0):
    """the directions a camera's picture elements look in (36 mm film), the sky turned by so many degrees about her"""
    f = np.asarray(to, float) - np.asarray(at, float); f /= np.linalg.norm(f)
    r = np.cross([0, 0, 1.0], f); r /= np.linalg.norm(r); u = np.cross(f, r)          # (y is starboard here, so right = up x ahead)
    q = np.radians(roll); r, u = r * np.cos(q) - u * np.sin(q), u * np.cos(q) + r * np.sin(q)
    x = ((np.arange(w) + 0.5) / w - 0.5) * 36 / lens; y = -((np.arange(h) + 0.5) - h / 2) / w * 36 / lens
    D = f + x[None, :, None] * r + y[:, None, None] * u
    D /= np.linalg.norm(D, axis=-1, keepdims=True)
    t = np.radians(turn); c, s = np.cos(t), np.sin(t)
    return np.stack([D[..., 0] * c + D[..., 1] * s, -D[..., 0] * s + D[..., 1] * c, D[..., 2]], -1)


def look(D, el, az, warm=WARM):
    t = time.time(); D = np.ascontiguousarray(D)
    I = np.zeros(D.shape, np.float32)
    render(D, sunward(el, az), I, np.array(warm) * 1.60)
    print("sky", D.shape[:2], round(time.time() - t, 1), "s", flush=True)
    return I


if __name__ == "__main__":
    A = sys.argv
    np.save(A[1], look(around(int(A[2])), *(float(q) for q in A[3:5])))
