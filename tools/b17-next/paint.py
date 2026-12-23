"""Paints her two sheets. For every texel of a sheet we know which skin it is on, where on her it lies and which way it
faces; from that come colour, height (turned into a normal map), roughness and metal.

    python paint.py KIT.pkl OUT_FOLDER [--px 180]        (360 texels a metre is full size: 8192 x 8192)
"""
import sys, os, time, pickle
import numpy as np
from numba import njit, prange
import shape as S
import marks as K

HULL, WING, TAILP, FIN, COWL, NAC, TUR = 1, 2, 3, 4, 5, 6, 7


# ------------------------------------------------------------------------------------------------ where each texel lies
@njit(cache=True)
def raster(uv, tri, att, kind, W, out, kd):
    """uv in texels (row 0 at the top). Fills out[row, col, :] and kd."""
    n = att.shape[1]; hit = 0
    for t in range(len(tri)):
        a, b, c = tri[t]
        x0, y0, x1, y1, x2, y2 = uv[a, 0], uv[a, 1], uv[b, 0], uv[b, 1], uv[c, 0], uv[c, 1]
        den = (y1 - y2) * (x0 - x2) + (x2 - x1) * (y0 - y2)
        if abs(den) < 1e-9: continue
        for r in range(max(0, int(min(y0, y1, y2) - 1)), min(W, int(max(y0, y1, y2) + 2))):
            for q in range(max(0, int(min(x0, x1, x2) - 1)), min(W, int(max(x0, x1, x2) + 2))):
                px, py = q + 0.5, r + 0.5
                l0 = ((y1 - y2) * (px - x2) + (x2 - x1) * (py - y2)) / den
                l1 = ((y2 - y0) * (px - x2) + (x0 - x2) * (py - y2)) / den
                l2 = 1 - l0 - l1
                if l0 < -1e-4 or l1 < -1e-4 or l2 < -1e-4: continue
                if l0 > 0.02 and l1 > 0.02 and l2 > 0.02 and kd[r, q] and (out[r, q, 0] - att[a, 0]) ** 2 + (out[r, q, 1] - att[a, 1]) ** 2 + (out[r, q, 2] - att[a, 2]) ** 2 > 0.16: hit += 1
                for k in range(n):
                    out[r, q, k] = l0 * att[a, k] + l1 * att[b, k] + l2 * att[c, k]
                kd[r, q] = kind
    return hit


def lay(kit, sheet, px, W):
    A = np.zeros((W, W, 8), np.float32); kd = np.zeros((W, W), np.uint8)
    M = W / px
    for p in kit.pieces:
        if p.mat != sheet: continue
        uv = p.uv * W; uv = np.stack([uv[:, 0], W - uv[:, 1]], 1)
        att = np.concatenate([p.P, p.N, p.loc], 1).astype(np.float32)
        hit = raster(uv.astype(np.float64), p.T.astype(np.int64), att, p.kind, W, A, kd)
        if hit > 50: print("  OVERLAP on", sheet, "under", p.name, p.part, hit)
    return A, kd


# ------------------------------------------------------------------------------------------------ noise
@njit(inline="always")
def h3(i, j, k):
    n = (i * 73856093) ^ (j * 19349663) ^ (k * 83492791)
    n = (n ^ (n >> 13)) * 1274126177
    return ((n ^ (n >> 16)) & 0xFFFFFF) / 16777215.0


@njit(inline="always")
def vn(x, y, z):
    i, j, k = int(np.floor(x)), int(np.floor(y)), int(np.floor(z))
    u, v, w = x - i, y - j, z - k
    u = u * u * (3 - 2 * u); v = v * v * (3 - 2 * v); w = w * w * (3 - 2 * w)
    a = h3(i, j, k) * (1 - u) + h3(i + 1, j, k) * u; b = h3(i, j + 1, k) * (1 - u) + h3(i + 1, j + 1, k) * u
    c = h3(i, j, k + 1) * (1 - u) + h3(i + 1, j, k + 1) * u; d = h3(i, j + 1, k + 1) * (1 - u) + h3(i + 1, j + 1, k + 1) * u
    return (a * (1 - v) + b * v) * (1 - w) + (c * (1 - v) + d * v) * w


@njit(inline="always")
def fbm(x, y, z, o):
    s, a, t = 0.0, 0.5, 0.0
    for _ in range(o):
        s += a * vn(x, y, z); t += a; a *= 0.5; x = x * 2.03 + 11.7; y = y * 2.03 + 5.3; z = z * 2.03 + 7.9
    return s / t


@njit(inline="always")
def ss(a, b, x):
    t = min(max((x - a) / (b - a), 0.0), 1.0)
    return t * t * (3 - 2 * t)


@njit(inline="always")
def near(arr, x):
    """distance to the nearest of a sorted few, its number, and which bay x is in"""
    d, i, b = 1e9, 0, 0
    for k in range(len(arr)):
        e = abs(x - arr[k])
        if e < d: d = e; i = k
        if x > arr[k]: b = k + 1
    return d, i, b


@njit(inline="always")
def rivet(dp, al, sp, r):
    q = al / sp
    e = (q - np.floor(q + 0.5)) * sp
    d2 = (dp * dp + e * e) / (r * r)
    return max(1 - d2, 0.0), d2, int(np.floor(q + 0.5))


@njit(inline="always")
def rrect(x, y, x0, x1, y0, y1, r):
    """signed distance to a box with round corners"""
    cx, cy = (x0 + x1) / 2, (y0 + y1) / 2
    qx, qy = abs(x - cx) - (x1 - x0) / 2 + r, abs(y - cy) - (y1 - y0) / 2 + r
    return min(max(qx, qy), 0.0) + np.sqrt(max(qx, 0.0) ** 2 + max(qy, 0.0) ** 2) - r


def lin(h):
    c = np.array([int(h[i:i + 2], 16) / 255 for i in (0, 2, 4)])
    return np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4)


