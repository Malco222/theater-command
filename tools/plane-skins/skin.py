"""Paints an aircraft file's own skin onto sheets and packs her for the close view: the new B-17's way (tools/b17-next), for
the forty other aircraft. Her shape is the file's near shape as it is, Content/Models/<Kind>.json; no file is changed.

    python skin.py KIND [--side 2048] [--game unreal/TheaterCommand] [--out FOLDER] [--kept 0.62] [--keep FOLDER]

Writes <out>/<Kind>.hull (TCHULL02, read by Battle/AirHullPack.h) and <Kind>_A_Colour.png, _A_Normal.png, _A_Finish.png;
<out> is Content/Models/Hull unless given. --keep leaves a .npz of the close mesh at every level, to draw test pictures from.
Needs numpy, scipy, pillow, xatlas, meshoptimizer, and what tools/b17-next/game.py and paint.py import (numba, shapely).
Checked by unreal/TheaterCommand/Tools/air_show/air_skins_test.cpp (run.sh runs it); the game's side is Battle/AirHullKinds.h.

What is done, in order:
  1. every triangle of the near shape is given a role by its paint's name: skin (painted on the sheet), line and rivet
     (the file's own panel lines and rivets, which are thin shapes laid over the skin: they are painted INTO the sheet and
     left out of the pack), glass, plain (fittings and crew, each of one colour) and left (airscrew blades and their blur,
     which the game turns itself, and the faces a break shows). Which triangles are panes, which of her men are laid
     inside out and which walls are lined behind the glass is asked of the game's own law (Battle/AirGlass.cpp, through
     Tools/air_show/air_glass_test --taken, built here with g++), so that the pack is drawn as it is;
  2. the skin is laid flat (xatlas) on one square sheet, below a row of squares kept for the plain colours;
  3. each texel knows where on her it lies, which way it faces, its paint and the file's baked shade; from the lines and
     rivets near it, the panel it lies in, and where her engine's exhaust, her guns' smoke and her oil run back in the
     airflow come its colour, its height (the normal sheet) and its finish;
  4. the Finish sheet's red says what dirt did to the light at each texel, in doublings (128 none, 32 a doubling), as
     tools/b17-next/paint.py writes it, so the game can fly each of a squadron a little cleaner or dirtier;
  5. the pack: three levels of the close mesh, corners carrying place, facing, the sheet's right, sheet place and colour.
     The game draws nothing else of her close up, so her men, her cockpit, her guns and her wheels are all in it; the
     walls behind her glass are drawn again facing inward (only those that turn their back to the room), and at the
     coarser levels that lining is drawn further in, so a coarser skin cannot cut into it. A coarser level's skin is made
     as if each point wore its own paint, so the edge of a band stays where the sheet has it.

Axes: x ahead, y to starboard, z up, metres. A sheet's v runs down in the pack and in the pictures.
"""
import sys, os, json, math, struct, zlib, time, argparse, subprocess, tempfile
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "b17-next"))
import numpy as np
from numba import njit, prange
from scipy.spatial import cKDTree
from scipy.sparse import coo_matrix
from scipy.sparse.csgraph import connected_components
from PIL import Image
import xatlas
import meshoptimizer as mo
import game as G                                   # Mesh, tangents, fewer, lin, srgb, unit: the new B-17's own
import paint as B                                  # raster, spread, normals, fbm

SW, ROW = 32, 8                                    # squares of one finish, in the sheet's top left corner
CLEAR = 40                                         # rows of the sheet kept clear for them
FINISH = [(0.9, 0.0), (0.7, 0.0), (0.5, 0.0), (0.3, 0.0), (0.9, 1.0), (0.7, 1.0), (0.5, 1.0), (0.3, 1.0)]   # square: roughness, metal
WHITE = 0                                          # the square the game's own points read
SKIN = {"upper", "upper2", "under", "nose", "boss", "glare", "band", "band_under", "frame", "patch", "canvas", "red"}
LINE = {"line": (0.0055, 0.70, 0.0008), "seam": (0.0075, 0.80, 0.0012), "seam_under": (0.0075, 0.80, 0.0012)}   # half width m, how dark, how deep m
RIVET = {"rivet", "rivet_under"}
LEFT = {"blade", "blade_back", "blade_band", "blade_tip", "blur", "blur_tip", "torn"}
MEN = {"leather", "skin", "suit", "vest", "goggles", "boot", "head"}          # (a file's "leg" is an undercarriage leg)
GRIME = np.array([0.048, 0.037, 0.025])            # Battle/AirGrit.h GrimeRgb: what the far shape's film goes toward
SOOT = np.array([0.0176, 0.0137, 0.0110])
LUM = np.array([0.2126, 0.7152, 0.0722])
WORN = 32.0                                        # steps of the Finish sheet's red a doubling
MIDDLE = (0.90, 0.52)                              # the middle share of a squadron (Battle/AirHullOwn.h DirtOf[11]): its Tone, and 1 + its Worn
LODS = [None, dict(G.LODS[1]), dict(G.LODS[2])]   # the close mesh as it is, then the new B-17's two coarser errors


