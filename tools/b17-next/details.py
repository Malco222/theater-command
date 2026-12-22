"""Engines, airscrews, turbos, guns, turrets, fittings, what is inside her, and her crew."""
import numpy as np
import shape as S
from mesh import *
from airframe import on_side, on_top, K_TURRET, bis
import crew

R_ = np.radians


def rot(axis, a):
    axis = np.asarray(axis, float) / np.linalg.norm(axis)
    K = np.array([[0, -axis[2], axis[1]], [axis[2], 0, -axis[0]], [-axis[1], axis[0], 0]])
    return np.eye(3) + np.sin(a) * K + (1 - np.cos(a)) * K @ K


def move(PT, A=None, at=(0, 0, 0)):
    P, T = PT
    P = P if A is None else P @ np.asarray(A).T
    if A is not None and np.linalg.det(A) < 0:
        T = T[:, [0, 2, 1]]
    return P + np.asarray(at, float), T


def mirror(PT):
    return PT[0] * [1, -1, 1], PT[1][:, [0, 2, 1]]


# ------------------------------------------------------------------------------------------------ engine
def cylinder():
    """One of the nine: along +x from the crankcase; fins, head, two rocker boxes. (parts by material)"""
    def fins(x0, x1, n, r, rf):
        out = []
        p = (x1 - x0) / n
        for i in range(n):
            a = x0 + i * p
            out += [(a, r), (a + p * 0.42, r), (a + p * 0.50, rf), (a + p * 0.86, rf), (a + p * 0.94, r)]
        return out
    barrel = lathe(fins(0.245, 0.405, 9, 0.072, 0.092), n=22)
    head = lathe(fins(0.405, 0.545, 7, 0.088, 0.112) + [(0.55, 0.085), (0.575, 0.06), (0.58, 0.001)], n=22)
    boxes = [box((0.556, s * 0.066, 0.004), (0.055, 0.052, 0.13), bevel=0.014) for s in (1, -1)]
    base = lathe([(0.19, 0.10), (0.235, 0.10), (0.245, 0.088)], n=22)
    return {"cylinder": [barrel], "head": [head] + boxes, "crank": [base]}


def engine(kit, side, inner, phase):
    e = S.ENG[inner]
    ws = "wing.port" if side < 0 else "wing.starboard"
    c = np.array([e.lip - 0.235, e.y * side, e.z])
    parts = {}
    cyl = cylinder()
    for i in range(9):
        a = i * 2 * np.pi / 9
        rad = np.array([0, np.sin(a), np.cos(a)]); tan = np.array([0, np.cos(a), -np.sin(a)]); fw = np.array([1.0, 0, 0])
        A = np.stack([rad, tan, fw], 1)
        for m, L in cyl.items():
            parts.setdefault(m, []).extend(move(q, A, c) for q in L)
        for s in (1, -1):         # push rods, and the leads to the plugs
            p0 = c + rad * 0.20 + tan * s * 0.028 + fw * 0.125
            p1 = c + rad * 0.545 + tan * s * 0.066 + fw * 0.062
            parts.setdefault("black", []).append(rod(p0, p1, 0.0115, n=8))
        a2 = a + np.pi / 9
        q0 = c + 0.262 * np.array([0, np.sin(a2), np.cos(a2)]) + fw * 0.135
        q1 = c + rad * 0.47 + tan * 0.055 + fw * 0.105
        mid = (q0 + q1) / 2 + fw * 0.05
        t = np.linspace(0, 1, 7)[:, None]
        parts.setdefault("lead", []).append(tube((1 - t) ** 2 * q0 + 2 * t * (1 - t) * mid + t * t * q1, 0.0075, 6))
        # baffle between two cylinders
        b = np.array([0, np.sin(a2), np.cos(a2)]); bt = np.array([0, np.cos(a2), -np.sin(a2)])
        parts.setdefault("duct", []).append(box(c + b * 0.47 - fw * 0.02, (0.24, 0.17, 0.012), axes=np.stack([b, bt, fw])))
    parts["crank"].append(lathe([(-0.10, 0.215), (0.09, 0.215), (0.115, 0.205), (0.13, 0.17), (0.20, 0.158), (0.29, 0.120), (0.33, 0.088), (0.345, 0.080), (0.345, 0.05)], c, (1, 0, 0), 40))
    for i in range(18):       # nuts round the nose case
        a = i * 2 * np.pi / 18
        parts["crank"].append(rod(c + [0.11, 0.187 * np.sin(a), 0.187 * np.cos(a)], c + [0.128, 0.187 * np.sin(a), 0.187 * np.cos(a)], 0.008, n=6))
    th = np.linspace(0, 2 * np.pi, 41)[:-1]
    parts["lead"].append(tube(c + np.stack([0 * th + 0.135, 0.262 * np.sin(th), 0.262 * np.cos(th)], 1), 0.014, 8, closed=True))
    for s, a in ((0.075, 0.30), (0.075, -0.30)):
        parts["head"].append(lathe([(0, 0.052), (0.10, 0.052), (0.125, 0.036), (0.126, 0.001)], c + [0.12, 0.135 * np.sin(a), 0.135 * np.cos(a)], (1, 0, 0), 16))
    parts["duct"].append(lathe([(0, 0.01), (0, 0.655)], c - [0.13, 0, 0], (1, 0, 0), 40))
    for m, L in parts.items():
        solid(kit, "engine", m, ws, join(*L), 38)
    airscrew(kit, side, inner, phase)
    turbo(kit, side, inner)