FRESH, FADED, FABRIC, GRAY, GRAY2, ALU, SOOT, OIL, DIRT = [lin(h) for h in ("393a26", "57543b", "3d3a28", "6b7070", "7f8380", "8d8f8c", "14110d", "1a150f", "2f281d")]
PAL = np.stack([FRESH, FADED, FABRIC, GRAY, GRAY2, ALU, SOOT, OIL, DIRT])
LIT = np.array([0.30, 0.59, 0.11])     # (what the eye makes of red, green and blue: M_AirHullInk's)
# how much of each wear one of her has that is nearly new: chips, rubbed edges, grime, soot, oil, the dark of the joints
NEW = np.array([0.30, 0.45, 0.20, 0.24, 0.12, 0.72])
# her pale underside (Brian, 23 December 2026: "the b-17 bottom looks to worn down"): how much of each stain it keeps beside
# her olive: the wind's streaks, the broad runs seen from a hundred metres, the smoke behind her turbos, any other smoke, oil,
# her joints (with less dirt about them they would read as a drawn grid again), and how far one patch of the grey may be from
# the next
PALE_STREAK, PALE_RUN, PALE_TURBO, PALE_SMOKE, PALE_OIL, PALE_JOINT, PALE_PATCH = 0.40, 0.26, 0.80, 0.40, 0.40, 0.62, 0.50

XF = np.array(sorted([7.02, 6.60, 5.66, 4.62, 3.66, 2.48, 1.25, -0.12, -1.30, -2.18, -3.05, -4.50, -6.25, -7.62, -8.95, -10.15, -11.15, -12.28, -13.42]))
YW = np.array([1.60, 2.42, 3.70, 5.36, 6.75, 7.72, 8.48, 9.72, 11.0, 12.3, 13.55, 14.72])
YT = np.array([0.62, 1.7, 2.9, 4.1, 5.3, 6.2])
CW = np.array([0.055, 0.165, 0.30, 0.44, 0.58, 0.70])
CT = np.array([0.10, 0.30, 0.47])
ZF = np.array([1.36, 2.02, 2.72, 3.40, 4.05, 4.60])
CAPS = np.array([[2.05, 0.42], [4.55, 0.46], [7.25, 0.42], [9.1, 0.40], [11.7, 0.38]])


# ------------------------------------------------------------------------------------------------ first coat
@njit(parallel=True, cache=True)
def coat(A, kd, P, col, rgh, info, worn):
    """Paint as it left the works and as the sun has had it since. info: 1 grey, 2 fabric, 0 olive metal. worn: how much
    lighter the sun has made each place than the same machine a few weeks out of the works, in doublings of its light."""
    H, W = kd.shape
    for r in prange(H):
        for c in range(W):
            k = kd[r, c]
            if k == 0: continue
            x, y, z, nx, ny, nz, a, b = A[r, c]
            wav = 0.09 * (fbm(x * 0.9 + 3.1, y * 0.4, 2.0, 3) - 0.5) + 0.03 * (fbm(x * 5, y * 3, z * 3, 2) - 0.5)
            grey, soft = 0.0, 0.035
            if k == HULL:
                zz = -0.50 + 0.022 * max(-x - 3, 0.0) + 0.03 * max(x - 5, 0.0)
                grey = 1 - ss(-soft, soft, z - zz - wav * 1.6)
            elif k == WING or k == TAILP:
                under = nz < 0
                if under:
                    e = b * (6.0 - 0.28 * a) if k == WING else b * 3.0
                    grey = ss(-0.03, 0.03, e - 0.10 - wav * 1.1)
            elif k == COWL:
                grey = ss(-0.05, 0.05, abs(b) - 1.95 - wav * 2.6)
            elif k == NAC:
                grey = ss(-0.05, 0.05, abs(b) - 1.90 - wav * 2.6)
            elif k == TUR:
                grey = 1.0 if z < -0.86 and x < 5 else 0.0
            fab = 0
            if k == WING and b > 0.765 and 8.52 < a < 14.72: fab = 1
            if k == TAILP and b > 0.60 and 0.62 < a < 6.2: fab = 1
            if k == FIN and x < -11.3718 + 0.1325 * (z - 2.9638) and z > 0.97: fab = 1
            # how far the sun has bleached her: her back most, by big soft patches, each panel its own
            up = 0.5 + 0.5 * nz
            f = 0.20 + 0.34 * up + 0.95 * (fbm(x * 0.55, y * 0.55, z * 0.55, 4) - 0.5) + 0.45 * (fbm(x * 2.6, y * 2.6, z * 2.6, 3) - 0.5)
            if k == HULL:
                d, i, bay = near(XF, x); g = b / 0.66 + (bay % 3) * 0.33; j = int(np.floor(g))
                f += 0.44 * (h3(bay, j, 3) - 0.5) - 0.55 * (h3(bay, j, 77) < 0.07)      # (a panel mended, in fresh paint)
            elif k == WING:
                d, i, bay = near(YW, a); d, i, q = near(CW, b); sg = 1 if y > 0 else 0
                f += 0.38 * (h3(bay, q, 5 + sg) - 0.5) - 0.50 * (h3(bay, q, 79 + sg) < 0.08)
            elif k == TAILP:
                d, i, bay = near(YT, a); d, i, q = near(CT, b); f += 0.22 * (h3(bay, q, 9) - 0.5)
            elif k == FIN:
                d, i, bay = near(ZF, z); f += 0.24 * (h3(bay, int(np.floor(x / 0.9)), 13) - 0.5)
            elif k == COWL:
                f += 0.24 * (h3(int(np.floor((b + 0.5) / 2.094)), int(a / 0.55), 17 + int(y)) - 0.5)
            f = min(max(f, 0.0), 0.95)
            hue = 0.035 * (fbm(x * 1.3 + 40, y * 1.3, z * 1.3, 3) - 0.5)
            g2 = min(max(0.42 + PALE_PATCH * (1.7 * (fbm(x * 0.8 + 9, y * 0.8, z * 0.8, 4) - 0.5) + 0.3 * (h3(int(np.floor(x / 1.1)), int(np.floor(y / 1.3)), 31) - 0.5)), 0.0), 1.0)
            # (Brian, 23 December 2026: "dont have all the planes the same levels of dirty": the same coat still nearly even)
            young = 0.14 + 0.30 * f; g3 = 0.42 + 0.30 * (g2 - 0.42)
            now, then = 0.0, 0.0
            for q in range(3):
                now += LIT[q] * ((P[0, q] * (1 - f) + P[1, q] * f) * (1 - grey) + (P[3, q] * (1 - g2) + P[4, q] * g2) * grey)
                then += LIT[q] * ((P[0, q] * (1 - young) + P[1, q] * young) * (1 - grey) + (P[3, q] * (1 - g3) + P[4, q] * g3) * grey)
            worn[r, c] = np.log2(now / then)
            for q in range(3):
                o = P[0, q] * (1 - f) + P[1, q] * f
                if fab: o = 0.72 * o + 0.28 * P[2, q]
                o *= 1 + hue * (1 - q)
                g = P[3, q] * (1 - g2) + P[4, q] * g2
                col[r, c, q] = o * (1 - grey) + g * grey
            rgh[r, c] = 0.76 + 0.08 * f + 0.03 * grey + (0.06 if fab else 0.0) + 0.12 * (fbm(x * 3, y * 3, z * 3, 3) - 0.5)      # (flat paint: olive drab was made to give no shine)
            info[r, c] = 2 if fab else (1 if grey > 0.5 else 0)