def say(*a):
    print(*a, flush=True)


# ------------------------------------------------------------------------------------------------ the file
class Craft:
    pass


def taken(game, kind):
    """the numbers of the file's triangles that AirGlass::Open calls panes (p), lined walls (l) and turned men (t)"""
    src = os.path.join(game, "Source", "TheaterCommand"); exe = os.path.join(tempfile.gettempdir(), "plane-skins", "air_glass_test")
    files = [os.path.join(game, "Tools", "air_show", "air_glass_test.cpp")] + [os.path.join(src, "Battle", n + ".cpp") for n in ("AirGlass", "AirScrew", "AirSheen", "LandJson")]
    if not os.path.exists(exe) or any(os.path.getmtime(f) > os.path.getmtime(exe) for f in files):
        os.makedirs(os.path.dirname(exe), exist_ok=True)
        subprocess.run(["g++", "-std=c++20", "-O2", "-I" + src, *files, "-o", exe], check=True)
    out = subprocess.run([exe, "--taken", os.path.join(game, "Content", "Models", kind + ".json")], capture_output=True, text=True, check=True).stdout
    got = {"p": [], "l": [], "t": []}
    for line in out.split("\n"):
        if line: got[line[0]].append(int(line[2:]))
    return {k: np.array(v, np.int64) for k, v in got.items()}


def load(models, kind, glass):
    D = json.load(open(os.path.join(models, kind + ".json")))
    M = D["near"]; c = Craft(); c.kind, c.D = kind, D
    c.P = np.array(M["points"], float).reshape(-1, 3)
    c.N = G.unit(np.array(M["facings"], float).reshape(-1, 3))
    T = np.array(M["triangles"], np.int64).reshape(-1, 3)
    c.N[np.unique(T[glass["t"]])] *= -1                       # her men laid inside out: their facings turn about, and the winding below with them
    g = np.cross(c.P[T[:, 1]] - c.P[T[:, 0]], c.P[T[:, 2]] - c.P[T[:, 0]])
    whole = np.linalg.norm(g, axis=1) > 1e-12
    was = np.where(whole)[0]; T = T[whole]
    g = np.cross(c.P[T[:, 1]] - c.P[T[:, 0]], c.P[T[:, 2]] - c.P[T[:, 0]])
    f = (g * c.N[T].sum(1)).sum(1) < 0                       # a triangle faces the way its corners' facings say
    T[f] = T[f][:, [0, 2, 1]]
    c.T = T
    c.names = list(D["paint_names"])
    c.col = np.array([G.lin(h) for h in D["colours"]])
    c.paint = np.array(M["paints"], np.int64)
    c.shade = np.array(M["shade"], float)
    c.rough = np.array(M["gloss"], float) / 100.0              # (the file's "gloss" is how rough, in hundredths)
    c.metal = np.array(M["metal"], float) / 100.0
    tp = c.paint[T]
    c.tpaint = np.where(tp[:, 1] == tp[:, 2], tp[:, 1], tp[:, 0])
    name = np.array(c.names, object)[c.tpaint]
    parts = [p["name"] for p in D["parts"]]
    prop = np.array([parts[k].startswith("prop") for k in np.array(M["part"])[T[:, 0]]])
    role = np.full(len(T), "plain", object)
    role[np.isin(name, list(SKIN))] = "skin"
    pane = np.isin(was, glass["p"])
    role[pane] = "glass"                                     # (a pane is what the game's law calls one; other glass stays painted)
    c.lined = np.isin(was, glass["l"])
    role[np.isin(name, list(LINE))] = "line"
    role[np.isin(name, list(RIVET))] = "rivet"
    role[(np.isin(name, list(LEFT)) | prop) & ~pane] = "left"
    c.role, c.tname = role, name
    return c


# ------------------------------------------------------------------------------------------------ laid flat
def unwrap(c, side):
    """the skin's points again (one a place on the sheet), its triangles, and each point's place in texels (row 0 at the top)"""
    t = c.T[c.role == "skin"]
    u, inv = np.unique(t, return_inverse=True); t = inv.reshape(-1, 3)
    at = xatlas.Atlas()
    at.add_mesh(c.P[u].astype(np.float32), t.astype(np.uint32), c.N[u].astype(np.float32))
    po = xatlas.PackOptions(); po.resolution = side; po.padding = 4; po.bilinear = True; po.create_image = False
    at.generate(xatlas.ChartOptions(), po)
    if at.atlas_count != 1: raise SystemExit(f"the skin went onto {at.atlas_count} sheets, not one")
    vmap, idx, uv = at[0]
    src = u[vmap]
    px = np.stack([uv[:, 0] * side, CLEAR + uv[:, 1] * (side - CLEAR)], 1).astype(np.float64)
    say(f"  laid flat: {len(idx):,} triangles, {len(src):,} points, {at.chart_count} pieces, {at.utilization * 100:.0f} % of the sheet used")
    return src, idx.astype(np.int64), px