def blade():
    """One blade standing on +z, its axis the airscrew's x; leading edge toward +y."""
    R = 1.765
    r = np.concatenate([np.linspace(0.16, 0.45, 9), np.linspace(0.45, 1.62, 26)[1:-1], [1.62], R - 0.145 * (1 - np.sin(np.linspace(0, np.pi / 2, 9)[1:]))])
    k = r / R
    ch = np.interp(k, [0.09, 0.17, 0.28, 0.42, 0.58, 0.75, 0.9, 1.0], [0.105, 0.110, 0.165, 0.222, 0.246, 0.232, 0.196, 0.165])
    from scipy.interpolate import PchipInterpolator
    ch = PchipInterpolator([0.09, 0.17, 0.28, 0.42, 0.58, 0.75, 0.9, 1.0], [0.105, 0.110, 0.165, 0.222, 0.246, 0.232, 0.196, 0.165])(k)
    th = PchipInterpolator([0.09, 0.17, 0.28, 0.42, 0.7, 1.0], [1.0, 0.85, 0.36, 0.17, 0.095, 0.06])(k)
    tw = R_(PchipInterpolator([0.09, 0.3, 0.5, 0.75, 1.0], [62, 53, 41, 31, 24.5])(k))
    tip = np.sqrt(np.clip(1 - ((r - 1.62) / 0.147) ** 2, 0, 1)); tip = np.where(r > 1.62, tip, 1.0)
    ch = ch * np.maximum(tip, 0.02)
    a = np.linspace(0, 2 * np.pi, 28, endpoint=False)
    u = 0.5 + 0.5 * np.cos(a)
    y_ = np.sign(np.sin(a)) * S.foil(1 - u) / S._FM * 0.5
    y_ = np.where(np.sin(a) > 0, y_ * 1.25, y_ * 0.75)
    rd = np.clip((th - 0.5) / 0.5, 0, 1)[:, None]              # round at the root
    Xc = (u - 0.42)[None] * ch[:, None]
    Yc = y_[None] * (ch * th)[:, None]
    Xr, Yr = np.cos(a)[None] * 0.053, np.sin(a)[None] * 0.053
    Xc = Xc * (1 - rd) + Xr * rd; Yc = Yc * (1 - rd) + Yr * rd
    # chordwise direction lies tw from the plane of turning
    P = np.stack([Yc * np.cos(tw)[:, None] + Xc * np.sin(tw)[:, None], Xc * np.cos(tw)[:, None] - Yc * np.sin(tw)[:, None], np.broadcast_to(r[:, None], Xc.shape)], -1)
    return P, r