# ------------------------------------------------------------------------------------------------ joints, rivets, wear, dirt
@njit(parallel=True, cache=True)
def work(A, kd, P, col, rgh, met, hgt, info, worn, px, chord, BOX):
    H, W = kd.shape
    t = 1.0 / px
    ln = max(0.0016, 0.55 * t)                    # half width of a joint line
    rr = max(0.0048, 1.15 * t)                    # rivet head
    ramp = min(1.0, 0.0048 / rr)                  # fainter where the sheet is too coarse to hold it
    for r in prange(H):
        for c in range(W):
            k = kd[r, c]
            if k == 0: continue
            x, y, z, nx, ny, nz, a, b = A[r, c]
            fab = info[r, c] == 2; grey = info[r, c] == 1
            seam = 9.0            # distance to a joint
            gap = 9.0             # distance to a real opening: a moving surface's edge, a hatch's outline
            rv, rd, rid = 0.0, 99.0, 0  # rivet dome; nearest rivet distance; its number
            h = 0.0
            edge = 0.0            # how much this place is rubbed
            can = 0.0             # skin drawn in between its frames
            sx, sl = x, 0.0       # along the wind, across it
            if k == HULL:
                s = b; sl = s
                d, i, bay = near(XF, x)
                seam = d
                off = (bay % 3) * 0.33 * 0.66
                g = (s + off) / 0.66; j = np.floor(g + 0.5); dl = abs(g - j) * 0.66
                bel = 3.25
                if abs(s) < bel: seam = min(seam, dl)
                h += 0.00035 * (h3(bay, int(np.floor(g)), 3) - 0.5)
                # rivets: two rows beside each joint, one on every frame and stringer
                v, q, m = rivet(d - 0.016, s, 0.034, rr); rv = max(rv, v); rd = min(rd, q); rid = m
                if abs(s) < bel:
                    v, q, m = rivet(dl - 0.014, x, 0.034, rr); rv = max(rv, v)
                    if q < rd: rd = q; rid = m
                x0 = XF[bay - 1] if bay > 0 else -14.4; x1 = XF[bay] if bay < len(XF) else 7.53
                nf = max(1.0, np.round((x1 - x0) / 0.41)); fx = (x - x0) / (x1 - x0) * nf
                dfx = abs(fx - np.floor(fx + 0.5)) * (x1 - x0) / nf
                v, q, m = rivet(dfx, s, 0.046, rr * 0.92); rv = max(rv, v * 0.8)
                if q < rd: rd = q; rid = m + 7
                g4 = (s + off) / 0.165; ds = abs(g4 - np.floor(g4 + 0.5)) * 0.165
                v, q, m = rivet(ds, x, 0.046, rr * 0.92); rv = max(rv, v * 0.8)
                if q < rd: rd = q; rid = m + 13
                u1, v1 = fx - np.floor(fx), g4 - np.floor(g4)
                can = (h3(int(np.floor(fx)) + bay * 40, int(np.floor(g4)), 7) * 1.5 - 1.05) * np.sin(np.pi * u1) * np.sin(np.pi * v1)
                edge = 0.10 * ss(6.2, 7.5, x) + 0.16 * (ss(0.05, 0.0, abs(x - 7.50)))
                # walked on and handled: hatches, the wing root, round the windows and gun ports
                edge += 0.18 * np.exp(-((x + 6.71) ** 2 / 0.004 + (z + 0.05) ** 2 / 0.05)) * (y > 0)      # the crew door's handle side
                edge += 0.16 * np.exp(-((x + 5.4) ** 2 / 0.6 + (z + 0.18) ** 2 / 0.02))
                edge += 0.22 * np.exp(-((x - 5.0) ** 2 / 0.5 + (z + 0.95) ** 2 / 0.05))
                edge += 0.14 * np.exp(-(z + 0.15) ** 2 / 0.06) * ss(-2.4, -1.4, x) * ss(3.6, 2.6, x)
            elif k == WING or k == TAILP:
                top = nz > 0
                w = k == WING
                ch = chord[0 if w else 1, min(int(a / 0.02), 799)]
                d0 = b * ch; sl = y
                hin = (0.80 if a < 8.48 else 0.765) if w else 0.60
                ctl = (b > hin) and ((1.62 < a < 14.72) if w else (0.62 < a < 6.2))
                if w: d, i, bay = near(YW, a); d2, i2, q2 = near(CW, b)
                else: d, i, bay = near(YT, a); d2, i2, q2 = near(CT, b)
                d2 *= ch
                if not ctl:
                    seam = min(d, d2) if b < hin - 0.01 else d
                    h += 0.00030 * (h3(bay, q2, 5 + (y > 0)) - 0.5)
                    if b < hin - 0.01:
                        v, q, m = rivet(d - 0.016, d0, 0.034, rr); rv = max(rv, v); rd = min(rd, q); rid = m
                        v, q, m = rivet(d2 - 0.015, a, 0.034, rr); rv = max(rv, v)
                        if q < rd: rd = q; rid = m
                        if i2 in (1, 3):
                            v, q, m = rivet(d2 - 0.045, a, 0.034, rr); rv = max(rv, v)
                            if q < rd: rd = q; rid = m
                        g4 = d0 / 0.17; ds = abs(g4 - np.floor(g4 + 0.5)) * 0.17
                        v, q, m = rivet(ds, a, 0.046, rr * 0.92); rv = max(rv, v * 0.8)
                        if q < rd: rd = q; rid = m + 5
                        fx = a / 0.40; dfx = abs(fx - np.floor(fx + 0.5)) * 0.40
                        v, q, m = rivet(dfx, d0, 0.046, rr * 0.92); rv = max(rv, v * 0.8)
                        if q < rd: rd = q; rid = m + 9
                        can = (h3(int(np.floor(fx)) + 100 * (y > 0), int(np.floor(g4)), 7 + top) * 1.5 - 1.05) * np.sin(np.pi * (fx - np.floor(fx))) * np.sin(np.pi * (g4 - np.floor(g4)))
                # the gap ahead of the moving surfaces
                if (1.58 < a < 14.76) if w else (0.58 < a < 6.24):
                    gap = max(abs(b - hin) * ch - 0.004, 0.0); seam = min(seam, gap)
                    if b > hin - 0.002:
                        if w: seam = min(seam, max(min(abs(a - 8.48), min(abs(a - 1.62), abs(a - 14.72))) - 0.005, 0.0))
                        else: seam = min(seam, max(min(abs(a - 0.62), abs(a - 6.2)) - 0.004, 0.0))
                if fab:
                    # doped linen over ribs: tapes standing up, cloth sagging between
                    fx = a / 0.31; u = fx - np.floor(fx + 0.5); du = abs(u) * 0.31
                    h += 0.0007 * ss(0.026, 0.020, du) + 0.0022 * (0.5 + 0.5 * np.cos(2 * np.pi * fx)) * ss(hin, hin + 0.05, b) * ss(1.0, 0.95, b)
                    v, q, m = rivet(du, d0, 0.026, 0.0026); h += 0.0003 * v
                    tab = rrect(a, b * ch, 9.0 if w else 1.0, 10.6 if w else 2.4, ch * 0.915, ch + 0.1, 0.01)
                    seam = min(seam, abs(tab))
                elif ctl:             # flaps: metal, their own ribs
                    fx = a / 0.34; dfx = abs(fx - np.floor(fx + 0.5)) * 0.34
                    v, q, m = rivet(dfx, d0, 0.040, rr); rv = max(rv, v)
                    if q < rd: rd = q; rid = m
                    can = 0.8 * np.sin(np.pi * (fx - np.floor(fx))) * (h3(int(np.floor(fx)), 3, 4) - 0.6)
                # leading edges sand-blasted bare; the way the crew walk along the root
                le = d0
                edge = 0.27 * np.exp(-le / 0.022) + 0.17 * np.exp(-le / 0.12)
                if w and top:
                    edge += 0.15 * np.exp(-((a - 1.75) / 0.55) ** 2) * ss(0.02, 0.12, b) * ss(0.78, 0.55, b)
                    edge += 0.09 * np.exp(-((a - 4.5) / 0.7) ** 2) * ss(0.10, 0.2, b) * ss(0.7, 0.4, b)
                    for q3 in range(len(CAPS)):
                        ce = np.hypot(a - CAPS[q3, 0], d0 - CAPS[q3, 1] * ch)
                        seam = min(seam, abs(ce - 0.085)); v, q, m = rivet(ce - 0.070, np.arctan2(a - CAPS[q3, 0], d0 - CAPS[q3, 1] * ch) * 0.07, 0.0274, rr * .8); rv = max(rv, v * (ce > 0.05))
                        edge += 0.25 * np.exp(-(ce / 0.10) ** 2)
                if w and not top:
                    for q3 in range(8):     # round plates to reach the tanks and controls
                        ce = np.hypot(a - (2.3 + 1.55 * q3), d0 - 0.52 * ch); seam = min(seam, abs(ce - 0.075))
            elif k == FIN:
                sl = z
                if not fab:
                    d, i, bay = near(ZF, z)
                    gx = x / 0.90; dx = abs(gx - np.floor(gx + 0.5)) * 0.90
                    seam = min(d, dx if z > 1.4 else 9.0)
                    h += 0.0003 * (h3(bay, int(np.floor(gx)), 13) - 0.5)
                    v, q, m = rivet(d - 0.015, x, 0.034, rr); rv = max(rv, v); rd = min(rd, q); rid = m
                    if z > 1.4:
                        v, q, m = rivet(dx - 0.015, z, 0.034, rr); rv = max(rv, v)
                        if q < rd: rd = q; rid = m
                    g4 = z / 0.17; ds = abs(g4 - np.floor(g4 + 0.5)) * 0.17
                    v, q, m = rivet(ds, x, 0.046, rr * 0.92); rv = max(rv, v * 0.8)
                    if q < rd: rd = q; rid = m + 5
                    fx = x / 0.45; dfx = abs(fx - np.floor(fx + 0.5)) * 0.45
                    v, q, m = rivet(dfx, z, 0.046, rr * 0.92); rv = max(rv, v * 0.8)
                    if q < rd: rd = q; rid = m + 9
                    can = (h3(int(np.floor(fx)), int(np.floor(g4)), 7 + (y > 0)) * 1.5 - 1.05) * np.sin(np.pi * (fx - np.floor(fx))) * np.sin(np.pi * (g4 - np.floor(g4)))
                else:
                    fx = z / 0.30; du = abs(fx - np.floor(fx + 0.5)) * 0.30
                    h += 0.0007 * ss(0.026, 0.020, du) + 0.0022 * (0.5 + 0.5 * np.cos(2 * np.pi * fx))
                    v, q, m = rivet(du, x, 0.026, 0.0026); h += 0.0003 * v
                    seam = min(seam, abs(rrect(x, z, -13.2, -12.28 - 0.0, 1.35, 2.7, 0.01)))
                hx = -11.3718 + 0.1325 * (z - 2.9638)
                if z > 0.94: seam = min(seam, max(abs(x - hx) - 0.004, 0.0))
                le = chord[2, min(int(z / 0.0125), 799)] - x
                edge = (0.27 * np.exp(-le / 0.022) + 0.15 * np.exp(-le / 0.12)) * ss(1.7, 2.6, z)
            elif k == COWL:
                r0 = 0.725; sl = b * r0
                q = (b + 0.5) / 2.0944; ds = abs(q - np.floor(q + 0.5)) * 2.0944 * r0
                seam = min(ds, min(abs(a - 0.52), abs(a - 1.075)))
                if a > 1.10: seam = 9.0
                v, q2, m = rivet(ds - 0.016, a, 0.034, rr); rv = max(rv, v * (a < 1.1)); rd = min(rd, q2); rid = m
                v, q2, m = rivet(abs(a - 0.52) - 0.016, sl, 0.034, rr); rv = max(rv, v)
                if q2 < rd: rd = q2; rid = m
                v, q2, m = rivet(abs(a - 1.075) - 0.018, sl, 0.034, rr); rv = max(rv, v * (a < 1.09))
                v, q2, m = rivet(abs(a - 1.345), sl, 0.03, rr); rv = max(rv, v)
                # spring catches along the joints of the panels
                qa = a / 0.26; lat = max(abs(ds) - 0.016, abs(qa - np.floor(qa) - 0.5) * 0.26 - 0.045)
                h += 0.0022 * ss(0.002, -0.002, lat) * (a < 1.05)
                if abs(lat) < 0.004 and a < 1.05: seam = min(seam, abs(lat))
                can = 0.5 * (fbm(a * 5, sl * 5, y, 2) - 0.5)
                edge = 0.28 * np.exp(-a / 0.020) + 0.18 * np.exp(-a / 0.09) + 0.16 * np.exp(-ds / 0.03) + 0.20 * np.exp(-abs(a - 1.355) / 0.012) * (a > 1.1) + 0.06 * (a > 1.1)
            elif k == NAC:
                sl = b * 0.7
                g = b / 0.7854; dl = abs(g - np.floor(g + 0.5)) * 0.7854 * 0.7
                gx = (x + 0.2) / 0.62; dx = abs(gx - np.floor(gx + 0.5)) * 0.62
                seam = min(dl, dx)
                v, q, m = rivet(dl - 0.015, x, 0.034, rr); rv = max(rv, v); rd = min(rd, q); rid = m
                v, q, m = rivet(dx - 0.015, sl, 0.034, rr); rv = max(rv, v)
                if q < rd: rd = q; rid = m
                can = (h3(int(np.floor(gx)), int(np.floor(g)), 7 + int(y)) * 1.4 - 0.9) * np.sin(np.pi * (gx - np.floor(gx))) * np.sin(np.pi * (g - np.floor(g)))
                edge = 0.05
            elif k == TUR:
                sl = a * 0.5
                qa = a / 0.7854; ds = abs(qa - np.floor(qa + 0.5)) * 0.7854 * 0.45
                bz = b / 0.30; dz = abs(bz - np.floor(bz + 0.5)) * 0.30
                seam = min(ds, dz)
                v, q, m = rivet(ds - 0.013, b, 0.03, rr * .9); rv = max(rv, v); rd = min(rd, q); rid = m
                v, q, m = rivet(dz - 0.013, a * 0.45, 0.03, rr * .9); rv = max(rv, v)
                if q < rd: rd = q; rid = m
                edge = 0.05 + 0.08 * np.exp(-seam / 0.02)
            # doors, hatches and plates: outlines of their own
            for q in range(len(BOX)):
                if BOX[q, 0] != k: continue
                if BOX[q, 1] != 0 and BOX[q, 1] * y < 0: continue
                e = rrect(x if k != WING else a, b if k != FIN else z, BOX[q, 2], BOX[q, 3], BOX[q, 4], BOX[q, 5], BOX[q, 6])
                if e < 0.012:
                    if e < -0.004 and BOX[q, 7] > 0:         # a plain plate: nothing of the skin's joints runs through it
                        seam = 9.0
                        if e < -0.03: rv = 0.0; rd = 99.0
                    seam = min(seam, abs(e)); gap = min(gap, abs(e))
                    if -0.03 < e < 0:
                        v, q2, m = rivet(e + 0.014, x + b, 0.036, rr); rv = max(rv, v)
                    edge += 0.10 * np.exp(-abs(e) / 0.02)
            # ---- height
            cut = max(1 - seam / (ln * 1.6), 0.0)
            h -= 0.0011 * min(1.0, 0.0016 / ln) * cut
            h += 0.00058 * ramp * np.sqrt(rv) if rv > 0 else 0.0
            h += 0.0011 * can
            fine = fbm(x * 90, y * 90, z * 90, 2) - 0.5
            h += 0.00006 * fine * (2.0 if fab else 1.0)
            # ---- wear: down to bright metal where she is rubbed
            m = 0.0
            if not fab:
                n1 = fbm(x * 7, y * 7, z * 7, 4); n2 = fbm(x * 38, y * 38, z * 38, 3); n3 = fbm(x * 110, y * 110, z * 110, 2)
                scr = fbm(x * 9, sl * 150, 3.3, 2)
                e = edge * (0.55 + 0.9 * n1)
                e += 0.10 * np.exp(-seam / 0.010) * (0.4 + edge * 2) + (0.12 * (rv > 0.15)) * (0.3 + edge * 2.5)
                lvl = e + 0.55 * (n2 - 0.5) + 0.34 * (n3 - 0.5) + 0.20 * (scr - 0.5) + 0.20 * (n1 - 0.5)
                m = ss(0.300, 0.352, lvl)
                rub = ss(0.10, 0.34, lvl) * 0.26
            else:
                rub = 0.0
            # ---- dirt: runs back with the wind from every joint and rivet, and gathers under her
            st = fbm(x * 0.8, sl * 26 + 3, z * 0.5, 4); st2 = fbm(x * 2.2 + 7, sl * 70, y * 0.6, 3)
            streak, run = (PALE_STREAK, PALE_RUN) if grey else (1.0, 1.0)
            dirt = (0.42 * ss(0.50, 0.80, st) + 0.26 * ss(0.52, 0.85, st2)) * streak
            # (on her pale underside a dark joint round every sheet reads as a drawn grid: there only an opening keeps its full
            # line, and a lap between two sheets shows in places and fades in others)
            faint = 1.0
            if grey: faint = PALE_JOINT * max(0.14 + 0.56 * ss(0.44, 0.74, fbm(x * 0.9 + 4, y * 0.9, z * 0.9 + 2, 4)), np.exp(-gap / 0.010))
            dirt += (0.45 * np.exp(-seam / 0.012) * (0.4 + fbm(x * 6, y * 6, z * 6, 2)) + 0.30 * np.exp(-seam / 0.05) * fbm(x * 3, y * 3, z * 3, 3)) * faint
            # (what shows from a hundred metres: broad runs and stains)
            dirt += (0.50 * ss(0.46, 0.74, fbm(x * 0.32, sl * 6.5 + 11, z * 0.3, 4)) + 0.42 * ss(0.48, 0.72, fbm(x * 0.8 + 5, y * 0.8, z * 0.8, 5))) * run
            if rd < 6: dirt += 0.16 * np.exp(-max(rd - 0.8, 0) * 0.9)
            if grey: dirt = dirt * 1.10 + 0.08
            soot, oil = 0.0, 0.0
            if k == WING:
                for q in range(2):
                    ye = 3.06 if q == 0 else 6.08; xt = 1.62 if q == 0 else 2.02
                    if nz < 0:
                        bk = xt - 0.22 - x
                        if bk > 0:
                            wd = 0.21 + 0.12 * bk
                            soot += 1.15 * np.exp(-((a - ye - 0.02 * bk) / wd) ** 2) * np.exp(-bk / 5.0) * (0.62 + 0.7 * fbm(x * 0.9, a * 16, 1.0, 3))
                    else:
                        bk = 1.9 - x
                        wd = 0.50 - 0.02 * bk
                        oil += 0.78 * np.exp(-((a - ye) / wd) ** 4) * ss(-0.6, 1.4, bk) * np.exp(-max(bk - 1.2, 0) / 3.2) * ss(0.33, 0.74, fbm(x * 0.7, a * 19, 2.0, 4))
                        soot += 0.42 * np.exp(-((a - ye) / (wd * 1.2)) ** 2) * ss(-0.4, 1.0, bk) * np.exp(-max(bk - 1.0, 0) / 3.0) * (0.4 + fbm(x * 0.8, a * 9, 6.0, 3))
                if nz > 0:
                    for q3 in range(len(CAPS)):
                        bk = b * chord[0, min(int(a / 0.02), 799)] - CAPS[q3, 1] * chord[0, min(int(a / 0.02), 799)]
                        if bk > 0: oil += 0.42 * np.exp(-((a - CAPS[q3, 0]) / (0.045 + 0.03 * bk)) ** 2) * np.exp(-bk / 1.1) * (0.4 + fbm(x * 2, a * 30, 5.0, 2))
            elif k == COWL:
                oil += 0.80 * ss(0.36, 0.72, fbm(a * 1.2, sl * 16, y, 4)) * ss(0.25, 1.2, a) + 0.40 * np.exp(-abs(a - 1.085) / 0.03)
                soot += 0.40 * ss(0.95, 1.4, a) * (0.4 + fbm(a * 3, sl * 7, y, 3))
            elif k == NAC:
                oil += 0.85 * ss(0.32, 0.72, fbm(x * 0.8, sl * 17, y, 4)) * ss(1.0, 3.2, x)
                ang = abs(abs(b) - 2.45)
                soot += 0.62 * np.exp(-(ang / 0.45) ** 2) * (0.55 + 0.7 * fbm(x * 1.2, sl * 8, y, 3))
            elif k == HULL:
                for q in range(3):     # powder smoke behind the guns
                    gx0, gz0, gs = ((7.15, 0.22, 0.62), (-5.35, 0.0, 0.62), (-13.9, 0.1, 0.45))[q]
                    bk = gx0 - x
                    if bk > 0: soot += gs * np.exp(-((z - gz0) / (0.15 + 0.11 * bk)) ** 2) * np.exp(-bk / 1.3) * (0.5 + fbm(x * 2, sl * 20, 0.0, 3))
                oil += 0.70 * ss(-0.70, -1.05, z) * ss(3.8, 0.8, x) * ss(0.36, 0.72, fbm(x * 0.6, sl * 18, 4.0, 4))
                # (the inner engines' smoke along her flanks, back from the wing)
                soot += 0.46 * np.exp(-((z + 0.30) / 0.55) ** 2) * ss(1.2, -1.8, x) * np.exp(-max(-2.0 - x, 0) / 5.5) * (0.25 + 1.1 * fbm(x * 0.5, sl * 5, 8.0, 4))
                soot += 0.25 * np.exp(-((b) / 0.30) ** 2) * ss(2.7, 2.2, x) * np.exp(-max(2.4 - x, 0) / 0.9)
            elif k == TUR:
                soot += 0.25 * ss(0.4, 0.8, fbm(x * 4, y * 4, z * 4, 3))
            if grey: soot *= PALE_TURBO if k == WING else PALE_SMOKE; oil *= PALE_OIL
            dirt = min(dirt, 1.3) * 0.52; soot = min(soot, 0.94); oil = min(oil, 0.80)
            line = np.exp(-(seam / (ln * 1.35)) ** 2) * min(1.0, 0.0024 / ln) * 0.88 * faint
            grain = 1 + 0.22 * (fbm(x * 45, y * 45, z * 45, 2) - 0.5) + 0.05 * fine
            bare = 0.80 + 0.35 * fbm(x * 20, y * 20, z * 20, 2) if m > 0 else 0.0
            # (twice over: as she is painted, and as the same place of one nearly new, only to know how far apart they are)
            now, then, keep = 0.0, 0.0, 0.0
            for q in range(3):
                for new in range(2):
                    m1, r1, d1, s1, o1, l1 = (m * NEW[0], rub * NEW[1], dirt * NEW[2], soot * NEW[3], oil * NEW[4], line * NEW[5]) if new else (m, rub, dirt, soot, oil, line)
                    v = col[r, c, q] * grain
                    v = v * (1 - r1) + r1 * (v * 1.35 + 0.012)
                    v = v * (1 - m1) + P[5, q] * m1 * bare
                    v = v * (1 - d1 * (1 - 0.4 * m1)) + P[8, q] * d1 * (1 - 0.4 * m1) * 0.75
                    v = v * (1 - o1) + P[7, q] * o1
                    v = v * (1 - s1) + P[6, q] * s1
                    v = v * (1 - l1)
                    if new: then += LIT[q] * v
                    else: now += LIT[q] * v; keep = v
                col[r, c, q] = keep
            worn[r, c] += np.log2((now + 0.0012) / (then + 0.0012))
            R = rgh[r, c]
            R = R * (1 - rub) + 0.62 * rub
            R = R * (1 - m) + (0.46 + 0.20 * fbm(x * 25, y * 25, z * 25, 2)) * m
            R = R + 0.10 * dirt + 0.14 * soot - 0.20 * oil * (soot < 0.2) + 0.05 * line
            R += 0.10 * (st - 0.5) + 0.05 * fine
            rgh[r, c] = min(max(R, 0.46), 0.96)
            met[r, c] = 0.55 * m * (1 - 0.6 * dirt) * (1 - soot) * (1 - 0.5 * oil)
            hgt[r, c] = h - 0.00010 * m