def lay(c, src, tri, px, side):
    """every texel of the skin: place, facing, colour (linear), the file's shade, roughness and metal"""
    att = np.concatenate([c.P[src], c.N[src], c.col[c.paint[src]], c.shade[src, None], c.rough[src, None], c.metal[src, None]], 1).astype(np.float32)
    A = np.zeros((side, side, att.shape[1]), np.float32); kd = np.zeros((side, side), np.uint8)
    hit = B.raster(px, tri, att, 1, side, A, kd)
    if hit > 50: say(f"  OVERLAP: {hit} texels laid twice")
    return A, kd


# ------------------------------------------------------------------------------------------------ her own lines and rivets
def strips(P, T):
    """a line of the file is a ribbon of long thin triangles: the middle line of each, from its short edge to its far end"""
    a, b, d = P[T[:, 0]], P[T[:, 1]], P[T[:, 2]]
    L = np.stack([np.linalg.norm(b - a, axis=1), np.linalg.norm(d - b, axis=1), np.linalg.norm(a - d, axis=1)], 1)
    k = L.argmin(1); n = np.arange(len(T))
    p0, p1, far = P[T[n, k]], P[T[n, (k + 1) % 3]], P[T[n, (k + 2) % 3]]
    mid = (p0 + p1) / 2
    near = np.where((np.linalg.norm(far - p0, axis=1) < np.linalg.norm(far - p1, axis=1))[:, None], p0, p1)
    return mid, mid + (far - near)


def lines_near(c, Pt, Nt, reach=0.06):
    """for each texel: how far across the skin its nearest line of each kind lies (m), and that line's kind"""
    best = np.full(len(Pt), np.inf); kind = np.zeros(len(Pt), np.int64)
    for k, name in enumerate(LINE):
        t = c.T[(c.role == "line") & (c.tname == name)]
        if not len(t): continue
        a, b = strips(c.P, t)
        nrm = G.unit(np.cross(c.P[t[:, 1]] - c.P[t[:, 0]], c.P[t[:, 2]] - c.P[t[:, 0]]))
        n = np.maximum(np.ceil(np.linalg.norm(b - a, axis=1) / 0.0025).astype(int), 1) + 1
        own = np.repeat(np.arange(len(t)), n)
        f = np.concatenate([np.linspace(0, 1, m) for m in n])[:, None]
        S = a[own] * (1 - f) + b[own] * f
        d, i = cKDTree(S).query(Pt, distance_upper_bound=reach, workers=-1)
        ok = np.isfinite(d)
        v = Pt[ok] - S[i[ok]]
        up = (v * Nt[ok]).sum(1)
        across = np.sqrt(np.maximum((v * v).sum(1) - up * up, 0))
        across[(np.abs(up) > 0.03) | ((nrm[own[i[ok]]] * Nt[ok]).sum(1) < 0.3)] = np.inf
        w = np.where(ok)[0]; better = across < best[w]
        best[w[better]] = across[better]; kind[w[better]] = k
    return best, kind


def rivets_near(c, Pt, Nt, reach=0.03):
    t = c.T[c.role == "rivet"]
    if not len(t): return np.full(len(Pt), np.inf)
    S = c.P[t].mean(1)
    d, i = cKDTree(S).query(Pt, distance_upper_bound=reach, workers=-1)
    ok = np.isfinite(d); out = np.full(len(Pt), np.inf)
    v = Pt[ok] - S[i[ok]]; up = (v * Nt[ok]).sum(1)
    across = np.sqrt(np.maximum((v * v).sum(1) - up * up, 0)); across[np.abs(up) > 0.02] = np.inf
    out[ok] = across
    return out


