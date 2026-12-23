"""Her crew: each man is one smooth body grown round his bones, so that nothing of him floats free, coloured by what he
wears there: sheepskin jacket, leather helmet, goggles, oxygen mask, yellow life vest, gloves, flying boots."""
import numpy as np
from skimage.measure import marching_cubes
from mesh import smooth_normals

COL = {"jacket": (0.044, 0.033, 0.024), "fleece": (0.20, 0.155, 0.10), "trousers": (0.075, 0.072, 0.045), "boots": (0.035, 0.022, 0.015), "gloves": (0.038, 0.026, 0.018),
       "helmet": (0.034, 0.025, 0.018), "face": (0.52, 0.29, 0.19), "mask": (0.075, 0.085, 0.070), "vest": (0.62, 0.38, 0.03), "strap": (0.33, 0.30, 0.22), "lens": (0.015, 0.018, 0.02), "rimm": (0.12, 0.10, 0.07)}
NAMES = list(COL)


def man(pelvis, chest, head, look, hands, elbows, knees, feet, vest=True, mask=True, goggles_up=False, h=0.0125):
    """All places in her own metres. look: the way he faces."""
    V = lambda q: np.asarray(q, float)
    pelvis, chest, head = V(pelvis), V(chest), V(head)
    f = V(look) / np.linalg.norm(look)
    up = head - chest; up /= np.linalg.norm(up)
    rt = np.cross(f, up); rt /= np.linalg.norm(rt)              # his right, near enough (left-handed axes: sign only swaps names)
    hu = np.cross(rt, f)
    hu = hu if hu @ up > 0 else -hu
    # shoulders square to the hands
    hh = [V(hands[0]), V(hands[1])]
    sh = [chest + rt * 0.185 + up * 0.10, chest - rt * 0.185 + up * 0.10]
    if np.linalg.norm(hh[0] - sh[0]) + np.linalg.norm(hh[1] - sh[1]) > np.linalg.norm(hh[0] - sh[1]) + np.linalg.norm(hh[1] - sh[0]):
        hh = hh[::-1]; elbows = elbows[::-1]; knees = knees[::-1]; feet = feet[::-1]
    prim = []
    cap = lambda a, b, r0, r1, c, k=0.03: prim.append(("cap", V(a), V(b), r0, r1, c, k))
    ell = lambda c, r, ax, col, k=0.012: prim.append(("ell", V(c), V(r), np.array(ax), col, k))
    cap(pelvis, chest - up * 0.02, 0.150, 0.165, "jacket", 0.05)
    cap(sh[0], sh[1], 0.088, 0.088, "jacket", 0.05)
    neck = head - up * 0.135
    cap(chest + up * 0.12, neck, 0.075, 0.066, "jacket", 0.03)
    for i in range(2):
        cap(sh[i], elbows[i], 0.073, 0.060, "jacket", 0.03)
        e = V(elbows[i]); w = e + (hh[i] - e) * 0.86
        cap(e, w, 0.060, 0.047, "jacket", 0.02)
        cap(w - (hh[i] - e) * 0.05, w + (hh[i] - e) * 0.02, 0.055, 0.055, "gloves", 0.010)
        cap(w, hh[i], 0.040, 0.044, "gloves", 0.012)
        hip = pelvis + rt * (0.09 if i == 0 else -0.09) - up * 0.02
        cap(hip, knees[i], 0.092, 0.072, "trousers", 0.04)
        k = V(knees[i]); ft = V(feet[i])
        cap(k, k + (ft - k) * 0.55, 0.070, 0.062, "trousers", 0.02)
        cap(k + (ft - k) * 0.5, ft, 0.070, 0.060, "boots", 0.012)
        fw = np.array([f[0], f[1], 0]); fw = fw / max(np.linalg.norm(fw), 1e-6)
        cap(ft, ft + fw * 0.15 - [0, 0, 0.02], 0.055, 0.045, "boots", 0.03)
    # collar of sheepskin
    for a in np.linspace(0, 2 * np.pi, 9)[:-1]:
        c = neck - up * 0.035 + (np.cos(a) * f + np.sin(a) * rt) * 0.085
        ell(c, (0.05, 0.05, 0.036), (f, rt, up), "fleece", 0.02)
    # head: skull in its helmet, face, goggles, mask and hose
    A = (f, rt, hu)
    ell(head, (0.106, 0.086, 0.122), A, "face", 0.01)
    ell(head - f * 0.013 + hu * 0.012, (0.112, 0.097, 0.128), A, "helmet", 0.006)
    ell(head + f * 0.045 - hu * 0.02, (0.070, 0.066, 0.075), A, "face", 0.006)
    for s in (1, -1):
        ell(head + rt * s * 0.096 - f * 0.002 - hu * 0.012, (0.036, 0.018, 0.040), A, "helmet", 0.008)
        g = head + f * (0.099 if not goggles_up else 0.082) + rt * s * 0.034 + hu * (0.018 if not goggles_up else 0.082)
        ell(g, (0.022, 0.034, 0.028), A, "rimm", 0.006)
        ell(g + f * 0.010, (0.018, 0.027, 0.021), A, "lens", 0.002)
    ell(head + f * 0.112 - hu * 0.022, (0.018, 0.013, 0.026), A, "face", 0.012)          # nose, brow, chin
    ell(head + f * 0.092 + hu * 0.022, (0.018, 0.050, 0.012), A, "face", 0.012)
    ell(head + f * 0.082 - hu * 0.082, (0.026, 0.030, 0.022), A, "face", 0.016)
    if goggles_up:
        for s in (1, -1):
            ell(head + f * 0.0995 + rt * s * 0.031 - hu * 0.004, (0.008, 0.014, 0.007), A, "lens", 0.002)
    if mask:
        ell(head + f * 0.108 - hu * 0.050, (0.040, 0.040, 0.044), A, "mask", 0.012)
        p0 = head + f * 0.13 - hu * 0.085; p1 = chest + f * 0.19 + up * 0.08; p2 = chest + f * 0.18 - up * 0.10 + rt * 0.05
        cap(p0, p1, 0.017, 0.017, "mask", 0.006); cap(p1, p2, 0.017, 0.017, "mask", 0.006)
    if vest:
        for s in (1, -1):
            cap(chest + f * 0.115 + rt * s * 0.085 + up * 0.10, chest + f * 0.125 + rt * s * 0.075 - up * 0.17, 0.058, 0.066, "vest", 0.010)
        cap(chest - f * 0.10 + up * 0.12 + rt * 0.06, chest - f * 0.10 + up * 0.12 - rt * 0.06, 0.055, 0.055, "vest", 0.01)
    for s in (1, -1):
        cap(chest + f * 0.10 + rt * s * 0.155 + up * 0.15, pelvis + f * 0.13 + rt * s * 0.12, 0.020, 0.020, "strap", 0.004)
    pts = np.concatenate([[p[1], p[2]] if p[0] == "cap" else [p[1], p[1]] for p in prim])
    lo, hi = pts.min(0) - 0.2, pts.max(0) + 0.2
    ax = [np.arange(lo[i], hi[i], h, dtype=np.float32) for i in range(3)]
    X = np.stack(np.meshgrid(*ax, indexing="ij"), -1)
    D = np.full(X.shape[:3], 9.0, np.float32)

    def dist(p, X):
        if p[0] == "cap":
            _, a, b, r0, r1, _, _ = p
            ba = (b - a).astype(np.float32)
            t = np.clip(((X - a.astype(np.float32)) @ ba) / max(ba @ ba, 1e-9), 0, 1)
            return np.linalg.norm(X - a.astype(np.float32) - t[..., None] * ba, axis=-1) - (r0 + (r1 - r0) * t)
        _, c, r, ax, _, _ = p
        q = ((X - c.astype(np.float32)) @ ax.T.astype(np.float32)) / r.astype(np.float32)
        L = np.linalg.norm(q, axis=-1)
        return (L - 1) * r.min()

    for p in prim:
        ext = max(p[3], p[4]) if p[0] == "cap" else p[2].max()
        a = np.minimum(p[1], p[2] if p[0] == "cap" else p[1]) - ext - 0.09; b = np.maximum(p[1], p[2] if p[0] == "cap" else p[1]) + ext + 0.09
        i0 = np.maximum(((a - lo) / h).astype(int), 0); i1 = np.minimum(((b - lo) / h).astype(int) + 2, X.shape[:3])
        sl = tuple(slice(i0[i], i1[i]) for i in range(3))
        d = dist(p, X[sl]); k = p[6] if p[0] == "cap" else p[5]
        o = D[sl]
        m = np.maximum(k - np.abs(o - d), 0) / k
        D[sl] = np.minimum(o, d) - m * m * k * 0.25
    v, t, _, _ = marching_cubes(D, 0.0)
    v = v * h + lo
    best = np.full(len(v), 9.0); lab = np.zeros(len(v), int)
    for p in prim:
        d = dist(p, v.astype(np.float32)); c = NAMES.index(p[5] if p[0] == "cap" else p[4])
        w = d < best - 1e-4
        best[w] = d[w]; lab[w] = c
    P, N, T = smooth_normals(v, t)
    from scipy.spatial import cKDTree
    lab = lab[cKDTree(v).query(P)[1]]
    c = (P[T].mean(1) - (pelvis + chest) / 2)
    g = np.einsum("ij,ij->i", P[T[:, 0]] - chest, np.cross(P[T[:, 1]] - chest, P[T[:, 2]] - chest)).sum()
    if g < 0:
        T = T[:, [0, 2, 1]]; N = -N
    col = np.array([COL[n] for n in NAMES])[lab]
    # a little life in the leather
    r = np.random.default_rng(int(abs(pelvis.sum()) * 1000))
    col = col * (1 + 0.12 * np.sin(P @ r.normal(size=(3, 3)) * 60).prod(1))[:, None]
    return P, N, T, col


def add(kit, name, part, **k):
    P, N, T, c = man(**k)
    kit.add(name, "crew", part, P, N, T, col=c)