# doors and hatches: kind, side (0 both), then along / across from and to, corner, plain?
BOX = np.array([
    [HULL, 1, -7.38, -6.70, 1.12, 2.10, 0.06, 1],          # the crew's door, starboard side aft
    [HULL, 0, -0.10, 2.43, 3.55, 4.2, 0.0, 0], [HULL, 0, -0.10, 2.43, -4.2, -3.55, 0.0, 0],          # bomb doors
    [HULL, -1, 4.55, 5.25, -3.75, -3.15, 0.05, 1],        # the nose hatch
    [HULL, 0, 0.55, 2.0, 0.30, 0.95, 0.12, 1], [HULL, 0, 0.55, 2.0, -0.95, -0.30, 0.12, 1],     # dinghies in her roof
    [HULL, 1, -2.95, -2.55, 1.0, 1.32, 0.03, 1], [HULL, -1, 1.55, 1.95, -1.75, -1.45, 0.03, 1], [HULL, 1, 3.95, 4.3, 1.62, 1.9, 0.03, 1],
    [HULL, -1, -9.1, -8.7, -1.0, -0.7, 0.03, 1], [HULL, 1, -10.0, -9.6, 0.9, 1.15, 0.03, 1], [HULL, -1, 6.05, 6.4, -2.35, -2.05, 0.03, 1],
    [NAC, 0, 2.2, 2.75, -0.35, 0.35, 0.04, 1]], float)