def panels(kd, ys, xs, Pt, Nt, shut, texel):
    """which panel each texel lies in: the skin between her lines, found on the sheet and joined again across the sheet's
    own cuts, so that a panel is one whatever way it was laid flat; -1 on a line"""
    H, W = kd.shape
    node = np.full((H, W), -1, np.int64); free = ~shut
    node[ys[free], xs[free]] = np.arange(free.sum())
    n = int(free.sum()); I, J = [], []
    a, b = node[:, :-1], node[:, 1:]; m = (a >= 0) & (b >= 0); I.append(a[m]); J.append(b[m])
    a, b = node[:-1, :], node[1:, :]; m = (a >= 0) & (b >= 0); I.append(a[m]); J.append(b[m])
    full = np.pad(kd > 0, 1)
    edge = (kd > 0) & ~(full[:-2, 1:-1] & full[2:, 1:-1] & full[1:-1, :-2] & full[1:-1, 2:])
    e = np.where(edge[ys, xs] & free)[0]
    if len(e):
        pr = cKDTree(Pt[e]).query_pairs(1.6 * texel, output_type="ndarray")
        pr = pr[(Nt[e[pr[:, 0]]] * Nt[e[pr[:, 1]]]).sum(1) > 0.5]
        I.append(node[ys[e[pr[:, 0]]], xs[e[pr[:, 0]]]]); J.append(node[ys[e[pr[:, 1]]], xs[e[pr[:, 1]]]])
    I, J = np.concatenate(I), np.concatenate(J)
    many, lab = connected_components(coo_matrix((np.ones(len(I), np.int8), (I, J)), shape=(n, n)), directed=False)
    out = np.full(len(Pt), -1, np.int64); out[free] = lab
    return out, many


# ------------------------------------------------------------------------------------------------ the paint
@njit(parallel=True, cache=True)
def grain(P, sx, sy, sz, o, out):
    for i in prange(len(P)):
        out[i] = B.fbm(P[i, 0] * sx, P[i, 1] * sy, P[i, 2] * sz, o)


def noise(P, sx, sy, sz, o=4, off=0.0):
    out = np.zeros(len(P), np.float64)
    grain(np.ascontiguousarray(P + off, np.float64), float(sx), float(sy), float(sz), int(o), out)
    return out