def airscrew(kit, side, inner, phase):
    e = S.ENG[inner]
    n = {(-1, False): 1, (-1, True): 2, (1, True): 3, (1, False): 4}[(side, inner)]
    part = f"prop.{n}"
    at = np.array([e.prop, e.y * side, e.z])
    G, r = blade()
    nr, na = G.shape[:2]
    T = quads(nr, na, True)
    P = G.reshape(-1, 3)
    if np.einsum("ij,ij->i", P[T[:, 0]] - [0, 0, 1], np.cross(P[T[:, 1]] - [0, 0, 1], P[T[:, 2]] - [0, 0, 1])).sum() < 0:
        T = T[:, [0, 2, 1]]
    cap = np.stack([np.full(na - 2, (nr - 1) * na), (nr - 1) * na + np.arange(1, na - 1), (nr - 1) * na + np.arange(2, na)], 1)
    rr = r[(T // na)].min(1)
    for i in range(3):
        A = rot((1, 0, 0), phase + i * 2 * np.pi / 3)
        for m, sel in (("blade", rr < 1.6199), ("tip", rr >= 1.6199)):
            q, Nn, t = smooth_normals(P @ A.T + at, T[sel])
            kit.add("airscrew", m, part, q, Nn, t)
        z = A @ np.array([0, 0, 1.0])
        solid(kit, "airscrew.hub", "steel", part, lathe([(0.03, 0.088), (0.15, 0.088), (0.165, 0.078), (0.17, 0.066), (0.20, 0.062), (0.205, 0.05)], at, z, 24), 35)
    solid(kit, "airscrew.hub", "steel", part, lathe([(-0.12, 0.07), (-0.10, 0.10), (0.07, 0.105), (0.085, 0.10)], at, (1, 0, 0), 32), 35)
    solid(kit, "airscrew.dome", "alu", part, lathe([(0.075, 0.108), (0.095, 0.110), (0.10, 0.104), (0.20, 0.100), (0.255, 0.085), (0.285, 0.058), (0.30, 0.030), (0.302, 0.001)], at, (1, 0, 0), 32), 35)
    for i in range(8):
        a = i * np.pi / 4
        solid(kit, "airscrew.hub", "steel", part, rod(at + [0.092, 0.092 * np.sin(a), 0.092 * np.cos(a)], at + [0.106, 0.092 * np.sin(a), 0.092 * np.cos(a)], 0.009, n=6), 35)


def nac_bottom(e, x):
    x0, x1 = e.back + 0.24, (0.35 if e.inner else 0.15)
    return S.nacelle(e, np.array([(x - x0) / (x1 - x0)]), np.array([np.pi]))[0, 2]


def turbo(kit, side, inner):
    """The supercharger under each nacelle: scroll, wheel with its buckets, hood, and the exhaust pipe that feeds it."""
    e = S.ENG[inner]
    ws = "wing.port" if side < 0 else "wing.starboard"
    x = 1.62 if inner else 2.02
    zb = min(nac_bottom(e, x), S.wing(np.array([e.y]), np.array([0.45]), -1)[0, 2] - 0.05)
    c = np.array([x, e.y, zb + 0.02])
    L = {"exhaust": [], "steel": [], "duct": [], "hot": []}
    dn = (0, 0, -1)
    L["exhaust"] += [lathe([(-0.14, 0.33), (0.02, 0.33), (0.055, 0.315), (0.066, 0.29), (0.055, 0.262), (0.02, 0.255), (-0.04, 0.25)], c, dn, 48)]
    L["duct"] += [lathe([(0.0, 0.26), (-0.001, 0.01)], c, (0, 0, 1), 36)]
    L["hot"] += [lathe([(0.0, 0.145), (0.035, 0.145), (0.05, 0.125), (0.055, 0.06), (0.075, 0.045), (0.078, 0.001)], c, dn, 32)]
    for i in range(36):
        a = i * 2 * np.pi / 36
        r = np.array([np.cos(a), np.sin(a), 0]); t = np.array([-np.sin(a), np.cos(a), 0])
        ax = np.stack([r, (t + np.array([0, 0, 0.9])) / np.sqrt(1.81), np.cross(r, (t + np.array([0, 0, 0.9])) / np.sqrt(1.81))])
        L["hot"].append(box(c + r * 0.195 - [0, 0, 0.018], (0.095, 0.034, 0.005), axes=ax))
    # cooling cap and its pipe over the wheel
    L["steel"] += [lathe([(0.085, 0.06), (0.10, 0.075), (0.112, 0.06), (0.114, 0.001)], c, dn, 24)]
    q = np.linspace(0, 1, 9)[:, None]
    p0, p1, p2 = c + [0.0, 0.0, -0.10], c + [0.22, 0, -0.17], c + [0.36, 0.0, 0.02]
    L["steel"] += [tube((1 - q) ** 2 * p0 + 2 * q * (1 - q) * p1 + q * q * p2, 0.022, 10)]
    # exhaust pipe down her outer flank
    s = 1.0 if not inner else 1.0
    xs = np.linspace(e.back + 0.20, x + 0.28, 22)
    pth = []
    for X in xs:
        u = (X - (e.back + 0.24)) / ((0.35 if inner else 0.15) - (e.back + 0.24))
        w = (e.back + 0.20 - X) / (e.back - 0.08 - x)
        th = np.interp(w, [0, 0.75, 1.0], [R_(128), R_(150), R_(172)])
        g = S.nacelle(e, np.array([max(u, 0.0)]), np.array([th]))[0]
        n = np.array([0, np.sin(th), np.cos(th)])
        g = g + n * 0.012
        g[2] = min(g[2], zb + 0.35)
        pth.append(g)
    L["exhaust"] += [tube(np.array(pth), 0.092, 16)]
    for k in (4, 9, 14):
        d = pth[k + 1] - pth[k]
        L["steel"].append(lathe([(-0.018, 0.099), (0.018, 0.099)], pth[k], d, 20))
    for m, l in L.items():
        PT = join(*l)
        solid(kit, "turbo", m, ws, PT if side > 0 else mirror(PT), 35)


# ------------------------------------------------------------------------------------------------ guns
def browning(muzzle, back, flash=False):
    """A .50 calibre Browning: its muzzle at `muzzle`, pointing away from `back`. Parts by material."""
    m, b = np.asarray(muzzle, float), np.asarray(back, float)
    d = m - b; d /= np.linalg.norm(d)
    a, up, _ = frame(d)
    if up[2] < 0:
        a, up = -a, -up
    A = np.stack([d, a, up])
    L = 1.45
    o = m - d * L
    g, dk = [], []
    g.append(box(o + d * 0.20, (0.60, 0.070, 0.13), A, 0.012))
    g.append(box(o + d * 0.16 + up * 0.072, (0.40, 0.060, 0.022), A, 0.008))
    prof = [(0.50, 0.030), (0.515, 0.034), (0.54, 0.034), (0.55, 0.0285)]
    for i in range(9):          # the slotted jacket, as rings
        x = 0.565 + i * 0.030
        prof += [(x, 0.0285), (x + 0.004, 0.0245), (x + 0.017, 0.0245), (x + 0.021, 0.0285)]
    prof += [(0.85, 0.0285), (0.86, 0.031), (0.89, 0.031), (0.895, 0.0185), (1.43, 0.0165), (1.44, 0.0165), (1.45, 0.012), (1.45, 0.0066), (1.40, 0.0060)]
    g.append(lathe(prof, o, d, 18))
    dk.append(lathe([(1.41, 0.006), (1.4101, 0.0001)], o, d, 10))
    g.append(box(o + d * 0.12 - a * 0.05, (0.10, 0.03, 0.02), A, 0.004))      # charging handle
    return {"gunmetal": g, "duct": dk}, (d, a, up, o)


def put_guns(kit, name, part, pairs, extra=None):
    L = {}
    for m, b in pairs:
        g, _ = browning(m, b)
        for k, v in g.items():
            L.setdefault(k, []).extend(v)
    for k, v in (extra or {}).items():
        L.setdefault(k, []).extend(v)
    for k, v in L.items():
        if v:
            solid(kit, name, k, part, join(*v), 35)


def sheet_uv(kit, name, part, PT, at, wrap, along, u0, v0, scale=1.0, mat="skinB", crease=50):
    """A turned shape laid on sheet B: round her on u, along on v."""
    P, N, T = smooth_normals(PT[0], PT[1], crease)
    a, b, d = along
    q = P - at
    ang = np.arctan2(q @ b, q @ a)
    r = np.hypot(q @ a, q @ b)
    h = q @ d
    # meridian length: height plus how far in
    v = h + (r.max() - r) * np.sign(h) * 0.8
    tri = ang[T]
    w = (tri.max(1) - tri.min(1)) > np.pi
    P2, N2, A2, V2 = [P], [N], [ang], [v]
    if w.any():
        t = T[w]; aa = ang[t]; aa = np.where(aa < 0, aa + 2 * np.pi, aa)
        k = len(P); T = T.copy(); T[w] = np.arange(3 * w.sum()).reshape(-1, 3) + k
        P2.append(P[t].reshape(-1, 3)); N2.append(N[t].reshape(-1, 3)); A2.append(aa.reshape(-1)); V2.append(v[t].reshape(-1))
    P, N, ang, v = np.concatenate(P2), np.concatenate(N2), np.concatenate(A2), np.concatenate(V2)
    uv = np.stack([u0 + (ang + np.pi) * wrap, v0 + v - v.min()], 1) / M
    print(name, "sheet", (uv.min(0) * M).round(2), (uv.max(0) * M).round(2))
    kit.add(name, mat, part, P, N, fix(P, N, T), uv, np.stack([ang, v], 1), kind=K_TURRET)


def turrets(kit):
    X, Y, Z = np.eye(3)
    # chin: a drum under her nose with a fairing behind it
    c = np.array([7.06, 0, -0.80])
    prof = [(-0.48, 0.0005), (-0.475, 0.12), (-0.455, 0.22), (-0.41, 0.315), (-0.33, 0.385), (-0.22, 0.418), (-0.08, 0.43), (0.10, 0.43), (0.25, 0.42)]
    P, T = lathe(prof, c, (0, 0, 1), 64)
    sheet_uv(kit, "chin", "turret.1", (P, T), c, 0.43, (X, Y, Z), 15.6, 0.4)
    solid(kit, "chin.ring", "frame", "plane", lathe([(-0.02, 0.436), (-0.01, 0.45), (0.05, 0.455), (0.09, 0.44)], c + [0, 0, 0.10], (0, 0, 1), 56), 35)
    # the fairing
    xs = np.linspace(7.05, 5.35, 26); th = np.linspace(R_(80), R_(280), 41)
    k = (7.05 - xs) / 1.7
    w = 0.43 * np.clip(1 - k ** 2.2, 0, 1) ** 0.75 + 0.002; dep = np.interp(k, [0, 1], [0.30, 0.0]) + 0.22 * np.sin(np.pi * np.clip(k, 0, 1)) * 0.35
    zt = S.hull(xs, np.full(26, np.pi))[:, 2] + 0.16
    zb = np.minimum(zt - 0.18 - dep * (1 - k ** 2.5), zt)
    zc = np.maximum(zt - 0.06, zb + 0.02)
    G = np.stack([np.broadcast_to(xs[:, None], (26, 41)), w[:, None] * np.sin(th), zc[:, None] + (zc - zb)[:, None] * np.minimum(np.cos(th) * 1.0, 0.25)], -1)
    P, N, T = smooth_normals(G.reshape(-1, 3), quads(26, 41), 60)
    if (N * (P - [6.3, 0, -0.6])).sum() < 0:
        N, T = -N, T[:, [0, 2, 1]]
    uv = np.stack([18.6 + (7.05 - P[:, 0]), 1.2 + P[:, 1] * 1.3], 1) / M
    kit.add("chin.fairing", "skinB", "plane", P, N, T, uv, np.stack([P[:, 1], P[:, 0]], 1), kind=K_TURRET)
    ex = {"duct": [box((7.42, s * 0.16, -0.93), (0.16, 0.085, 0.24), bevel=0.02) for s in (1, -1)], "canvas": [lathe([(0, 0.062), (0.05, 0.058), (0.09, 0.047), (0.13, 0.036)], (7.42, s * 0.16, -0.985), (0.985, 0, -0.17), 16) for s in (1, -1)]}
    put_guns(kit, "chin.guns", "turret.1.guns", [((8.26, s * 0.16, -1.13), (7.2, s * 0.16, -0.945)) for s in (1, -1)], ex)

    # upper turret: a low metal ring, a clear dome, and the two spines the guns lie between
    c = np.array([3.14, 0, 1.70])
    dome = [(r * np.cos(a), r * np.sin(a)) for r, a in ((1, a) for a in np.linspace(R_(12), R_(90), 16))]
    P, T = lathe([(0.10 + 0.42 * np.sin(a), 0.47 * np.cos(a) ** 0.8 if a < R_(89) else 0.002) for a in np.linspace(0, R_(90), 18)], c, (0, 0, 1), 56)
    solid(kit, "upper.glass", "glass", "turret.2", (P, T), 80)
    fr = [lathe([(-0.20, 0.470), (-0.19, 0.490), (0.085, 0.490), (0.105, 0.480), (0.108, 0.465)], c, (0, 0, 1), 56)]
    def meridian(az, a0, a1, off=0.0, lift=0.008, n=20):
        a = np.linspace(a0, a1, n)
        r = 0.47 * np.cos(a) ** 0.8
        d = np.array([np.cos(az), np.sin(az), 0]); t = np.array([-np.sin(az), np.cos(az), 0])
        return c + r[:, None] * d * (1 + lift) + t * off + (0.10 + 0.42 * np.sin(a))[:, None] * Z * 1.0 + Z * lift
    for az in (R_(38), R_(-38), R_(90), R_(-90), R_(142), R_(-142)):
        fr.append(tube(meridian(az, R_(0), R_(72 if abs(az) > 1 else 60)), 0.011, 8))
    for s in (1, -1):           # fore-and-aft spines beside the guns
        y = 0.135 * s
        a = np.linspace(R_(8), R_(172), 34)
        k = np.sqrt(max(1 - (0.135 / 0.47) ** 2, 0))
        fr.append(tube(c + np.stack([0.475 * k * np.cos(a), np.full(34, y), 0.10 + 0.425 * k * np.sin(a) ** 0.95], 1), 0.017, 10))
    a = np.linspace(0, 2 * np.pi, 41)[:-1]
    fr.append(tube(c + np.stack([0.445 * np.cos(a), 0.445 * np.sin(a), 0 * a + 0.265], 1), 0.010, 8, closed=True))
    solid(kit, "upper.frame", "frame", "turret.2", join(*fr), 50)
    ex = {"inside": [box(c + [0.0, 0, -0.12], (0.50, 0.40, 0.18), bevel=0.03)], "gunmetal": [box(c + [0.16, 0, 0.16], (0.18, 0.12, 0.14), bevel=0.02)],
          "canvas": [box(c + [0.40, s * 0.21, 0.27], (0.05, 0.055, 0.17), bevel=0.02) for s in (1, -1)]}
    put_guns(kit, "upper.guns", "turret.2.guns", [((4.42, s * 0.21, 2.17), (3.2, s * 0.21, 1.93)) for s in (1, -1)], ex)

    # the ball: a riveted steel globe hung in her belly, one round window between its guns
    c = np.array([-2.82, 0, -1.23])
    P, T = ball((0, 0, 0), 0.56, 64, 40)
    # its own axis: the window looks forward and a little down
    A = rot((0, 1, 0), R_(16))
    sheet_uv(kit, "ball", "turret.3.guns", (c + P @ A.T, T), c, 0.52, (A @ Y, A @ Z, A @ X), 15.6, 3.2)
    fd = A @ X; dn = A @ Z
    g = lathe([(0, 0.20), (0.022, 0.198), (0.04, 0.185), (0.046, 0.165)], c + fd * 0.512, fd, 36)
    solid(kit, "ball.ring", "alu", "turret.3.guns", g, 40)
    solid(kit, "ball.glass", "glass", "turret.3.guns", lathe([(0.03, 0.168), (0.044, 0.10), (0.05, 0.001)], c + fd * 0.512, fd, 30), 80)
    solid(kit, "ball.dark", "duct", "turret.3.guns", lathe([(0.022, 0.17), (0.0225, 0.001)], c + fd * 0.512, fd, 30), 80)
    for s in (1, -1):
        d = A @ np.array([0.62, s * 0.72, 0.30]); d /= np.linalg.norm(d)
        solid(kit, "ball.ring", "alu", "turret.3.guns", lathe([(0, 0.105), (0.018, 0.10), (0.022, 0.085)], c + d * 0.545, d, 26), 40)
        solid(kit, "ball.glass", "glassdark", "turret.3.guns", lathe([(0.0145, 0.09), (0.019, 0.001)], c + d * 0.545, d, 24), 80)
        solid(kit, "ball.yoke", "steel", "turret.3", box((c[0], s * 0.60, c[2] + 0.18), (0.16, 0.05, 0.42), bevel=0.02), 35)
    solid(kit, "ball.mount", "frame", "plane", lathe([(0.10, 0.655), (0.02, 0.665), (-0.01, 0.65), (0.0, 0.60), (0.10, 0.59)], (c[0], 0, S.hull(np.array([c[0]]), np.array([np.pi]))[0, 2] - 0.0), (0, 0, 1), 60), 40)
    ex = {"duct": [box(c + fd * 0.47 + np.array([0, s * 0.255, 0.02]), (0.13, 0.075, 0.26), axes=np.stack([fd, Y, dn]), bevel=0.02) for s in (1, -1)]}
    put_guns(kit, "ball.guns", "turret.3.guns", [((-1.60, s * 0.255, -1.58), (-2.6, s * 0.255, -1.285)) for s in (1, -1)], ex)

    # tail stinger
    ex = {"canvas": [lathe([(0.0, 0.165), (-0.05, 0.150), (-0.09, 0.158), (-0.13, 0.128), (-0.17, 0.125), (-0.19, 0.09), (-0.20, 0.001)], (-14.36, 0, 0.10), (1, 0, 0), 28)]}
    put_guns(kit, "tail.guns", "flexgun.6", [((-15.22, s * 0.085, 0.13), (-14.2, s * 0.085, 0.13)) for s in (1, -1)], ex)
    # cheek guns, each through its own window
    for s, n in ((1, 1), (-1, 2)):
        o = np.array([7.02, s * 0.76, 0.32])
        m = np.array([7.86, s * 1.18, 0.20])
        d = (m - o) / np.linalg.norm(m - o)
        put_guns(kit, "cheek.gun", f"flexgun.{n}", [(m, o)], {"steel": [ball(o, 0.055, 18, 10), lathe([(-0.02, 0.075), (0.02, 0.075), (0.03, 0.06)], o, d, 20)]})
    # waist guns
    for s, n in ((1, 3), (-1, 4)):
        o = np.array([-5.36, s * 0.97, 0.05]); m = np.array([-5.62, s * 2.12, -0.09])
        d = (m - o) / np.linalg.norm(m - o)
        q = o - d * 0.02
        ex = {"steel": [rod(q - [0, 0, 0.05], [q[0], s * 0.92, -0.16], 0.022), box(q - [0, 0, 0.05], (0.10, 0.09, 0.05), bevel=0.01)],
              "gunmetal": [rod(o - d * 0.53 + [0.05, 0, -0.03], o - d * 0.53 + [0.05, 0, 0.09], 0.014), rod(o - d * 0.53 - [0.05, 0, 0.03], o - d * 0.53 + [-0.05, 0, 0.09], 0.014)],
              "steel2": [tube(np.array([o + [0.06, -s * 0.08, 0.05], o + [0.18, -s * 0.12, 0.02], o + [0.24, -s * 0.20, -0.16], o + [0.26, -s * 0.34, -0.42]]), [0.03, 0.034, 0.034, 0.034], 6)],
              "crate": [box(o + [0.28, -s * 0.36, -0.55], (0.30, 0.20, 0.28), bevel=0.01)]}
        put_guns(kit, "waist.gun", f"flexgun.{n}", [(m, m - d * 1.45)], ex)
    put_guns(kit, "radio.gun", "flexgun.5", [((-2.10, 0, 2.02), (-1.1, 0, 1.36))], {"steel": [ball((-1.42, 0, 1.50), 0.05, 16, 8)]})


def fittings(kit):
    Z = np.array([0, 0, 1.0])
    # (the navigator's bubble)
    c = np.array([6.29, 0, S.hull(np.array([6.29]), np.array([0.0]))[0, 2]])
    solid(kit, "astro.glass", "glass", "plane", lathe([(0.0, 0.235), (0.05, 0.236), (0.11, 0.22), (0.17, 0.18), (0.21, 0.12), (0.226, 0.06), (0.23, 0.001)], c + [0, 0, -0.01], (0.05, 0, 1), 40), 80)
    # masts, pitot heads, loop aerial, lamps
    L = {"olive": [], "gray": [], "steel": [], "lamp_blue": [], "lamp_red": [], "lamp_green": [], "lamp_white": [], "black": []}
    def blade_mast(p, h, ch, d=1, m="olive"):
        a = np.linspace(0, 2 * np.pi, 20, endpoint=False)
        u = 0.5 + 0.5 * np.cos(a); y = np.sign(np.sin(a)) * S.foil(1 - u) / S._FM * 0.5 * 0.22
        k = np.linspace(0, 1, 5)[:, None]
        cc = ch * (1 - 0.45 * k)
        P = np.stack([p[0] + (u - 0.5)[None] * cc - 0.10 * h * k, p[1] + y[None] * cc, np.broadcast_to(p[2] + d * h * k, (5, 20))], -1).reshape(-1, 3)
        T = quads(5, 20, True)
        T = np.r_[T, np.stack([np.full(18, 80), 80 + np.arange(1, 19), 80 + np.arange(2, 20)], 1)]
        g = np.einsum("ij,ij->i", P[T[:, 0]] - P.mean(0), np.cross(P[T[:, 1]] - P.mean(0), P[T[:, 2]] - P.mean(0))).sum()
        L[m].append((P, T if g > 0 else T[:, [0, 2, 1]]))
    blade_mast((-0.05, 0, S.hull(np.array([-0.05]), np.array([0.0]))[0, 2] - 0.02), 0.42, 0.17)
    blade_mast((2.05, 0.0, -1.14), 0.36, 0.15, -1, "gray")
    # pitot: a pair of L-shaped heads under her nose
    for s in (1, -1):
        p = np.array([5.05, s * 0.42, S.hull(np.array([5.05]), np.array([np.pi - 0.4]))[0, 2]])
        L["gray"].append(tube(np.array([p, p - [0, 0, 0.13], p + [0.03, 0, -0.17], p + [0.08, 0, -0.18], p + [0.34, 0, -0.18]]), 0.015, 10))
        L["steel"].append(lathe([(0, 0.017), (0.07, 0.015), (0.09, 0.008)], p + [0.33, 0, -0.18], (1, 0, 0), 12))
    # direction-finding loop in its football
    a = np.linspace(-np.pi / 2, np.pi / 2, 20)
    L["black"].append(lathe(np.stack([0.24 * np.sin(a), 0.115 * np.cos(a) ** 0.9 + 1e-4], 1), (4.55, -0.38, -1.26), (1, 0, 0), 24))
    L["gray"].append(rod((4.55, -0.38, -1.02), (4.55, -0.38, -1.18), 0.035, 0.03))
    for x in (-6.9, -8.1):
        L["lamp_blue"].append(ball((x, 0, S.hull(np.array([x]), np.array([0.0]))[0, 2]), 0.035, 14, 8, (1, 1, 0.7)))
    for y in (8.0, 10.2, 12.6):
        for s in (1, -1):
            g = S.wing(np.array([y]), np.array([0.30]), 1)[0]
            L["lamp_blue"].append(ball((g[0], s * y, g[2]), 0.03, 14, 8, (1, 1, 0.6)))
    for s, m in ((1, "lamp_green"), (-1, "lamp_red")):
        g = S.wing(np.array([15.28]), np.array([0.16]), 1)[0]
        L[m].append(ball((g[0], s * 15.28, g[2]), 0.052, 16, 10, (1.6, 0.8, 0.6)))
    L["lamp_white"].append(ball((-13.3, 0, 0.62), 0.03, 12, 8))
    # tailwheel, half drawn up
    c = np.array([-8.75, 0, -0.74])
    solid(kit, "tailwheel", "rubber", "tail", lathe([(-0.10, 0.20), (-0.115, 0.25), (-0.10, 0.31), (-0.05, 0.335), (0.05, 0.335), (0.10, 0.31), (0.115, 0.25), (0.10, 0.20)], c, (0, 1, 0), 36), 40)
    # the ribbed walk of vent tubes under the nacelles and drains
    for s in (1, -1):
        for y in (3.42, 5.80):
            g = S.wing(np.array([y]), np.array([0.62]), -1)[0]
            L["gray"].append(tube(np.array([[g[0], s * y, g[2] + 0.02], [g[0] - 0.02, s * y, g[2] - 0.06], [g[0] - 0.12, s * y, g[2] - 0.09]]), 0.013, 8))
    for m, l in L.items():
        if l:
            solid(kit, "fitting", m, "plane", join(*l), 40)
    # her main wheels, half out of the inner nacelles
    for s in (1, -1):
        ws = "wing.port" if s < 0 else "wing.starboard"
        c = np.array([3.02, s * 3.06, -0.42])
        ty = [(-0.20, 0.36), (-0.215, 0.46), (-0.205, 0.58), (-0.16, 0.665), (-0.11, 0.695)]
        for i in range(5):
            y = -0.10 + i * 0.044
            ty += [(y, 0.700), (y + 0.016, 0.700), (y + 0.018, 0.690), (y + 0.028, 0.690)]
        ty += [(0.11, 0.695), (0.16, 0.665), (0.205, 0.58), (0.215, 0.46), (0.20, 0.36)]
        solid(kit, "wheel", "rubber", ws, lathe(ty, c, (0, 1, 0), 72), 40)
        for k in (1, -1):
            solid(kit, "wheel.hub", "alu", ws, lathe([(0.12, 0.365), (0.17, 0.36), (0.175, 0.31), (0.11, 0.26), (0.10, 0.12), (0.16, 0.10), (0.17, 0.001)], c, (0, k, 0), 40), 35)
    # turning lamp behind clear skin in each leading edge: bright dish under glass
    for s in (1, -1):
        y = 9.6
        g = S.wing(np.array([y]), np.array([0.004]), 1)[0]
        solid(kit, "landing.lamp", "lamp_white", "wing.port" if s < 0 else "wing.starboard", ball((g[0] - 0.035, s * y, g[2]), 0.07, 20, 12, (0.8, 1.5, 0.8)), 80)


def interior(kit):
    L = {"inside": [], "wood": [], "black": [], "seat": [], "crate": [], "steel": [], "gray": []}
    # ribs round the inside of her
    th = np.linspace(-np.pi, np.pi, 61)[:-1]
    for x in (7.42, 6.66, 6.12, -0.10, -0.72, -1.76, -3.5, -3.92, -4.34, -4.74, -6.07, -6.5, -6.95, -7.4):
        G = S.hull(np.full(60, x), th); c = np.array([x, 0, S.hull_centre(np.array([x]))[0]])
        L["inside"].append(tube(c + (G - c) * (1 - 0.058 / np.linalg.norm(G - c, axis=1))[:, None], 0.020, 6, closed=True))
    def bulk(x, m="inside", k=0.965):
        G = S.hull(np.full(60, x), th); c = np.array([x, 0, S.hull_centre(np.array([x]))[0]])
        P = np.r_[c + (G - c) * k, [c], c + (G - c) * k - [0.02, 0, 0], [c - [0.02, 0, 0]]]
        i = np.arange(60); j = (i + 1) % 60
        L[m].append((P, np.r_[np.stack([np.full(60, 60), i, j], 1), np.stack([np.full(60, 121), 61 + j, 61 + i], 1), np.stack([i, i + 61, j], 1), np.stack([j, i + 61, j + 61], 1)]))
    bulk(5.66 - 0.05, "inside", 0.90); bulk(3.62, "inside", 0.95); bulk(-2.15); bulk(-7.6)
    L["wood"] += [box((6.55, 0, -0.42), (1.7, 0.78, 0.03)), box((-4.9, 0, -0.74), (3.4, 0.90, 0.03))]
    L["inside"] += [box((4.55, 0, 0.42), (1.9, 1.6, 0.04))]
    # bomb aimer: seat, sight and its stand, panel at his left
    L["seat"] += [box((6.72, 0, -0.06), (0.36, 0.38, 0.06), bevel=0.02)]
    L["black"] += [lathe([(-0.12, 0.05), (0.02, 0.055), (0.03, 0.09), (0.13, 0.09), (0.15, 0.06), (0.21, 0.045), (0.22, 0.001)], (7.74, 0.0, -0.10), (0, 0, 1), 24), box((7.66, 0.10, -0.02), (0.13, 0.10, 0.12), bevel=0.02),
                   box((6.75, -0.70, 0.02), (0.55, 0.05, 0.36), bevel=0.01), box((7.0, 0.62, -0.18), (0.40, 0.12, 0.22), bevel=0.02)]
    L["steel"] += [rod((7.74, 0, -0.42), (7.74, 0, -0.20), 0.035)]
    L["crate"] += [box((6.3, 0.52, -0.25), (0.42, 0.24, 0.30), bevel=0.01), box((6.15, -0.52, -0.12), (0.7, 0.36, 0.04), bevel=0.01), box((-4.2, 0.36, -0.56), (0.4, 0.3, 0.32), bevel=0.01), box((-6.3, -0.30, -0.57), (0.42, 0.3, 0.28), bevel=0.01)]
    # flight deck
    L["black"] += [box((5.06, 0, 1.00), (0.14, 1.10, 0.34), axes=rot((0, 1, 0), 0.25).T, bevel=0.03), box((5.12, 0, 1.18), (0.24, 1.02, 0.03), bevel=0.012), box((4.72, 0, 0.80), (0.34, 0.26, 0.34), bevel=0.03)]
    for s in (1, -1):
        L["seat"] += [box((4.28, s * 0.40, 0.66), (0.44, 0.44, 0.08), bevel=0.03), box((4.04, s * 0.40, 0.98), (0.07, 0.44, 0.62), bevel=0.03)]
        L["black"] += [rod((4.86, s * 0.40, 0.50), (4.80, s * 0.40, 0.98), 0.022), tube(np.array([[4.78, s * 0.40 + 0.17 * np.sin(a), 1.02 + 0.13 * np.cos(a)] for a in np.linspace(R_(-140), R_(140), 20)]), 0.014, 8)]
        for i in range(3):
            for j in range(2):
                L["gray"].append(lathe([(0, 0.045), (0.006, 0.045), (0.007, 0.038), (0.002, 0.036)], (4.985 - 0.02 * j, s * (0.18 + i * 0.13), 1.09 - j * 0.12), (-0.97, 0, 0.25), 16))
    for m, l in L.items():
        if l:
            solid(kit, "inside." + m, m, "plane", join(*l), 35)


def people(kit):
    for s in (1, -1):        # pilots
        crew.add(kit, "pilot", "plane", pelvis=(4.30, s * 0.40, 0.76), chest=(4.29, s * 0.40, 1.10), head=(4.36, s * 0.40, 1.39), look=(1, s * (0.10 if s > 0 else -0.35), 0.0),
                 hands=[(4.76, s * 0.40 + 0.15, 1.02), (4.76, s * 0.40 - 0.15, 1.02)], elbows=[(4.50, s * 0.40 + 0.27, 0.86), (4.50, s * 0.40 - 0.27, 0.86)],
                 knees=[(4.76, s * 0.40 + 0.13, 0.76), (4.76, s * 0.40 - 0.13, 0.76)], feet=[(4.96, s * 0.40 + 0.12, 0.52), (4.96, s * 0.40 - 0.12, 0.52)])
    crew.add(kit, "bombardier", "plane", pelvis=(6.74, 0, 0.06), chest=(7.02, 0, 0.30), head=(7.32, 0, 0.45), look=(1, 0.0, -0.42), hands=[(7.60, 0.15, 0.05), (7.58, -0.14, 0.03)],
             elbows=[(7.24, 0.32, 0.05), (7.24, -0.32, 0.05)], knees=[(7.20, 0.22, 0.02), (7.20, -0.22, 0.02)], feet=[(7.26, 0.20, -0.33), (7.26, -0.20, -0.33)], goggles_up=True)
    crew.add(kit, "navigator", "plane", pelvis=(5.98, -0.34, 0.02), chest=(6.02, -0.38, 0.33), head=(6.11, -0.40, 0.58), look=(0.6, -0.8, -0.2), hands=[(6.40, -0.50, 0.10), (6.32, -0.66, 0.10)],
             elbows=[(6.24, -0.24, 0.12), (6.05, -0.66, 0.12)], knees=[(6.38, -0.42, -0.05), (6.36, -0.24, -0.05)], feet=[(6.42, -0.42, -0.36), (6.40, -0.24, -0.36)], goggles_up=True)
    crew.add(kit, "upper gunner", "turret.2", pelvis=(3.02, 0, 1.18), chest=(3.03, 0, 1.52), head=(3.07, 0, 1.83), look=(1, 0, 0.12), hands=[(3.34, 0.12, 1.66), (3.34, -0.12, 1.66)],
             elbows=[(3.16, 0.27, 1.42), (3.16, -0.27, 1.42)], knees=[(3.10, 0.12, 0.80), (3.10, -0.12, 0.80)], feet=[(3.04, 0.12, 0.42), (3.04, -0.12, 0.42)])
    for s, n in ((1, 3), (-1, 4)):
        crew.add(kit, "waist gunner", "plane", pelvis=(-5.22, s * 0.15, -0.17), chest=(-5.22, s * 0.27, 0.15), head=(-5.24, s * 0.42, 0.405), look=(-0.22, s * 0.95, -0.10),
                 hands=[(-5.18, s * 0.49, 0.13), (-5.30, s * 0.49, 0.13)], elbows=[(-4.96, s * 0.38, -0.02), (-5.50, s * 0.36, -0.02)],
                 knees=[(-5.06, s * 0.32, -0.52), (-5.36, s * 0.30, -0.50)], feet=[(-5.04, s * 0.17, -0.82), (-5.38, s * 0.13, -0.82)])
    crew.add(kit, "tail gunner", "tail", pelvis=(-12.16, 0, 0.22), chest=(-12.40, 0, 0.47), head=(-12.64, 0, 0.735), look=(-1, 0, -0.04), hands=[(-12.94, 0.10, 0.44), (-12.94, -0.10, 0.44)],
             elbows=[(-12.64, 0.24, 0.32), (-12.64, -0.24, 0.32)], knees=[(-12.50, 0.15, 0.0), (-12.50, -0.15, 0.0)], feet=[(-11.95, 0.14, -0.05), (-11.95, -0.14, -0.05)])
    crew.add(kit, "radio gunner", "plane", pelvis=(-0.95, 0.0, 0.60), chest=(-0.98, 0, 0.94), head=(-1.05, 0, 1.22), look=(-1, 0, 0.35), hands=[(-1.02, 0.07, 1.30), (-1.02, -0.07, 1.30)],
             elbows=[(-1.12, 0.26, 1.05), (-1.12, -0.26, 1.05)], knees=[(-1.0, 0.12, 0.2), (-1.0, -0.12, 0.2)], feet=[(-0.95, 0.12, -0.2), (-0.95, -0.12, -0.2)])


def everything(kit):
    ph = {(-1, False): 0.35, (-1, True): 1.32, (1, True): 0.12, (1, False): 0.95}
    for k, p in ph.items():
        engine(kit, k[0], k[1], p)
    turrets(kit); fittings(kit); interior(kit); people(kit)