def chords():
    y = (np.arange(800) + 0.5) * 0.02
    a = S.wing_plan(np.minimum(y, S.SEMI - 1e-3)); w = a[0] - a[1] + 0.62 * np.exp(-(np.maximum(y - 1.08, 0) / 0.36) ** 1.25)
    b = S.tail_plan(np.minimum(y, S.TAIL_SEMI - 1e-3)); z = (np.arange(800) + 0.5) * 0.0125
    return np.stack([w, b[0] - b[1], S.fin_plan(np.minimum(z, S.FIN_TOP - 1e-3))[0]])


# ------------------------------------------------------------------------------------------------ markings
def lin8(im):
    c = im[..., :3].astype(np.float32) / 255
    return np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4)


def stamp(A, kd, col, rgh, info, kind, sel, U, V, pic, w, h, strength=0.94, rough=0.42):
    """Lay a picture on her: U to its right, V up, in metres from its middle."""
    m = (kd == kind) & sel
    rows = np.flatnonzero(m.any(1)); cols = np.flatnonzero(m.any(0))
    if not len(rows): return print("  nothing under a marking!")
    sl = (slice(rows[0], rows[-1] + 1), slice(cols[0], cols[-1] + 1))
    a = A[sl]; mm = m[sl]
    u, v = U(a), V(a)
    mm &= (np.abs(u) < w / 2) & (np.abs(v) < h / 2)
    r, c = np.nonzero(mm)
    if not len(r): return print("  nothing under a marking!")
    H, W = pic.shape[:2]
    # shrink first so that a coarse sheet does not sparkle
    i = np.clip((h / 2 - v[r, c]) / h * H, 0, H - 1.001); j = np.clip((u[r, c] + w / 2) / w * W, 0, W - 1.001)
    i0, j0 = i.astype(int), j.astype(int); fi, fj = (i - i0)[:, None], (j - j0)[:, None]
    P = np.concatenate([lin8(pic), pic[..., 3:].astype(np.float32) / 255], -1)
    P[..., :3] *= P[..., 3:]
    q = P[i0, j0] * (1 - fi) * (1 - fj) + P[i0 + 1, j0] * fi * (1 - fj) + P[i0, j0 + 1] * (1 - fi) * fj + P[i0 + 1, j0 + 1] * fi * fj
    al = q[:, 3:] * strength
    rgb = q[:, :3] / np.maximum(q[:, 3:], 1e-4)
    R, C = r + sl[0].start, c + sl[1].start
    old = col[R, C]
    lum = old.mean(1, keepdims=True) / 0.09                     # the paint under it shows its patches through
    rgb = rgb * (0.93 + 0.07 * np.clip(lum, 0.4, 1.8))
    col[R, C] = old * (1 - al) + rgb * al
    rgh[R, C] = rgh[R, C] * (1 - al[:, 0]) + rough * al[:, 0]


