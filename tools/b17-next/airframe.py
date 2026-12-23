"""Her skins: fuselage with its windows cut, clear nose, wings, tail, cowls and nacelles. All with places on the two
paint sheets (A: fuselage, fin, tailplane, nacelles; B: wings)."""
import numpy as np
import bpy
from scipy.spatial import Delaunay
from shapely.geometry import Polygon, Point
from shapely.prepared import prep
import shape as S
from mesh import *

# kinds of skin, as the painter knows them
K_HULL, K_WING, K_TAILP, K_FIN, K_COWL, K_NAC, K_TURRET = 1, 2, 3, 4, 5, 6, 7


# ------------------------------------------------------------------------------------------------ places on the sheets
_gx = np.linspace(7.53, -14.36, 1500)
_gt = np.linspace(-np.pi, np.pi, 721)
_g = S.hull(_gx[:, None], _gt[None, :])
_ds = np.linalg.norm(np.diff(_g[:, :, 1:], axis=1), axis=-1)
_cum = np.concatenate([np.zeros((len(_gx), 1)), np.cumsum(_ds, 1)], 1)
_cum -= _cum[:, 360:361]
from scipy.ndimage import map_coordinates


def girth(x, th):
    """Distance round her skin from the middle of her back, + to starboard."""
    i = (7.53 - np.asarray(x)) / (7.53 + 14.36) * (len(_gx) - 1)
    j = (np.asarray(th) + np.pi) / (2 * np.pi) * 720
    return map_coordinates(_cum, [np.broadcast_to(i, np.broadcast(i, j).shape), np.broadcast_to(j, np.broadcast(i, j).shape)], order=1, mode="nearest")


print("fuselage half girth", _cum.max().round(2), _cum.min().round(2))
A_HULL = (0.25, 4.25)           # where x = 7.53, girth 0 lies on sheet A, metres from its lower left corner


def uv_hull(x, th):
    return np.stack([A_HULL[0] + 7.53 - x, A_HULL[1] - girth(x, th)], -1) / M      # port side up the sheet, nose left


# ------------------------------------------------------------------------------------------------ windows
def rounded(pts, r, n=6):
    """A closed loop of points round a polygon with its corners rounded off."""
    p = Polygon(pts).buffer(-r, join_style=2).buffer(r, quad_segs=n)
    c = np.array(p.exterior.coords)[:-1]
    # even it out
    d = np.r_[0, np.cumsum(np.linalg.norm(np.diff(np.r_[c, c[:1]], axis=0), axis=1))]
    m = max(24, int(d[-1] / 0.03))
    t = np.linspace(0, d[-1], m, endpoint=False)
    # keep the true corners' points as well
    t = np.unique(np.round(np.r_[t, d[:-1]], 5))
    t = t[np.r_[True, np.diff(t) > 0.004]]
    cc = np.r_[c, c[:1]]
    return np.stack([np.interp(t, d, cc[:, 0]), np.interp(t, d, cc[:, 1])], 1)


def bis(f, lo, hi, n=44):
    lo, hi = np.array(lo, float), np.array(hi, float)
    for _ in range(n):
        m = 0.5 * (lo + hi)
        v = f(m)
        lo = np.where(v > 0, m, lo)
        hi = np.where(v > 0, hi, m)
    return 0.5 * (lo + hi)


def on_side(side):
    """(x, z) on her side -> place and outward facing."""
    def f(q):
        x, z = q[:, 0], q[:, 1]
        th = bis(lambda t: S.hull(x, t)[:, 2] - z, np.full(len(x), 0.02), np.full(len(x), np.pi - 0.02))
        P = S.hull(x, th)
        N = S.normal(S.hull, x, th)
        N = np.where((N[:, 1:2] < 0), -N, N)
        return P * [1, side, 1], N * [1, side, 1]
    return f


def on_top(q):
    """(x, y) on her back."""
    x, y = q[:, 0], np.abs(q[:, 1])
    th = bis(lambda t: y - S.hull(x, t)[:, 1], np.zeros(len(x)), np.full(len(x), 1.3))
    P = S.hull(x, th)
    N = S.normal(S.hull, x, th)
    N = np.where(N[:, 2:3] < 0, -N, N)
    s = np.where(q[:, 1] < 0, -1.0, 1.0)[:, None]
    return P * np.c_[np.ones(len(s)), s, np.ones(len(s))], N * np.c_[np.ones(len(s)), s, np.ones(len(s))]


def on_screen(side):
    n = S.SCREEN_N
    def f(q):
        y, z = q[:, 0], q[:, 1]
        x = S.SCREEN_AT[0] - (n[1] * y + n[2] * (z - S.SCREEN_AT[2])) / n[0]
        return np.stack([x, y * side, z], 1), np.tile(n * [1, side, 1], (len(y), 1))
    return f


def on_rear(q):
    n = np.array([-0.58, 0, 0.28]); n /= np.linalg.norm(n)
    y, z = q[:, 0], q[:, 1]
    x = -13.02 - n[2] * (z - 0.98) / n[0]
    return np.stack([x, y, z], 1), np.tile(n, (len(y), 1))


def fill(loop, step=0.05):
    """Triangles over the inside of a flat loop."""
    pg = Polygon(loop)
    pp = prep(pg.buffer(-step * 0.35))
    x0, y0, x1, y1 = pg.bounds
    gx, gy = np.meshgrid(np.arange(x0, x1, step), np.arange(y0, y1, step))
    inner = [(a, b) for a, b in zip(gx.ravel(), gy.ravel()) if pp.contains(Point(a, b))]
    V = np.r_[loop, np.array(inner).reshape(-1, 2)]
    T = Delaunay(V).simplices
    c = V[T].mean(1)
    pq = prep(pg)
    T = T[[pq.contains(Point(*q)) for q in c]]
    return V, T


