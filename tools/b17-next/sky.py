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
    cov = fbm(x / 9000 + 5.2, y / 9000 + 1.3, 0.5, 3)                       # where the weather is thick
    big = fbm(x / 2300 + 40, y / 2300 + 9, z / 2600, 3)
    hgt = BASE + 260 + (TOP - BASE - 260) * min(max(1.75 * (0.55 * cov + 0.45 * big) - 0.42, 0.02), 1.0)      # how high it stands here
    sh = (hgt - z) / 620.0
    if sh < -0.45: return 0.0
    if o < 4: return min(max(sh * 1.3 + 1.2 * (fbm(x / 640, y / 640, z / 520, 2) - 0.5), 0.0), 1.0)
    d = sh * 1.3 + 1.55 * (fbm(x / 620, y / 620, z / 500, o) - 0.5)
    d *= ss(BASE, BASE + 200, z)
    return min(max(d, 0.0), 1.0)


@njit(inline="always")
def air(dz, mu):
    """clear sky toward a height dz, mu = how nearly toward the sun"""
    h = max(dz, 0.0)
    k = np.exp(-h * 4.2); k2 = np.exp(-h * 14)
    r = 0.050 + 0.21 * k + 0.30 * k2; g = 0.125 + 0.30 * k + 0.25 * k2; b = 0.34 + 0.38 * k + 0.06 * k2
    g1 = 0.76; ph = (1 - g1 * g1) / (1 + g1 * g1 - 2 * g1 * mu) ** 1.5
    m = 0.028 * ph * (0.35 + 0.65 * k)
    return r + m * 1.0, g + m * 0.86, b + m * 0.66


@njit(parallel=True)
def render(W, H, sun, out, rows0, rows1, SC):
    ext = 0.018
    for r in prange(rows0, rows1):
        for c in range(W):
            el = np.pi / 2 - (r + 0.5) / H * np.pi; az = (c + 0.5) / W * 2 * np.pi
            dx, dy, dz = np.cos(el) * np.cos(az), np.cos(el) * np.sin(az), np.sin(el)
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
                gr, gg, gb = 0.055 * hz + (1 - hz) * a[0], 0.075 * hz + (1 - hz) * a[1], 0.085 * hz + (1 - hz) * a[2]
                gm = fbm((dx * EYE / -dz) / 900, (dy * EYE / -dz) / 900, 3.0, 4)
                gr *= 0.8 + 0.5 * gm; gg *= 0.8 + 0.5 * gm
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
                            am = 0.30 + 0.52 * hh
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


def main(out, W, el=32.0, az=-50.0, warm=(1.0, 0.95, 0.86)):
    H = W // 2; a, e = np.radians(az), np.radians(el)
    sun = np.array([np.cos(e) * np.cos(a), np.cos(e) * np.sin(a), np.sin(e)])
    I = np.zeros((H, W, 3), np.float32); t = time.time()
    render(W, H, sun, I, 0, H, np.array(warm) * 1.55)
    np.save(out, I); print("sky", W, round(time.time() - t, 1), "s", I.mean((0, 1)), I.max())
    return I


if __name__ == "__main__":
    A = sys.argv
    main(A[1], int(A[2]), *(float(q) for q in A[3:5]))