def markings(A, kd, col, rgh, info, px, sheet, art="/mnt/project-files/battle-models/air/noseart/art-014.png"):
    from PIL import Image
    p = max(px, 180)
    Y = lambda a: a[..., 1]; X = lambda a: a[..., 0]; Z = lambda a: a[..., 2]
    if sheet == "skinA":
        def side(s, x0, z0, pic, w, h, reach=1.6, **k):
            # on her side: right in the picture is aft to port, forward to starboard; up is up along her skin
            g0 = float(__import__("airframe").girth(np.array([x0]), np.array([S_angle(x0, z0)]))[0])
            stamp(A, kd, col, rgh, info, HULL, (Y(A) * s > 0) & (np.abs(X(A) - x0) < w / 2 + .1), lambda a: (x0 - X(a)) * (-s), lambda a: g0 - np.abs(a[..., 7]), pic, w, h, **k)
        sb, w, h = K.star_bar(0.54, p)
        vk, vw, vh = K.word("VK", 0.86, 0.130, p, K.WHITE); a1, aw, ah = K.word("A", 0.86, 0.130, p, K.WHITE)
        for s in (1, -1):
            side(s, -3.42, 0.03, sb, w, h)
            side(s, -1.55, 0.03, vk, vw, vh)
            side(s, -6.62 if s < 0 else -6.42, 0.06, a1, aw, ah)
            fs = (Y(A) * s >= 0)
            U = lambda a, s=s: (X(a) + 10.36) * s
            t, tw, th = K.triangle(1.42, 1.30, "C", p); stamp(A, kd, col, rgh, info, FIN, fs, U, lambda a: Z(a) - 3.86, t, tw, th)
            n, nw, nh = K.word("231400", 0.27, 0.047, max(p, 360), K.YELLOW); stamp(A, kd, col, rgh, info, FIN, fs, U, lambda a: Z(a) - 2.95, n, nw, nh)
            l, lw, lh = K.word("A", 0.60, 0.095, p, K.YELLOW); stamp(A, kd, col, rgh, info, FIN, fs, U, lambda a: Z(a) - 2.38, l, lw, lh)
        im = np.asarray(Image.open(art).convert("RGBA"))
        side(-1, 4.78, 0.42, im, 1.72, 1.72 * im.shape[0] / im.shape[1], strength=0.96)
        b, bw, bh = K.bombs(47, 900); side(-1, 3.42, 0.62, b, bw, bh)
        for txt, x, z, hh, s in ((("U.S. ARMY  B-17G", "SERIAL NO. 42-31400", "SERVICE THIS AIRPLANE WITH", "GRADE 100 FUEL"), 5.38, -0.28, 0.020, -1), (("RESCUE", "CUT HERE"), -7.9, 0.12, 0.032, 1), (("RESCUE", "CUT HERE"), -8.2, 0.12, 0.032, -1),
                                 (("FIRST AID",), -6.55, -0.42, 0.03, -1), (("EMERGENCY", "RELEASE"), 2.6, 0.72, 0.026, 1)):
            t, tw, th = K.stencil(txt, hh, 1); side(s, x, z, t, tw, th, strength=0.8)
    else:
        sb, w, h = K.star_bar(1.02, p)
        # port upper, starboard under: read with her nose up
        stamp(A, kd, col, rgh, info, WING, (Y(A) < 0) & (A[..., 5] > 0), lambda a: Y(a) + 11.45, lambda a: X(a) - 0.72 - 0.0, sb, w, h)
        stamp(A, kd, col, rgh, info, WING, (Y(A) > 0) & (A[..., 5] < 0), lambda a: -(Y(a) - 11.45), lambda a: X(a) - 0.72, sb, w, h)
        t, tw, th = K.stencil(("NO STEP",), 0.055, 1)
        for y in (3.9, 5.2, 7.4):
            for s in (1, -1):
                x0 = S.wing(np.array([y]), np.array([0.745]), 1)[0, 0]
                stamp(A, kd, col, rgh, info, WING, (Y(A) * s > 0) & (A[..., 5] > 0), lambda a: Y(a) - s * y, lambda a: X(a) - x0, t, tw, th, strength=0.75)