def offset(loop, d):
    """The loop pushed out by d (in for a minus), corner by corner."""
    a = np.roll(loop, 1, 0); b = np.roll(loop, -1, 0)
    t = b - a
    n = np.stack([t[:, 1], -t[:, 0]], 1)
    n /= np.linalg.norm(n, axis=1, keepdims=True)
    area = 0.5 * np.sum(loop[:, 0] * np.roll(loop[:, 1], -1) - np.roll(loop[:, 0], -1) * loop[:, 1])
    return loop + n * d * (1 if area > 0 else -1)


class Window:
    def __init__(s, name, loop, on, r=0.03, glass=True, bars=(), rim=0.026, cut=True, sink=0.008, part="plane", rise=0.005, direction=None):
        s.name, s.on, s.glass, s.bars, s.rim, s.cut, s.sink, s.part, s.rise = name, on, glass, bars, rim, cut, sink, part, rise
        s.loop = rounded(loop, r)
        s.dir = direction

    def cutter(s):
        V, T = fill(s.loop)
        P, N = s.on(V)
        d = N.mean(0); d /= np.linalg.norm(d)
        if s.dir is not None:
            d = np.array(s.dir, float)
        k = len(V); m = len(s.loop)
        out, inn = P + d * 0.10, P - d * 0.16
        i = np.arange(m); j = (i + 1) % m
        TT = np.concatenate([T, T[:, [0, 2, 1]] + k, np.stack([i, j, i + k], 1), np.stack([j, j + k, i + k], 1)])
        Q = np.r_[out, inn]
        return Q, outward(Q - Q.mean(0), TT)

    def build(s, kit, metal="frame"):
        if s.glass:
            V, T = fill(offset(s.loop, 0.006), 0.04)
            P, N = s.on(V)
            P = P - N * s.sink
            T = fix(P, N, T)
            kit.add(s.name + ".glass", "glass", s.part, P, N, T)
        if s.rim:
            prof = [(s.rim + 0.002, -0.003), (s.rim, s.rise * 0.8), (s.rim - 0.004, s.rise), (0.001, s.rise), (-0.003, s.rise * 0.5), (-0.003, -0.032)]
            rings = []
            for d, h in prof:
                P, N = s.on(offset(s.loop, d))
                rings.append(P + N * h)
            P = np.stack(rings)
            T = quads(len(prof), len(s.loop), True)
            mid = P.reshape(-1, 3)
            # outward test: the flat of the frame should face out
            _, N = s.on(offset(s.loop, s.rim / 2))
            q = quads(len(prof), len(s.loop), True)
            g = np.cross(mid[q[:, 1]] - mid[q[:, 0]], mid[q[:, 2]] - mid[q[:, 0]])
            flat = (q // len(s.loop)).min(1) == 2
            sign = (g[flat] * N[(q[flat] % len(s.loop))[:, 0]]).sum()
            if sign < 0:
                q = q[:, [0, 2, 1]]
            solid(kit, s.name + ".rim", metal, s.part, (mid, q), 35)
        for a, b, w in s.bars:
            a, b = np.array(a, float), np.array(b, float)
            t = (b - a) / np.linalg.norm(b - a); n = np.array([-t[1], t[0]])
            m = max(3, int(np.linalg.norm(b - a) / 0.04))
            line = a + (b - a) * np.linspace(0, 1, m)[:, None]
            prof = [(-w / 2, -0.022), (-w / 2, s.rise * 0.8), (-w / 2 + 0.003, s.rise), (w / 2 - 0.003, s.rise), (w / 2, s.rise * 0.8), (w / 2, -0.022)]
            rr = []
            for d, h in prof:
                P, N = s.on(line + n * d)
                rr.append(P + N * h)
            P = np.stack(rr)
            q = quads(len(prof), m)
            v = P.reshape(-1, 3)
            g = np.cross(v[q[:, 1]] - v[q[:, 0]], v[q[:, 2]] - v[q[:, 0]])
            _, N = s.on(line)
            flat = (q // m).min(1) == 2
            if (g[flat] * N[(q[flat] % m)[:, 0]]).sum() < 0:
                q = q[:, [0, 2, 1]]
            solid(kit, s.name + ".bar", metal, s.part, (v, q), 35)


def windows():
    W = []
    for sd, nm in ((1, "starboard"), (-1, "port")):
        o = on_side(sd)
        W += [Window("cheek." + nm, [(7.33, 0.10), (6.80, 0.07), (6.80, 0.60), (7.30, 0.58)], o, 0.05, rim=0.034, rise=0.014),
              Window("nose1." + nm, [(6.52, 0.22), (6.20, 0.21), (6.20, 0.55), (6.52, 0.55)], o, 0.05),
              Window("nose2." + nm, [(6.05, 0.21), (5.74, 0.20), (5.74, 0.55), (6.05, 0.55)], o, 0.05),
              Window("pilot1." + nm, [(5.02, 1.17), (4.37, 1.15), (4.37, 1.50), (4.81, 1.50)], o, 0.045, bars=[((4.70, 1.13), (4.70, 1.52), 0.024)]),
              Window("pilot2." + nm, [(4.29, 1.15), (3.80, 1.15), (3.88, 1.50), (4.29, 1.50)], o, 0.045),
              Window("radio." + nm, [(-0.22, 0.20), (-0.60, 0.20), (-0.60, 0.56), (-0.22, 0.56)], o, 0.06),
              Window("waist." + nm, [(-4.84, -0.16), (-5.96, -0.16), (-5.96, 0.56), (-4.84, 0.56)], o, 0.05, glass=False, rim=0.034),
              Window("screen." + nm, [(0.034, 1.275), (0.60, 1.262), (0.665, 1.30), (0.585, 1.612), (0.034, 1.648)], on_screen(sd), 0.02, rim=0.022),
              Window("brow." + nm, [(4.62, sd * 0.30), (4.22, sd * 0.30), (4.22, sd * 0.60), (4.58, sd * 0.60)], on_top, 0.04),
              Window("tailside1." + nm, [(-11.78, 0.60), (-12.24, 0.60), (-12.24, 0.885), (-11.86, 0.885)], o, 0.03),
              Window("tailside2." + nm, [(-12.32, 0.56), (-12.92, 0.54), (-12.86, 0.885), (-12.32, 0.885)], o, 0.03, bars=[((-12.60, 0.55), (-12.60, 0.885), 0.02)])]
    W += [Window("tailrear", [(-0.27, 0.52), (0.27, 0.52), (0.25, 0.87), (-0.25, 0.87)], on_rear, 0.03),
          Window("hatch", [(-0.80, -0.40), (-0.80, 0.40), (-1.68, 0.36), (-1.68, -0.36)], on_top, 0.07, rim=0.034, direction=(0, 0, 1),
                 bars=[((-0.80, 0.0), (-1.68, 0.0), 0.022), ((-1.10, -0.39), (-1.10, 0.39), 0.022), ((-1.40, -0.37), (-1.40, 0.37), 0.022)]),
          Window("astro", [(6.29 + 0.24 * np.cos(t), 0.24 * np.sin(t)) for t in np.linspace(0, 2 * np.pi, 40, endpoint=False)], on_top, 0.05, glass=False, rim=0.028, direction=(0, 0, 1)),
          Window("upper", [(3.14 + 0.50 * np.cos(t), 0.50 * np.sin(t)) for t in np.linspace(0, 2 * np.pi, 56, endpoint=False)], on_top, 0.1, glass=False, rim=0.045, rise=0.012, direction=(0, 0, 1))]
    return W


# ------------------------------------------------------------------------------------------------ cutting with Blender
def bobj(name, P, T, mats, mi=None):
    me = bpy.data.meshes.new(name)
    me.from_pydata(np.asarray(P).tolist(), [], np.asarray(T).tolist())
    ob = bpy.data.objects.new(name, me)
    bpy.context.scene.collection.objects.link(ob)
    for m in mats:
        me.materials.append(bpy.data.materials.get(m) or bpy.data.materials.new(m))
    if mi is not None:
        me.polygons.foreach_set("material_index", np.asarray(mi, np.int32))
    me.update()
    return ob


def cut(P, T, mi, mats, cutters, cutmat):
    ob = bobj("work", P, T, mats, mi)
    cp, ct = join(*cutters)
    cb = bobj("cutters", cp, ct, [cutmat])
    m = ob.modifiers.new("b", "BOOLEAN")
    m.operation, m.solver, m.object = "DIFFERENCE", "EXACT", cb
    m.material_mode = "TRANSFER"
    m.use_self = False
    dg = bpy.context.evaluated_depsgraph_get()
    ev = ob.evaluated_get(dg)
    me = ev.to_mesh()
    me.calc_loop_triangles()
    n = len(me.vertices)
    V = np.zeros(n * 3); me.vertices.foreach_get("co", V)
    F = np.zeros(len(me.loop_triangles) * 3, np.int32); me.loop_triangles.foreach_get("vertices", F)
    G = np.zeros(len(me.loop_triangles), np.int32); me.loop_triangles.foreach_get("material_index", G)
    names = [q.name if q else "" for q in ev.data.materials] if ev.data.materials else [q.name for q in ob.data.materials]
    ev.to_mesh_clear()
    for o in (ob, cb):
        d = o.data; bpy.data.objects.remove(o); bpy.data.meshes.remove(d)
    return V.reshape(-1, 3), F.reshape(-1, 3), G, names


def outward(P, T):
    v = np.einsum("ij,ij->i", P[T[:, 0]], np.cross(P[T[:, 1]], P[T[:, 2]])).sum()
    return T if v > 0 else T[:, [0, 2, 1]]


def fuselage(kit):
    xs = np.unique(np.round(np.concatenate([np.linspace(7.53, 5.72, 30), np.linspace(5.72, 5.45, 14), np.linspace(5.45, 4.70, 110), np.linspace(4.70, 4.55, 8), np.linspace(4.60, 3.6, 16), np.linspace(3.6, -10.5, 120),
                                            np.linspace(-10.4, -12.9, 32), np.linspace(-12.9, -13.45, 62), np.linspace(-13.42, -14.36, 20)]), 5))[::-1]
    # (more points round her where the windscreen meets the cabin's sides)
    q = np.linspace(-np.pi, np.pi, 4001)
    w = 1 + 2.2 * np.exp(-((np.abs(q) - 0.80) / 0.42) ** 4)
    w = np.cumsum(w); w = (w - w[0]) / (w[-1] - w[0])
    nth = 200
    th = np.interp(np.linspace(0, 1, nth, endpoint=False), w, q)
    # (more points where the deck's sides stand up)
    G = S.hull(xs[:, None], th[None, :])
    N = S.normal(S.hull, *np.broadcast_arrays(xs[:, None], th[None, :]))
    N = np.where(((G - np.stack([G[..., 0], 0 * G[..., 0], S.hull_centre(xs)[:, None] + 0 * G[..., 0]], -1)) * N).sum(-1, keepdims=True) < 0, -N, N)
    pick = np.unique(np.r_[np.arange(0, len(xs), 3), len(xs) - 1])
    I = (G - 0.03 * N)[pick]
    I[-1, :, 0] = xs[-1] + 0.03
    nu, ni = len(xs), len(pick)
    Pt = np.concatenate([G.reshape(-1, 3), I.reshape(-1, 3), [[xs[-1], 0, 0.1]], [[xs[-1] + 0.03, 0, 0.1]]])
    To = quads(nu, nth, True)
    Ti = quads(ni, nth, True)[:, [0, 2, 1]] + nu * nth
    j = np.arange(nth); k = (j + 1) % nth
    rim = np.concatenate([np.stack([j, k, nu * nth + j], 1), np.stack([k, nu * nth + k, nu * nth + j], 1)])
    o1, i1, c0 = (nu - 1) * nth, nu * nth + (ni - 1) * nth, nu * nth + ni * nth
    capo = np.stack([o1 + j, o1 + k, np.full(nth, c0)], 1)
    capi = np.stack([i1 + k, i1 + j, np.full(nth, c0 + 1)], 1)
    T = np.concatenate([To, Ti, rim, capo, capi])
    mi = np.r_[np.zeros(len(To)), np.ones(len(Ti)), np.ones(len(rim)), np.zeros(len(capo)), np.ones(len(capi))]
    # winding of every sheet: test on the outer
    f = To[:1000]
    if (np.cross(Pt[f[:, 1]] - Pt[f[:, 0]], Pt[f[:, 2]] - Pt[f[:, 0]]) * N.reshape(-1, 3)[f[:, 0]]).sum() < 0:
        T = T[:, [0, 2, 1]]
    # rims and caps wind with the sheets they join: let Blender settle it
    me = bpy.data.meshes.new("t"); me.from_pydata(Pt.tolist(), [], T.tolist())
    import bmesh
    bm = bmesh.new(); bm.from_mesh(me); bmesh.ops.recalc_face_normals(bm, faces=bm.faces); bm.to_mesh(me); bm.free()
    F = np.zeros(len(me.polygons) * 3, np.int32); me.polygons.foreach_get("vertices", F); T = F.reshape(-1, 3)
    bpy.data.meshes.remove(me)
    T = outward(Pt, T)
    W = windows()
    V, F, G, names = cut(Pt, T, mi, ["skin", "inside"], [w.cutter() for w in W if w.cut], "edge")
    kinds = np.array([names.index("skin"), names.index("inside"), names.index("edge")])
    sk = F[G == kinds[0]]
    u, inv = np.unique(sk, return_inverse=True)
    P = V[u]
    cz = S.hull_centre(P[:, 0])
    tt = np.arctan2(P[:, 1], P[:, 2] - cz)
    n = S.normal(S.hull, P[:, 0], tt)
    c = np.stack([0 * cz, P[:, 1], P[:, 2] - cz], 1)
    n = np.where((n * c).sum(1, keepdims=True) < 0, -n, n)
    n = np.where((P[:, 0] < -14.355)[:, None], np.array([[-1.0, 0, 0]]), n)
    tri = inv.reshape(-1, 3)
    # the seam along her keel: corners at +pi and -pi must not share a triangle on the sheet
    tc = tt[tri]
    wrap = (tc.max(1) - tc.min(1)) > np.pi
    PP, NN, TH = [P], [n], [tt]
    base = len(P)
    if wrap.any():
        w = tri[wrap]; t2 = tt[w]; t2 = np.where(t2 < 0, np.pi, t2)
        PP.append(P[w].reshape(-1, 3)); NN.append(n[w].reshape(-1, 3)); TH.append(t2.reshape(-1))
        tri = tri.copy(); tri[wrap] = np.arange(3 * wrap.sum()).reshape(-1, 3) + base
    P, n, tt = np.concatenate(PP), np.concatenate(NN), np.concatenate(TH)
    kit.add("fuselage", "skinA", "plane", P, n, fix(P, n, tri), uv_hull(P[:, 0], tt), np.stack([P[:, 0], girth(P[:, 0], tt)], 1), kind=K_HULL)
    for nm, mat in (("inside", "inside"), ("edge", "frame")):
        t = F[G == names.index(nm)]
        if nm == "inside":          # in the sharp corners under the windscreen the lining would come through the skin
            c = V[t].mean(1); t = t[~((c[:, 0] > 5.45) & (c[:, 0] < 5.95) & (np.abs(c[:, 1]) > 0.60) & (c[:, 2] > 0.62))]
        p, nn, q = smooth_normals(V, t, 40)
        kit.add("fuselage." + nm, mat, "plane", p, nn, q)
    for w in W:
        w.build(kit)
    return W


def clear_nose(kit):
    t = np.linspace(0, 1, 26); th = np.linspace(-np.pi, np.pi, 72, endpoint=False)
    G = S.nose(t[:, None], th[None, :])
    P = G.reshape(-1, 3)
    p, n, q = smooth_normals(P, outward(P - [7.5, 0, 0], quads(26, 72, True)))
    c = p - [7.5, 0, 0.12]
    if (n * c).sum() < 0:
        n = -n; q = q[:, [0, 2, 1]]
    kit.add("nose.glass", "glass", "plane", p, n, q)
    # the ring that holds it, and its few thin frames
    ring = S.hull(np.full(97, 7.53), np.linspace(-np.pi, np.pi, 97))
    rings = []
    for dx, dr in ((-0.05, 0.002), (-0.048, 0.007), (0.028, 0.009), (0.034, 0.004), (0.034, -0.02)):
        k = S.hull(np.full(97, 7.53 + min(dx, 0)), np.linspace(-np.pi, np.pi, 97))
        c = np.array([0, 0, 0.107]); r = k[:, 1:] - c[1:]; L = np.linalg.norm(r, axis=1, keepdims=True)
        lead = 0.0 if dx <= 0 else -0.012 * (dx / 0.034)
        rings.append(np.c_[np.full(97, 7.53 + dx), c[1:] + r * (1 + (dr + lead) / L)])
    P = np.stack(rings); q = quads(len(rings), 97)
    v = P.reshape(-1, 3); g = np.cross(v[q[:, 1]] - v[q[:, 0]], v[q[:, 2]] - v[q[:, 0]])
    if (g * (v[q[:, 0]] - [7.5, 0, 0.107])).sum() < 0:
        q = q[:, [0, 2, 1]]
    solid(kit, "nose.ring", "frame", "plane", (v, q), 40)
    # the bomb aimer's flat pane low in the nose: a frame drawn on the cone
    def strip(path_t, path_th, w=0.02, nm="nose.frame"):
        C = S.nose(path_t, path_th); C2 = np.gradient(C, axis=0); C2 /= np.linalg.norm(C2, axis=1, keepdims=True)
        n = S.normal(S.nose, np.clip(path_t, 0.001, 0.995), path_th)
        n = np.where((n * (C - [7.45, 0, 0.12])).sum(1, keepdims=True) < 0, -n, n)
        b = np.cross(n, C2)
        prof = [(-w / 2, -0.012), (-w / 2, 0.004), (w / 2, 0.004), (w / 2, -0.012)]
        v = np.stack([C + b * d + n * h for d, h in prof]).reshape(-1, 3)
        q = quads(4, len(path_t))
        g = np.cross(v[q[:, 1]] - v[q[:, 0]], v[q[:, 2]] - v[q[:, 0]])
        if (g * n[(q % len(path_t))[:, 0]]).sum() < 0:
            q = q[:, [0, 2, 1]]
        solid(kit, nm, "frame", "plane", (v, q), 40)
    a0 = np.radians(180 - 34); a1 = np.radians(180 + 34)
    tt = np.linspace(0.02, 0.52, 24)
    strip(tt, np.full(24, a0)); strip(tt, np.full(24, a1))
    strip(np.full(24, 0.52), np.linspace(a0, a1, 24))
    # (sockets for the two nose guns the crews never lacked: plain ringed ports)
    for th in (np.radians(62), np.radians(-62), np.radians(0)):
        c = S.nose(np.array([0.42]), np.array([th]))[0]
        n = S.normal(S.nose, np.array([0.42]), np.array([th]))[0]
        n = n if n @ (c - [7.45, 0, 0.12]) > 0 else -n
        P, T = lathe([(-0.006, 0.055), (0.006, 0.055), (0.008, 0.050), (0.008, 0.034), (-0.004, 0.032)], c, n, 20)
        solid(kit, "nose.port", "frame", "plane", (P, T), 40)


# ------------------------------------------------------------------------------------------------ wings
B_AT = {(1, 1): (0.2, 6.1, 0), (-1, 1): (16.2, 7.45 + 1.0, 180), (1, -1): (16.2, 13.9 + 0.3, 0), (-1, -1): (0.2, 15.5 + 1.0, 180)}


def _arc(y, c, top):
    """Distance over the skin from the leading edge back to c."""
    cs = np.linspace(0, 1, 160) ** 2
    G = S.wing(np.array([3.0, 9.0, 14.0])[:, None], cs[None, :], top)
    L = np.concatenate([np.zeros((3, 1)), np.cumsum(np.linalg.norm(np.diff(G, axis=1), axis=-1), 1)], 1)
    ch = (S.wing_plan(np.array([3.0, 9.0, 14.0]))[0] - S.wing_plan(np.array([3.0, 9.0, 14.0]))[1])[:, None]
    f = (L / ch).mean(0)
    le, te, _, _ = S.wing_plan(y)
    return np.interp(c, cs, f) * (le - te + 0.62 * np.exp(-(np.maximum(y - 1.08, 0) / 0.36) ** 1.25))


# the four wing skins lie on sheet B in two nested pairs. Each entry: corner of the pair's rectangle, height, flipped?
# (each pair nests root against tip: her starboard upper skin with her port under skin turned about, and so on)
WING_AT = {(1, 1): (0.1, 0.15, False), (-1, -1): (0.1, 0.15, True), (1, -1): (0.1, 8.75, False), (-1, 1): (0.1, 8.75, True)}
PAIR_H = 8.35


def uv_wing(y, c, side, top):
    d = _arc(y, c, top)
    x0, y0, flip = WING_AT[(side, top)]
    le = S.wing_plan(np.minimum(y, 13.0))[0]
    # upper seen from above, nose up the sheet: u runs with +y; under seen from below: u runs with -y
    s = side * top
    u = (y - 0.48) * s + (0 if s > 0 else 15.35)
    v = PAIR_H - 0.05 - d
    if flip:
        u, v = 15.35 - u, PAIR_H - v
    return np.stack([x0 + u, y0 + v], -1) / M


def wings(kit):
    ys = np.unique(np.round(np.concatenate([np.linspace(0.50, 1.0, 8), np.linspace(1.0, 1.62, 22), np.linspace(1.62, 8.44, 40), [8.52], np.linspace(8.52, 14.72, 36), np.linspace(14.72, S.SEMI, 26) ** 1.0,
                                            S.SEMI - np.array([0.03, 0.015, 0.006, 0.002])]), 5))
    f = np.linspace(0, 1, 34)
    a = np.concatenate([0.80 * (1 - np.cos(f * np.pi * 0.62)) / (1 - np.cos(np.pi * 0.62)), 0.80 + 0.20 * np.linspace(0, 1, 9)[1:]])   # hinge at column 33
    hinge = np.interp(ys, [8.44, 8.52], [S.HINGE_FLAP, S.HINGE_AIL])
    C = np.where(np.arange(len(a))[None, :] <= 33, a[None, :] / 0.80 * hinge[:, None], 1 - (1 - a[None, :]) / 0.20 * (1 - hinge[:, None]))
    Y = np.broadcast_to(ys[:, None], C.shape)
    for side in (1, -1):
        top = S.wing(Y, C, 1); bot = S.wing(Y, C, -1)
        nc = C.shape[1]; ny = len(ys)
        ring = np.concatenate([top, bot[:, ::-1]], 1)         # leading edge, over the top, round the trailing edge, back under
        n2 = 2 * nc
        P = ring.reshape(-1, 3)
        T = quads(ny, n2, True)
        c0 = len(P)
        P = np.r_[P, [ring[0].mean(0)]]
        j = np.arange(n2); k = (j + 1) % n2
        T = np.concatenate([T, np.stack([np.full(n2, c0), j, k], 1)])
        T = outward(P - ring.mean((0, 1)), T)
        g = np.cross(P[T[:, 1]] - P[T[:, 0]], P[T[:, 2]] - P[T[:, 0]])
        T = T[np.linalg.norm(g, axis=1) > 1e-12]
        # intakes in the leading edge between the engines, and the landing light outboard of them
        cutters = []
        for y0, y1 in ((4.02, 4.50), (4.60, 5.12)):
            le0, le1 = S.wing_plan(np.array([y0]))[0][0], S.wing_plan(np.array([y1]))[0][0]
            zc = S.wing(np.array([(y0 + y1) / 2]), np.array([0.0]), 1)[0, 2] - 0.02
            lp = rounded([(y0, zc - 0.085), (y1, zc - 0.075), (y1, zc + 0.095), (y0, zc + 0.085)], 0.06)
            V2, T2 = fill(lp, 0.06)
            m, kk = len(lp), len(V2)
            fr = np.c_[le0 + (V2[:, 0] - y0) * (le1 - le0) / (y1 - y0) + 0.2, V2]
            bk = fr - [0.62, 0, 0]
            i = np.arange(m); jj = (i + 1) % m
            TT = np.concatenate([T2, T2[:, [0, 2, 1]] + kk, np.stack([i, jj, i + kk], 1), np.stack([jj, jj + kk, i + kk], 1)])
            Q = np.r_[fr, bk]
            cutters.append((Q, outward(Q - Q.mean(0), TT)))
        V, F, G, names = cut(P, T, np.zeros(len(T)), ["skin"], cutters, "duct")
        t = F[G == names.index("skin")]
        u, inv = np.unique(t, return_inverse=True); p = V[u]; tri = inv.reshape(-1, 3)
        y = np.clip(p[:, 1], 0, S.SEMI - 1e-5)
        e0 = S.wing(y, 0 * y, 1)[:, 0]; e1 = S.wing(y, 0 * y + 1, 1)[:, 0]
        c = np.clip((e0 - p[:, 0]) / np.maximum(e0 - e1, 1e-6), 0, 1)
        mid = 0.5 * (S.wing(y, c, 1)[:, 2] + S.wing(y, c, -1)[:, 2])
        cen = p[tri].mean(1)
        yy = np.clip(cen[:, 1], 0, S.SEMI - 1e-4)
        q0 = S.wing(yy, 0 * yy, 1)[:, 0]; q1 = S.wing(yy, 0 * yy + 1, 1)[:, 0]
        cc = np.clip((q0 - cen[:, 0]) / np.maximum(q0 - q1, 1e-6), 0, 1)
        up = cen[:, 2] > 0.5 * (S.wing(yy, cc, 1)[:, 2] + S.wing(yy, cc, -1)[:, 2])
        up |= cc > 0.9992                                        # the blunt edge at the very back goes with the upper skin
        inside = cen[:, 1] < 0.501
        for top, sel in ((1, up & ~inside), (-1, ~up & ~inside)):
            tr = tri[sel]; uu, iv = np.unique(tr, return_inverse=True); pp = p[uu]; q = iv.reshape(-1, 3)
            yv, cv = y[uu], c[uu]
            n = S.normal(lambda a, b: S.wing(a, b, top), np.clip(yv, 0, S.SEMI - 3e-3), np.clip(cv, 4e-4, 0.999))
            n = np.where((n[:, 2] * top < 0)[:, None], -n, n)
            # at the very nose and the tip rim the two skins share a facing
            n = np.where((cv < 3e-4)[:, None], np.array([[0.99, 0.14, 0.0]]) / np.linalg.norm([0.99, 0.14, 0]), n)
            rim = yv > S.SEMI - 2.5e-3
            n = np.where(rim[:, None], np.array([[0, 1.0, 0.08]]), n)
            sg = np.array([1, side, 1.0])
            ws = "wing.port" if side < 0 else "wing.starboard"
            cy, cc2 = yv[q].mean(1), cv[q].mean(1)
            hg = np.interp(cy, [8.44, 8.52], [S.HINGE_FLAP, S.HINGE_AIL])
            ail = (cy > S.AIL[0]) & (cy < S.AIL[1]) & (cc2 > hg)
            for nm, pick in ((ws, ~ail), ("aileron.port" if side < 0 else "aileron.starboard", ail)):
                if not pick.any():
                    continue
                qq = q[pick]; u3, i3 = np.unique(qq, return_inverse=True)
                P3 = pp[u3] * sg; N3 = n[u3] * sg
                kit.add("wing", "skinB", nm, P3, N3, fix(P3, N3, i3.reshape(-1, 3)), uv_wing(yv[u3], cv[u3], side, top),
                        np.stack([yv[u3], cv[u3]], 1), kind=K_WING)
        d = F[G == names.index("duct")]
        pd, nd, td = smooth_normals(V * [1, side, 1], d if side > 0 else d[:, [0, 2, 1]], 40)
        kit.add("wing.duct", "duct", "wing.port" if side < 0 else "wing.starboard", pd, nd, td)


# ------------------------------------------------------------------------------------------------ tail
A_FIN = {1: (0.2, 8.6), -1: (11.35, 8.6)}
A_TP = {(1, 1): (0.1, 14.2), (-1, 1): (7.0, 14.2), (1, -1): (13.9, 14.2), (-1, -1): (8.6, 9.95)}      # the fourth lies in the dip between the two fins


def tail(kit):
    # tailplane: four skins, nested in two pairs
    ys = np.unique(np.round(np.concatenate([np.linspace(0.30, 0.62, 7), np.linspace(0.62, 4.9, 26), np.linspace(4.9, S.TAIL_SEMI, 26), S.TAIL_SEMI - np.array([0.015, 0.006, 0.002])]), 5))
    f = np.linspace(0, 1, 24)
    a = np.concatenate([S.HINGE_ELEV * (1 - np.cos(f * np.pi * 0.6)) / (1 - np.cos(np.pi * 0.6)), S.HINGE_ELEV + (1 - S.HINGE_ELEV) * np.linspace(0, 1, 13)[1:]])
    Y, C = np.broadcast_arrays(ys[:, None], a[None, :])
    for side in (1, -1):
        for top in (1, -1):
            G = S.tailplane(Y, C, top)
            n = S.normal(lambda p, q: S.tailplane(p, q, top), np.clip(Y, 0, S.TAIL_SEMI - 3e-3), np.clip(C, 5e-4, 0.999))
            n = np.where((n[..., 2] * top < 0)[..., None], -n, n)
            n = np.where((C < 3e-4)[..., None], np.array([0.98, 0.2, 0.0]), n)
            n = np.where((Y > S.TAIL_SEMI - 2.5e-3)[..., None], np.array([0, 1.0, 0.06 * top]), n)
            L = np.concatenate([np.zeros((len(ys), 1)), np.cumsum(np.linalg.norm(np.diff(G, axis=1), axis=-1), 1)], 1)
            s = side * top
            u = Y * s + (0 if s > 0 else 6.6)
            v = 3.75 - L
            x0, y0 = A_TP[(side, top)]
            uv = np.stack([x0 + u, y0 + v], -1) / M
            loc = np.stack([Y, C], -1)
            sg = np.array([1, side, 1.0])
            P, N = (G * sg), (n * sg)
            T = quads(*C.shape)
            pf, nf = P.reshape(-1, 3), N.reshape(-1, 3)
            T = fix(pf, nf, T)
            cy, cc = Y.reshape(-1)[T].mean(1), C.reshape(-1)[T].mean(1)
            el = (cy > S.ELEV[0]) & (cy < S.ELEV[1]) & (cc > S.HINGE_ELEV)
            for nm, pick in (("tail", ~el), ("elevator.port" if side < 0 else "elevator.starboard", el)):
                q = T[pick]; u3, i3 = np.unique(q, return_inverse=True)
                kit.add("tailplane", "skinA", nm, pf[u3], nf[u3], i3.reshape(-1, 3), uv.reshape(-1, 2)[u3], loc.reshape(-1, 2)[u3], kind=K_TAILP)
        e1, e2 = S.tailplane(ys, 0 * ys + 1, 1) * [1, side, 1], S.tailplane(ys, 0 * ys + 1, -1) * [1, side, 1]
        edge_strip(kit, e1, e2, (-1, 0, 0), "elevator.port" if side < 0 else "elevator.starboard")
    # fin and rudder
    zs = np.unique(np.round(np.concatenate([np.linspace(0.52, 0.92, 7), np.linspace(0.96, 1.6, 30), np.linspace(1.6, 2.5, 22), np.linspace(2.5, 4.0, 22), np.linspace(4.0, S.FIN_TOP, 30)[:-1], S.FIN_TOP - np.array([0.012, 0.005, 0.0015])]), 5))
    nf_, nr = 60, 12
    for side in (1, -1):
        le, te, _ = S.fin_plan(zs)
        hx = np.maximum(S.rudder_hinge(zs), te + 0.02)
        ch = (le - hx) / (le - te)
        a = (1 - np.cos(np.linspace(0, 1, nf_) * np.pi * 0.62)) / (1 - np.cos(np.pi * 0.62))
        C = np.concatenate([a[None, :] ** 1.25 * ch[:, None], ch[:, None] + (1 - ch[:, None]) * np.linspace(0, 1, nr + 1)[None, 1:]], 1)
        Z = np.broadcast_to(zs[:, None], C.shape)
        G = S.fin(Z, C, side)
        zc = np.clip(Z, 0.5, S.FIN_TOP - 3e-3); cc = np.clip(C, 4e-4, 0.9995)
        n = S.normal(lambda p, q: S.fin(p, q, side), zc, cc)
        n = np.where((n[..., 1] * side < 0)[..., None], -n, n)
        n = np.where((C < 1e-5)[..., None], np.array([0.6, 0, 0.8]), n)
        n = np.where((Z > S.FIN_TOP - 2e-3)[..., None], np.array([0, 0.05 * side, 1.0]), n)
        x0, y0 = A_FIN[side]
        u = (-1.95 - G[..., 0]) if side < 0 else (G[..., 0] + 12.85)
        uv = np.stack([x0 + u, y0 + (G[..., 2] - 0.5)], -1) / M
        T = quads(*C.shape)
        pf, nn = G.reshape(-1, 3), n.reshape(-1, 3)
        T = fix(pf, nn, T)
        jj = (T % C.shape[1]).mean(1)
        zz = Z.reshape(-1)[T].mean(1)
        rud = (jj > nf_ - 1) & (zz > 0.97)
        for nm, pick in (("tail", ~rud), ("rudder", rud)):
            q = T[pick]; u3, i3 = np.unique(q, return_inverse=True)
            kit.add("fin", "skinA", nm, pf[u3], nn[u3], i3.reshape(-1, 3), uv.reshape(-1, 2)[u3], np.stack([pf[u3, 0], pf[u3, 2]], 1), kind=K_FIN)


    edge_strip(kit, S.fin(zs, 0 * zs + 1, 1), S.fin(zs, 0 * zs + 1, -1), (-1, 0, 0), "rudder")


def edge_strip(kit, a, b, out, part):
    n = len(a)
    P = np.r_[a, b]; i = np.arange(n - 1)
    T = np.r_[np.stack([i, i + 1, i + n], 1), np.stack([i + 1, i + 1 + n, i + n], 1)]
    N = np.tile(np.array(out, float), (2 * n, 1))
    kit.add("edge", "olive", part, P, N, fix(P, N, T))


# ------------------------------------------------------------------------------------------------ cowls and nacelles
A_NAC = (0.25, 18.1)


def engines_skin(kit):
    order = [(-1, False), (-1, True), (1, True), (1, False)]
    for i, (side, inner) in enumerate(order):
        e = S.ENG[inner]
        ws = "wing.port" if side < 0 else "wing.starboard"
        sg = np.array([1, side, 1.0])
        flip = side < 0
        # cowl: outer skin with its rolled lip
        th = np.linspace(-np.pi, np.pi, 97)
        t = np.concatenate([[0.0, 0.004, 0.012, 0.028, 0.055, 0.09, 0.14, 0.2, 0.28, 0.42], np.linspace(0.42, 1.10, 8)[1:]])
        G = S.cowl(e, t[:, None], th[None, :])
        n = S.normal(lambda a, b: S.cowl(e, a, b), np.clip(t, 2e-4, None)[:, None], th[None, :])
        out = G - np.array([0, e.y, e.z]); out[..., 0] = 0
        n = np.where((n * out).sum(-1, keepdims=True) < 0, -n, n)
        # roll the lip: facings swing from forward to outward
        k = np.clip(1 - t / 0.05, 0, 1)[:, None, None]
        n = n * (1 - k) + k * np.array([1.0, 0, 0]); n /= np.linalg.norm(n, axis=-1, keepdims=True)
        x0 = A_NAC[0] + i * (1.25 + 4.15)
        # port engines are the mirror of starboard ones: run the angle the other way so lettering would read true
        U = np.broadcast_to(t[:, None], G.shape[:2]); Vv = np.broadcast_to(th[None, :] * S.COWL_R, G.shape[:2])
        vv = (-Vv if not flip else Vv)
        uv = np.stack([x0 + U, A_NAC[1] + 2.3 + vv], -1) / M
        grid_piece(kit, "cowl", "skinA", ws, G * sg, n * sg, uv, np.stack([U, np.broadcast_to(th[None, :], U.shape)], -1), kind=K_COWL)
        # inside of the lip, down to the engine
        prof = [(e.lip, 0.610), (e.lip + 0.010, 0.600), (e.lip + 0.008, 0.588), (e.lip - 0.03, 0.572), (e.lip - 0.12, 0.575), (e.lip - 0.30, 0.64), (e.lip - 0.9, 0.67)]
        P, T = lathe([(-(q[0]), q[1]) for q in prof], (0, e.y, e.z), (-1, 0, 0), 96)
        T = T[:, [0, 2, 1]]
        solid(kit, "cowl.lip", "cowl_in", ws, (P * sg, T if side > 0 else T[:, [0, 2, 1]]), 50)
        # cowl flaps: a ring of separate plates standing a little open
        nfl = 20
        for f in range(nfl):
            a0 = -np.pi + (f + 0.06) * 2 * np.pi / nfl; a1 = -np.pi + (f + 0.94) * 2 * np.pi / nfl
            am = (a0 + a1) / 2
            if abs(am) > np.radians(150):
                lift = 0.004
            else:
                lift = 0.048 + 0.006 * np.sin(f * 2.4 + i)
            tt = np.linspace(0, 0.27, 4); aa = np.linspace(a0, a1, 7)
            r = S.COWL_R - 0.012 + 0.004 + lift * (tt / 0.27)
            def sheet(dr):
                return np.stack([np.broadcast_to((e.flap - 0.004 - tt)[:, None], (4, 7)), e.y + (r + dr)[:, None] * np.sin(aa), e.z + (r + dr)[:, None] * np.cos(aa)], -1)
            Go = sheet(0.0)
            nn = np.stack([np.full((4, 7), lift / 0.27), np.broadcast_to(np.sin(aa), (4, 7)), np.broadcast_to(np.cos(aa), (4, 7))], -1)
            nn /= np.linalg.norm(nn, axis=-1, keepdims=True)
            U = np.broadcast_to((1.10 + tt)[:, None], (4, 7)); A2 = np.broadcast_to(aa[None, :], (4, 7))
            vv = (-A2 if not flip else A2) * S.COWL_R
            uv = np.stack([x0 + U + 0.02, A_NAC[1] + 2.3 + vv], -1) / M
            grid_piece(kit, "cowl.flap", "skinA", ws, Go * sg, nn * sg, uv, np.stack([U, A2], -1), kind=K_COWL)
            Gi = sheet(-0.006)
            grid_piece(kit, "cowl.flap.in", "duct", ws, Gi * sg, -nn * sg)
            # its edges
            loop = np.concatenate([Go[:, 0], Go[-1, 1:], Go[::-1, -1][1:], Go[0, ::-1][1:]]); lin = np.concatenate([Gi[:, 0], Gi[-1, 1:], Gi[::-1, -1][1:], Gi[0, ::-1][1:]])
            v = np.r_[loop, lin] * sg; m = len(loop)
            ii = np.arange(m - 1)
            T = np.concatenate([np.stack([ii, ii + 1, ii + m], 1), np.stack([ii + 1, ii + 1 + m, ii + m], 1)])
            cen = Go.mean((0, 1)) * sg
            g = np.cross(v[T[:, 1]] - v[T[:, 0]], v[T[:, 2]] - v[T[:, 0]])
            bad = (g * (v[T[:, 0]] - cen)).sum(1) < 0; T[bad] = T[bad][:, [0, 2, 1]]
            solid(kit, "cowl.flap.edge", "frame", ws, (v, T), 30)
        # nacelle
        u = np.linspace(0, 0.995, 46); th = np.linspace(-np.pi, np.pi, 97)
        G = S.nacelle(e, u[:, None], th[None, :])
        n = S.normal(lambda a, b: S.nacelle(e, a, b), np.clip(u, 1e-3, 0.99)[:, None], th[None, :])
        out = np.stack([0 * G[..., 0], np.broadcast_to(np.sin(th), G.shape[:2]), np.broadcast_to(np.cos(th), G.shape[:2])], -1)
        n = np.where((n * out).sum(-1, keepdims=True) < 0, -n, n)
        s_ = np.concatenate([np.zeros((len(u), 1)), np.cumsum(np.linalg.norm(np.diff(G, axis=1), axis=-1), 1)], 1)
        s_ = s_ - s_[:, 48:49]
        X = (e.back + 0.24) - G[..., 0]
        vv = (-s_ if not flip else s_)
        uv = np.stack([x0 + 1.5 + X * (3.75 / X.max()), A_NAC[1] + 2.3 + vv], -1) / M
        grid_piece(kit, "nacelle", "skinA", ws, G * sg, n * sg, uv, np.stack([G[..., 0], np.broadcast_to(th[None, :], G.shape[:2])], -1), kind=K_NAC)
        # firewall behind the engine, seen through the flaps
        P, T = lathe([(0, 0.01), (0, 0.66), (0.35, 0.60)], (e.flap - 0.05, e.y, e.z), (-1, 0, 0), 48)
        solid(kit, "firewall", "duct", ws, (P * sg, T[:, [0, 2, 1]] if side > 0 else T), 30)