def ss(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def hash01(k, salt):
    k = (k.astype(np.uint64) + np.uint64(salt)) * np.uint64(0x9E3779B97F4A7C15)
    k ^= k >> np.uint64(29); k *= np.uint64(0xBF58476D1CE4E5B9); k ^= k >> np.uint64(32)
    return (k & np.uint64(0xFFFFFF)).astype(float) / float(0xFFFFFF)


def runs_back(Pt, Nt, at, long, wide0, widen, deep=0.5):
    """a stain from the place `at`, carried back by the airflow along her skin: how much of it each texel has (0 to 1)"""
    v = Pt - at
    back = -v[:, 0]
    nyz = Nt.copy(); nyz[:, 0] = 0; nyz = G.unit(nyz + 1e-9)
    off = v.copy(); off[:, 0] = 0
    out = (off * nyz).sum(1)                                   # how far off the skin's own plane the place is
    side = np.sqrt(np.maximum((off * off).sum(1) - out * out, 0))
    w = wide0 + widen * np.maximum(back, 0)
    s = np.exp(-(side / w) ** 2) * np.exp(-np.maximum(back, 0) / long) * ss(-0.04, 0.03, back) * (np.abs(out) < deep)
    return s


def stains(c, Pt, Nt):
    """soot from her exhausts and her guns, and oil along her belly: each from where the file says it starts"""
    soot = np.zeros(len(Pt)); oil = np.zeros(len(Pt))
    streak = 0.45 + 1.1 * noise(Pt, 0.9, 14.0, 14.0, 3, 17.0)
    ex = c.P[c.T[c.tname == "exhaust"]].mean(1) if (c.tname == "exhaust").any() else np.zeros((0, 3))
    eng = [np.array(s["at"], float) for s in c.D["sockets"] if s["name"].startswith("engine")]
    if len(ex):
        # one stain an engine and a side of it: from the hindmost of its stacks
        which = np.array([int(np.argmin([np.linalg.norm(e - q) for q in eng])) if eng else 0 for e in ex])
        for k in np.unique(which):
            for sgn in (-1, 1):
                ref = eng[k][1] if eng else 0.0
                m = (which == k) & (np.sign(ex[:, 1] - ref + 1e-9) == sgn)
                if not m.any(): continue
                at = np.array([ex[m][:, 0].min(), ex[m][:, 1].mean(), ex[m][:, 2].mean()])
                span = float(np.ptp(ex[m][:, 2])) / 2 + 0.07
                s = runs_back(Pt, Nt, at, 2.3, span, 0.07)
                s *= (np.sign(Pt[:, 1] - ref + 1e-9) == sgn) | (np.abs(Nt[:, 2]) > 0.6)
                soot = np.maximum(soot, 1.25 * s)
    for s in c.D["sockets"]:
        if s["name"].startswith("gun"):
            soot = np.maximum(soot, 1.0 * runs_back(Pt, Nt, np.array(s["at"], float), 0.55, 0.03, 0.05, deep=0.3))
    for e in eng:
        under = ss(0.25, 0.7, -Nt[:, 2])
        oil = np.maximum(oil, 0.95 * under * runs_back(Pt, Nt, e + [-0.8, 0, -0.5], 3.2, 0.20, 0.05, deep=1.2))
    return np.clip(soot * streak, 0, 0.96), np.clip(oil * streak, 0, 0.85)


def paint(c, A, kd, kept, side):
    ys, xs = np.nonzero(kd)
    Pt = A[ys, xs, 0:3].astype(np.float64); Nt = G.unit(A[ys, xs, 3:6].astype(np.float64))
    base = A[ys, xs, 6:9].astype(np.float64); shade = A[ys, xs, 9].astype(np.float64)
    rough0 = A[ys, xs, 10].astype(np.float64); metal0 = A[ys, xs, 11].astype(np.float64)
    # how many texels a metre: from the sheet itself
    tex = math.sqrt(len(ys) / c.area)
    say(f"  {len(ys):,} texels of skin, {tex:.0f} a metre ({1000 / tex:.1f} mm each)")

    dl, lk = lines_near(c, Pt, Nt); dr = rivets_near(c, Pt, Nt)
    half = np.array([v[0] for v in LINE.values()])[lk]; dark = np.array([v[1] for v in LINE.values()])[lk]; deep = np.array([v[2] for v in LINE.values()])[lk]
    half = np.maximum(half, 0.8 / tex)                       # never thinner than a texel and a half across
    line = np.where(np.isfinite(dl), 1 - ss(0.45 * half, 1.25 * half, dl), 0.0)
    rr = max(0.0055, 0.9 / tex)
    rivet = np.where(np.isfinite(dr), np.exp(-(dr / rr) ** 2), 0.0)
    pan, many = panels(kd, ys, xs, Pt, Nt, np.isfinite(dl) & (dl < np.maximum(half, 0.85 / tex)), 1 / tex)
    size = np.bincount(pan[pan >= 0], minlength=many)
    big = (pan >= 0) & (size[np.maximum(pan, 0)] >= 60)
    h1, h2 = hash01(np.maximum(pan, 0), 11), hash01(np.maximum(pan, 0), 23)
    say(f"  lines on {100 * (line > 0.5).mean():.1f} % of her skin, rivets on {100 * (rivet > 0.5).mean():.1f} %, {int((size >= 60).sum()):,} panels")

    bare = metal0 > 0.5                                      # bare metal: its panels differ more, and it shines
    # paint as it left the works: each panel a little its own tone
    tone = np.where(big, 1 + np.where(bare, 0.11, 0.05) * (h1 - 0.5) - np.where(bare & (h2 > 0.86), 0.07, 0.0), 1.0)
    ao = 1 - 0.55 * (1 - shade)
    clean = base * tone[:, None]

    soot, oil = stains(c, Pt, Nt)
    streak = noise(Pt, 0.33, 4.2, 4.2, 4, 3.0)               # the film's streaks: 3 m long, a quarter metre wide (AirGrit's)
    fine = noise(Pt, 3.0, 40.0, 40.0, 3, 9.0)
    blot = noise(Pt, 1.3, 1.3, 1.3, 3, 31.0)
    under = ss(0.2, 0.7, -Nt[:, 2])
    halo = np.where(np.isfinite(dl), np.exp(-(dl / 0.03) ** 2), 0.0) * (0.4 + 1.2 * blot)
    pattern = (0.25 + 1.5 * streak) * (0.80 + 0.4 * fine) * (0.82 + 0.36 * blot) + 0.30 * under + 0.45 * halo
    linework = np.minimum(line * dark * (0.55 + 0.75 * ss(0.25, 0.75, blot)), 0.9)   # a seam's dirt fades in places: never a drawn grid
    rivetwork = rivet * 0.58 * (0.6 + 0.8 * fine)

    # the film goes toward the grime, and on a paint as dark as the grime toward a darker one of its own: dirt never lightens
    toward = np.where(((clean @ LUM) > 2.5 * (GRIME @ LUM))[:, None], GRIME[None, :], 0.55 * clean)

    def made(a):
        film = np.clip(a * pattern, 0, 0.72)
        x = clean + (toward - clean) * film[:, None]
        x = x * (1 - linework)[:, None] * (1 - rivetwork)[:, None]
        x = x + (np.minimum(GRIME * 0.8, x) - x) * oil[:, None]
        x = x + (np.minimum(SOOT, x) - x) * soot[:, None]
        return x, film

    yc = np.maximum(clean @ LUM, 1e-6)
    lo, hi = 0.0, 1.2
    shown = lambda r: MIDDLE[0] * np.minimum(r, 1.0) ** MIDDLE[1]   # what the middle one of a squadron shows of it
    for _ in range(24):                                      # the film that brings that one to the light her far shape keeps
        a = (lo + hi) / 2
        now, film = made(a)
        if shown((now @ LUM) / yc).mean() > kept: lo = a
        else: hi = a
    now, film = made((lo + hi) / 2)
    ratio = (now @ LUM) / yc
    say(f"  film {(lo + hi) / 2:.3f}: painted at her dirtiest she keeps {ratio.mean():.3f} of her coat's light, the middle one of a squadron {shown(ratio).mean():.3f} (asked {kept}); "
        f"darkest {ratio.min():.2f}; soot on {100 * (soot > 0.2).mean():.1f} %, oil on {100 * (oil > 0.15).mean():.1f} %")
    worn = np.minimum(np.log2(np.maximum(ratio, 1e-3)), 0.0)  # (over none reads as a chip: dust on black paint is left as painted)

    dirt = np.clip(0.9 * film + soot + 0.8 * oil, 0, 1)
    shine = np.maximum(1 - dirt, 0.08)                        # what of her shine the dirt leaves (AirGrit's ShineDirt, ShineLeast)
    rough = 1 - (1 - np.clip(rough0 * np.where(big, 1 + 0.30 * (h2 - 0.5), 1.0), 0.05, 1)) * shine
    rough = rough + (0.85 - rough) * np.maximum(line, 0.6 * rivet)
    metal = metal0 * (1 - 0.85 * np.maximum(soot, oil))   # (a line stays metal: dark metal, not chalk)
    pillow = noise(Pt, 7.0, 7.0, 7.0, 2, 51.0) - 0.5
    high = -deep * line - 0.0005 * rivet + np.where(bare, 0.0005, 0.0002) * pillow * (1 - 0.6 * ss(0.5, 0.9, np.abs(Nt[:, 2])))

    H = np.zeros((side, side), np.float32); H[ys, xs] = high
    nrm = np.zeros((side, side, 3), np.float32)
    B.normals(H, kd, float(tex), nrm, 2.5)
    out = np.zeros((side, side, 9), np.float32)
    out[..., 0:3] = 1.0; out[..., 3:6] = (0.5, 0.5, 1.0); out[..., 6:9] = (0.5, FINISH[WHITE][0], FINISH[WHITE][1])
    out[ys, xs, 0:3] = G.srgb(np.clip(now * ao[:, None], 0, 1))
    out[ys, xs, 3:6] = nrm[ys, xs]
    out[ys, xs, 6] = np.clip(np.floor(worn * WORN + 128.5) / 255.0, 0, 1)
    out[ys, xs, 7] = np.clip(rough, 0.04, 1); out[ys, xs, 8] = np.clip(metal, 0, 1)
    k2 = kd.copy()
    B.spread(k2, out, 8)
    # the squares of one finish, and nothing else, in the rows kept clear
    out[:CLEAR, :, 0:3] = 1.0; out[:CLEAR, :, 3:6] = (0.5, 0.5, 1.0); out[:CLEAR, :, 6] = 128 / 255.0
    out[:CLEAR, :, 7] = FINISH[WHITE][0]; out[:CLEAR, :, 8] = FINISH[WHITE][1]
    for k, (r, m) in enumerate(FINISH):
        out[:SW, k * SW:(k + 1) * SW, 7] = r; out[:SW, k * SW:(k + 1) * SW, 8] = m
    return (np.clip(out, 0, 1) * 255 + 0.5).astype(np.uint8), dict(tex=tex, kept=float(ratio.mean()))


# ------------------------------------------------------------------------------------------------ the close mesh
def square(k):
    return ((k + 0.5) * SW, 0.5 * SW)


def finish_of(rough, metal):
    return int(np.argmin([(rough - r) ** 2 + 4 * (metal - m) ** 2 for r, m in FINISH]))


def seen_inside(c, reach=1.2, clear=0.02):
    """which triangles turn their BACK to the room under her glass: only those can show their inside through it. The room is
    taken as the middle of the panes within reach. A wall that already faces into the room (a file's own inner wall) is not
    one, and a lining drawn for it would face outward a little under her skin: nothing close, but a coarser level's skin
    cuts into it"""
    mid = c.P[c.T].mean(1)
    g = np.cross(c.P[c.T[:, 1]] - c.P[c.T[:, 0]], c.P[c.T[:, 2]] - c.P[c.T[:, 0]])
    back = -G.unit(g)
    pane = c.role == "glass"
    panes, wide = mid[pane], np.linalg.norm(g[pane], axis=1)
    out = np.zeros(len(c.T), bool)
    if not len(panes): return out
    for a in range(0, len(c.T), 4096):
        d = panes[None] - mid[a:a + 4096, None]
        w = (np.linalg.norm(d, axis=2) < reach) * wide[None]
        room = (d * w[:, :, None]).sum(1) / np.maximum(w.sum(1), 1e-12)[:, None]
        out[a:a + 4096] = (w.sum(1) > 0) & ((room * back[a:a + 4096]).sum(1) > clear)
    return out


def pieces(c, src, tri, px, side):
    """her close mesh in pieces of one kind: the painted skin, fittings by their finish, her men, her glass"""
    out = []
    P, N = c.P[src], c.N[src]
    UV = np.stack([px[:, 0] / side, 1 - px[:, 1] / side], 1)
    C = np.ones((len(src), 3))                              # (her colours are in the sheet; a unit's are laid over it by the game)
    out.append(G.Mesh("skinA", "plane", "skin", tri, P=P, N=N, UV=UV, C=C, X=G.tangents(P, N, UV, tri)))
    out[0].own = c.col[c.paint[src]]                         # (each point's own paint: what a coarser level may not smear, see level)
    ao = 1 - 0.55 * (1 - c.shade)
    pc = c.col[c.paint] * ao[:, None]
    fin = np.array([finish_of(r, m) for r, m in zip(c.rough, c.metal)])
    plain = c.role == "plain"
    men = plain & np.isin(c.tname, list(MEN))
    tfin = fin[c.T[:, 0]]
    sets = [("crew", men)] + [(f"plain{k}", plain & ~men & (tfin == k)) for k in range(len(FINISH))] + [("glass", c.role == "glass")]
    if c.lined.any():
        # the walls behind her glass, drawn again facing inward a little inside (AirGlass.h LiningInsetM, LiningKept): the cockpit's own colour
        names = c.names; k = names.index("inside") if "inside" in names else names.index("room") if "room" in names else -1
        hx = c.D["colours"][k] if k >= 0 else "39423A"
        ink = G.lin("".join(f"{int(round(int(hx[i:i + 2], 16) * 0.8)):02X}" for i in (0, 2, 4)))
        t = c.T[c.lined & seen_inside(c)]; used, inv = np.unique(t, return_inverse=True); n = len(used)
        out.append(G.Mesh("lining", "plane", "lining", inv.reshape(-1, 3)[:, [0, 2, 1]], P=c.P[used] - c.N[used] * 0.005, N=-c.N[used], UV=np.zeros((n, 2)), C=np.tile(ink, (n, 1)),
                          X=np.tile([1.0, 0, 0, 1], (n, 1))))
    for mat, m in sets:
        if not m.any(): continue
        t = c.T[m]; used, inv = np.unique(t, return_inverse=True); n = len(used)
        out.append(G.Mesh(mat, "plane", mat, inv.reshape(-1, 3), P=c.P[used], N=c.N[used], UV=np.zeros((n, 2)), C=pc[used] if mat != "glass" else c.col[c.paint[used]],
                          X=np.tile([1.0, 0, 0, 1], (n, 1))))
    return out


def kind_of(mat):
    return 0 if mat == "skinA" else 2 if mat == "glass" else 1


def level(ms, k, side):
    if LODS[k] is None: return ms
    G.SIDE = side
    out = []
    for m in ms:
        if m.mat == "skinA":
            # made coarser as if each point wore its own paint, so that the edge of a band or of her glare panel stays where the sheet has it
            q = G.fewer(G.Mesh(m.mat, m.part, m.name, m.T, P=m.P, N=m.N, UV=m.UV, C=m.own, X=m.X), **LODS[k])
            if q is not None: q.C = np.ones_like(q.C)
        else:
            q = G.fewer(m, **LODS[k])
        if q is None: continue
        if q.mat == "lining": q.P = q.P + q.N * (0.02, 0.06)[k - 1]       # (a coarser skin must not cut into it: twice the level's error and a little; it faces the room, so this is inward)
        out.append(q)
    return out


def section(ms, side):
    """pieces of one kind joined, corners in the order the card likes them"""
    P, N, X, UV, C, T, o = [], [], [], [], [], [], 0
    for m in ms:
        n = len(m.P)
        P.append(m.P); N.append(m.N); X.append(m.X); C.append(m.C); T.append(m.T + o); o += n
        if m.mat == "skinA": UV.append(np.stack([m.UV[:, 0], 1 - m.UV[:, 1]], 1))
        elif m.mat == "glass": UV.append(np.zeros((n, 2)))
        else: UV.append(np.tile(np.array(square(int(m.mat[5:]) if m.mat.startswith("plain") else WHITE)) / side, (n, 1)))
    P, N, X, UV, C, T = (np.concatenate(v) for v in (P, N, X, UV, C, T))
    I = T.astype(np.uint32).ravel(); J = np.zeros_like(I); mo.optimize_vertex_cache(J, I, len(I), len(P))
    u, first = np.unique(J, return_index=True); order = u[np.argsort(first)]; back = np.zeros(len(P), np.uint32); back[order] = np.arange(len(order))
    return dict(P=P[order], N=N[order], X=X[order], UV=UV[order], C=C[order], I=back[J])


def write_pack(path, ms, near, far, side):
    """TCHULL02, as tools/b17-next/game.py writes it: one group, "body"; kinds 0 the sheet's skin, 1 what reads a square of
    one finish, 2 glass"""
    q16 = lambda v: np.clip(np.round(np.asarray(v) * 32767), -32767, 32767).astype("<i2")
    head, body, count, keep = [], [], np.zeros((len(LODS), 3), int), None
    S = [[None] * 3 for _ in LODS]
    for k in range(len(LODS)):
        by = {}
        for m in level(ms, k, side): by.setdefault(kind_of(m.mat), []).append(m)
        for s, l in by.items():
            S[k][s] = section(l, side); count[k, s] = len(S[k][s]["I"]) // 3
    P0 = np.concatenate([x["P"] for x in S[0] if x is not None])
    head.append(struct.pack("<24s9f", b"body", 0, 0, 0, *P0.min(0), *P0.max(0)))
    for k in range(len(LODS)):
        for x in S[k]:
            head.append(struct.pack("<2I", *(0, 0) if x is None else (len(x["P"]), len(x["I"]))))
            if x is None: continue
            nv = len(x["P"])
            body += [x["P"].astype("<f4").tobytes(), np.c_[q16(x["N"]), np.zeros(nv, "<i2")].astype("<i2").tobytes(), q16(x["X"]).tobytes(), x["UV"].astype("<f4").tobytes(),
                     np.c_[(G.srgb(np.clip(x["C"], 0, 1)) * 255 + .5).astype(np.uint8), np.full(nv, 255, np.uint8)].tobytes(), x["I"].astype("<u4").tobytes()]
    w = square(WHITE)
    data = struct.pack("<8s5I4f", b"TCHULL02", 1, len(LODS), 3, near, far, ROW * SW / side, SW / side, w[0] / side, w[1] / side) + b"".join(head) + b"".join(body)
    data += struct.pack("<I", zlib.crc32(data))
    open(path, "wb").write(data)
    for k in range(len(LODS)): say(f"  close level {k}: {count[k].sum():,} triangles (skin {count[k, 0]:,}, plain {count[k, 1]:,}, glass {count[k, 2]:,})")
    say(" ", os.path.basename(path), f"{len(data) / 1e6:.2f} MB")
    return S


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("kind"); ap.add_argument("--side", type=int, default=2048); ap.add_argument("--game", default=os.path.join(HERE, "..", "..", "unreal", "TheaterCommand"))
    ap.add_argument("--out"); ap.add_argument("--kept", type=float, default=0.62); ap.add_argument("--keep")
    a = ap.parse_args(); t0 = time.time()
    models = os.path.join(a.game, "Content", "Models"); out = a.out or os.path.join(models, "Hull"); os.makedirs(out, exist_ok=True)
    glass = taken(a.game, a.kind)
    c = load(models, a.kind, glass)
    say(f"  glass: {len(glass['p']):,} panes, {int((c.lined & seen_inside(c)).sum()):,} of {len(glass['l']):,} walls lined (the rest face the room already), {len(glass['t']):,} of her men's triangles turned")
    roles, n = np.unique(c.role, return_counts=True)
    say(a.kind, dict(zip(roles, n)))
    t = c.T[c.role == "skin"]
    c.area = float(np.linalg.norm(np.cross(c.P[t[:, 1]] - c.P[t[:, 0]], c.P[t[:, 2]] - c.P[t[:, 0]]), axis=1).sum() / 2)
    src, tri, px = unwrap(c, a.side)
    A, kd = lay(c, src, tri, px, a.side)
    img, info = paint(c, A, kd, a.kept, a.side)
    for name, sl in (("Colour", slice(0, 3)), ("Normal", slice(3, 6)), ("Finish", slice(6, 9))):
        f = os.path.join(out, f"{a.kind}_A_{name}.png"); Image.fromarray(img[..., sl]).save(f, compress_level=6)
        say(" ", os.path.basename(f), f"{os.path.getsize(f) / 1e6:.2f} MB")
    ms = pieces(c, src, tri, px, a.side)
    D = c.D
    first = write_pack(os.path.join(out, a.kind + ".hull"), ms, len(D["near"]["points"]) // 3, len(D["far"]["points"]) // 3, a.side)
    if a.keep:
        os.makedirs(a.keep, exist_ok=True)
        np.savez(os.path.join(a.keep, a.kind + ".npz"), **{f"{k}{s}" + (f"L{l}" if l else ""): first[l][s][k] for l in range(len(LODS)) for s in range(3) if first[l][s] is not None for k in ("P", "N", "UV", "C", "I")})
    say(f"  {time.time() - t0:.0f} s")


if __name__ == "__main__":
    main()