def S_angle(x, z):
    th = np.linspace(0.05, np.pi - 0.05, 2000); q = S.hull(np.full(2000, x), th)[:, 2]
    return th[np.argmin(np.abs(q - z))]


# ------------------------------------------------------------------------------------------------ finish
@njit(parallel=True, cache=True)
def spread(kd, arrs, n):
    """Carry the edge of each island out over the empty texels beside it."""
    H, W = kd.shape
    for _ in range(n):
        k2 = kd.copy()
        for r in prange(1, H - 1):
            for c in range(1, W - 1):
                if k2[r, c]: continue
                for a, b in ((0, 1), (0, -1), (1, 0), (-1, 0)):
                    if k2[r + a, c + b]:
                        kd[r, c] = k2[r + a, c + b]
                        for q in range(arrs.shape[2]): arrs[r, c, q] = arrs[r + a, c + b, q]
                        break


@njit(parallel=True, cache=True)
def normals(h, kd, px, out, gain):
    H, W = h.shape
    for r in prange(H):
        for c in range(W):
            if kd[r, c] == 0:
                out[r, c, 0] = 0.5; out[r, c, 1] = 0.5; out[r, c, 2] = 1.0; continue
            a, b = max(c - 1, 0), min(c + 1, W - 1); u, d = max(r - 1, 0), min(r + 1, H - 1)
            gx = (h[r, b] - h[r, a]) * px / 2 * gain; gy = (h[u, c] - h[d, c]) * px / 2 * gain
            if kd[r, a] != kd[r, b]: gx = 0.0
            if kd[u, c] != kd[d, c]: gy = 0.0
            L = 1 / np.sqrt(gx * gx + gy * gy + 1)
            out[r, c, 0] = 0.5 - 0.5 * gx * L; out[r, c, 1] = 0.5 - 0.5 * gy * L; out[r, c, 2] = 0.5 + 0.5 * L


WORN = 32.0     # (steps of a picture's 255 to a doubling: M_AirHull's "255 / 32")


def srgb(c):
    return np.where(c <= 0.0031308, c * 12.92, 1.055 * np.power(np.maximum(c, 1e-6), 1 / 2.4) - 0.055)


def main(kitf, out, px=360.0, bare=False):
    """bare: no stars, letters or nose art: the battle lays those itself, for each machine her own"""
    from PIL import Image
    Image.MAX_IMAGE_PIXELS = None
    kit = pickle.load(open(kitf, "rb"))
    os.makedirs(out, exist_ok=True)
    W = int(round(8192 * px / 360)); ch = chords()
    rng = np.random.default_rng(1)
    for sheet in ("skinA", "skinB"):
        t = time.time()
        A, kd = lay(kit, sheet, px, W)
        col = np.zeros((W, W, 3), np.float32); rgh = np.zeros((W, W), np.float32); met = np.zeros((W, W), np.float32); hgt = np.zeros((W, W), np.float32); worn = np.zeros((W, W), np.float32); info = np.zeros((W, W), np.uint8)
        coat(A, kd, PAL, col, rgh, info, worn)
        print(sheet, "coat", round(time.time() - t, 1), flush=True)
        if not bare: markings(A, kd, col, rgh, info, px, sheet)
        work(A, kd, PAL, col, rgh, met, hgt, info, worn, px, ch, BOX)
        print(sheet, "work", round(time.time() - t, 1), flush=True)
        del A
        st = np.concatenate([col, rgh[..., None], met[..., None], hgt[..., None], worn[..., None]], -1); del col, rgh, met, worn
        spread(kd, st, 6)
        nm = np.empty((W, W, 3), np.float32); normals(st[..., 5], kd, px, nm, 1.0)
        d = lambda: rng.random((W, W, 1), np.float32) - 0.5
        save = lambda a, n: Image.fromarray(a).save(f"{out}/{n}.png", compress_level=1)
        fill = (kd == 0)
        c8 = np.empty((W, W, 3), np.uint8)
        for r in range(0, W, 1024): c8[r:r + 1024] = (srgb(st[r:r + 1024, :, :3]) * 255 + 0.5).clip(0, 255)
        c8[fill] = (92, 90, 68)
        save(c8, sheet + "_colour")
        save((nm * 255 + 0.5 + d() * 0.98).clip(0, 255).astype(np.uint8), sheet + "_normal")
        orm = np.zeros((W, W, 3), np.uint8); orm[..., 0] = 255; orm[..., 1] = (st[..., 3] * 255).clip(0, 255); orm[..., 2] = (st[..., 4] * 255).clip(0, 255); orm[fill] = (255, 130, 0)
        save(orm, sheet + "_orm")
        # (how far each place is from one of her nearly new, in doublings of its light: 128 none, 32 to one, game.py's red of her finish)
        far = (st[..., 6] * WORN + 128.5).clip(0, 255).astype(np.uint8); far[fill] = 128; save(far, sheet + "_worn")
        print(sheet, "saved", round(time.time() - t, 1), flush=True)


if __name__ == "__main__":
    px = float(sys.argv[sys.argv.index("--px") + 1]) if "--px" in sys.argv else 360.0
    main(sys.argv[1], sys.argv[2], px, "--bare" in sys.argv)
