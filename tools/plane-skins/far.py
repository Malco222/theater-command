"""The painted aircraft as they are drawn past 300 m: Content/Models/Hull/Far/<Kind>.hull, made of <Kind>.hull.

    python far.py [KIND ...] [--game unreal/TheaterCommand] [--out FOLDER]      (default: every pack in Content/Models/Hull)

Past 300 m an aircraft used to fall from her painted sheets to her model file's far shape in flat paint, which mostly held
more triangles than the painted level drawn nearer in (a Stuka 11,992 against 4,839; Brian, 25 December 2026: "find ways to
make the graphics in the game better but also removing waste"). These are her own painted skin taken further down, on the
same sheets: nothing changes at 300 m but how finely she is cut.

A pack of the same layout (TCHULL02, Battle/AirHullPack.h) with one group, "body", all her parts in it, and three levels, each
for a distance (Battle/AirFar.h, FromM): what nobody can see from outside is left out (her glass is painted at that distance,
so her cabins go), then pieces too small to see; the rest is taken down to about an eighth of a pixel of Brian's own picture there
(0.145 m at 300 m through the battle's 55 degree lens), and each level is let out by the centimetre or so that taking triangles
off a round thing cuts inside it, so that she covers as much of the sky as she did. Needs numpy, scipy, embreex and meshoptimizer's own library, release 1.0
or later (the Python package's is older and cannot join two patches of a sheet): --lib names it, or --source the folder of its
release, which is built here (g++ -O2 -shared -fPIC src/*.cpp).
"""
import sys, os, argparse, ctypes, glob, struct, subprocess, tempfile, zlib, time
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "b17-next"))
import numpy as np
from look import read

# what each level may be off by: metres, which is also how far her paint may slip along her; her facing, as a length; shade.
# Then the pieces less than so many metres long that go, and the strips lying on her skin less than so many wide (a Wellington's
# ribs under her cloth, 3 cm, are 23,000 triangles). From 300, 700 and 1,500 m, where a pixel is 0.145, 0.34 and 0.73 m
FAR = [dict(err=0.020, dn=0.9, dc=0.5, small=0.10, strip=0.07), dict(err=0.045, dn=1.3, dc=0.8, small=0.18, strip=0.10), dict(err=0.090, dn=1.8, dc=1.2, small=0.35, strip=0.20)]
LEVEL = 1                                       # (made of the pack's second level: 7 mm off the first)
RAYS = 96                                       # ways out of her each corner of a triangle is asked
DEEP = 0.35                                     # (the open sky a fitting deep in her sees, at most)
SEEN = np.array([[1, 0, 0.05], [0, 1, 0.07], [0.02, 0, 1], [0.7, 0.6, 0.35], [0.7, -0.6, -0.4], [-0.8, 0.4, 0.4]])      # (the ways her outline is measured from)
GRID, MOST = 0.06, 0.12                         # (how finely, and the most a level is let out: metres)
PANE = (43, 66, 84)                             # (what every aircraft's model file paints its glass)
ABSOLUTE, PRUNE, PERMISSIVE = 1 << 2, 1 << 3, 1 << 5
LIB = None


def library(lib, source):
    """meshoptimizer's own, with its calls told what they take"""
    global LIB
    if not lib:
        if not source: sys.exit("far.py: --lib or --source: meshoptimizer 1.0's library, or the folder of its release to build it from")
        lib = os.path.join(tempfile.mkdtemp(), "libmeshopt.so")
        subprocess.run(["g++", "-O2", "-shared", "-fPIC", "-o", lib, *glob.glob(os.path.join(source, "src", "*.cpp"))], check=True)
    LIB = ctypes.CDLL(lib); v, n, f, u = ctypes.c_void_p, ctypes.c_size_t, ctypes.c_float, ctypes.c_uint
    LIB.meshopt_simplifyWithAttributes.argtypes = [v, v, n, v, n, n, v, n, v, n, v, n, f, u, v]; LIB.meshopt_simplifyWithAttributes.restype = n
    LIB.meshopt_simplifyScale.argtypes = [v, n, n]; LIB.meshopt_simplifyScale.restype = f
    LIB.meshopt_optimizeVertexCache.argtypes = [v, v, n, n]; LIB.meshopt_optimizeVertexCache.restype = None


def unit(v):
    return v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-12)


def joined(pack, level):
    """all her parts at one level, a list by kind of (P, N, X, UV, C, T)"""
    out = []
    for kind in range(3):
        parts, o = [], 0
        for name, (pivot, L) in pack.items():
            m = L[level][kind]
            if m is None: continue
            parts.append((m["P"], m["N"], m["X"], m["UV"], m["C"], m["T"].astype(np.int64) + o)); o += len(m["P"])
        out.append([np.concatenate(v) for v in zip(*parts)] if parts else None)
    return out


def ways(n):
    """so many ways, evenly over a ball"""
    k = np.arange(n) + 0.5; z = 1 - 2 * k / n; a = np.pi * (1 + 5 ** 0.5) * k; r = np.sqrt(1 - z * z)
    return np.stack([r * np.cos(a), r * np.sin(a), z], 1)


def open_sky(P, T):
    """of the ways a triangle faces, the share that reach the open sky from it: 0 where nobody outside can see its front"""
    from embreex import rtcore_scene as rs
    from embreex.mesh_construction import TriangleMesh
    scene = rs.EmbreeScene(); TriangleMesh(scene, P[T].astype(np.float32))
    A, B, C = P[T[:, 0]], P[T[:, 1]], P[T[:, 2]]; n = unit(np.cross(B - A, C - A)); out, asked = np.zeros(len(T)), np.zeros(len(T))
    for d in ways(RAYS):
        ask = np.where(n @ d > 0.05)[0]; free = np.zeros(len(ask), bool); asked[ask] += 1
        for w in ((1 / 3, 1 / 3, 1 / 3), (0.8, 0.1, 0.1), (0.1, 0.8, 0.1), (0.1, 0.1, 0.8)):
            at = A[ask] * w[0] + B[ask] * w[1] + C[ask] * w[2] + n[ask] * 0.004
            free |= scene.run(at.astype(np.float32), np.tile(d, (len(ask), 1)).astype(np.float32)) < 0
        out[ask] += free
    return out / np.maximum(asked, 1)


def pieces_of(P, T):
    """the number of the piece each triangle belongs to, triangles that share a place being of one"""
    from scipy.sparse import coo_matrix
    from scipy.sparse.csgraph import connected_components
    _, w = np.unique(np.round(P, 4), axis=0, return_inverse=True); w = w.reshape(-1); t = w[T]
    n = w.max() + 1; e = np.concatenate([t[:, :2], t[:, 1:]])
    return connected_components(coo_matrix((np.ones(len(e)), (e[:, 0], e[:, 1])), (n, n)), directed=False)[1][t[:, 0]]


def wide(P, T):
    """each triangle's area"""
    return np.linalg.norm(np.cross(P[T[:, 1]] - P[T[:, 0]], P[T[:, 2]] - P[T[:, 0]]), axis=1) / 2


def worth_it(P, T, sky, small, strip):
    """the triangles left when the pieces too small to see, the narrow strips on her skin and the fittings deep in a cowling
    (four times as long, but seen from few places) are gone"""
    p = pieces_of(P, T); k = p.max() + 1
    lo, hi = np.full((k, 3), 1e9), np.full((k, 3), -1e9)
    for c in range(3):
        np.minimum.at(lo, p, P[T[:, c]]); np.maximum.at(hi, p, P[T[:, c]])
    of = np.bincount(p, wide(P, T), k); deep = np.bincount(p, wide(P, T) * sky, k) / np.maximum(of, 1e-9) < DEEP
    long = np.linalg.norm(hi - lo, axis=1); each = of / np.maximum(long, 1e-9)
    # (a strip is a sheet and no solid: many of its edges have one triangle)
    _, w = np.unique(np.round(P, 4), axis=0, return_inverse=True); t = w.reshape(-1)[T]
    e = np.sort(np.concatenate([t[:, :2], t[:, 1:], t[:, [2, 0]]]), 1); _, i, n = np.unique(e, axis=0, return_inverse=True, return_counts=True)
    rim = np.bincount(np.tile(p, 3), n[i.reshape(-1)] == 1, k) / np.maximum(3 * np.bincount(p, minlength=k), 1)
    return T[((long >= np.where(deep, 4 * small, small)) & ~((each < strip) & (rim > 0.1)))[p]]


def fewer(m, err, dn, dc, small, strip):
    P, N, X, UV, C, T, sky = m
    T = worth_it(P, T, sky, small, strip)
    if not len(T): return None
    u, i = np.unique(T, return_inverse=True); P, N, X, UV, C, T = P[u], N[u], X[u], UV[u], C[u], i.reshape(-1, 3)
    # (her place on the sheet counted in metres of her, so that her paint slips no further than her skin)
    a, b = UV[T[:, 1]] - UV[T[:, 0]], UV[T[:, 2]] - UV[T[:, 0]]
    sheet = max(1e-4, np.sqrt(np.abs(a[:, 0] * b[:, 1] - a[:, 1] * b[:, 0]).sum() / 2 / wide(P, T).sum()))
    P4, A = np.ascontiguousarray(P, np.float32), np.ascontiguousarray(np.concatenate([N, UV / sheet, C[:, :3] / 255.0], 1), np.float32)
    ext = max(LIB.meshopt_simplifyScale(P4.ctypes.data, len(P4), 12), 1e-6)
    W = np.array([err / dn / ext] * 3 + [1.0 / ext] * 2 + [err / dc / ext] * 3, np.float32)
    I = np.ascontiguousarray(T.ravel(), np.uint32); J = np.zeros_like(I)
    n = LIB.meshopt_simplifyWithAttributes(J.ctypes.data, I.ctypes.data, len(I), P4.ctypes.data, len(P4), 12, A.ctypes.data, 32, W.ctypes.data, 8, None, 0, err, ABSOLUTE | PRUNE | PERMISSIVE, None)
    T = J[:n].reshape(-1, 3).astype(np.int64)
    if not n: return None
    # (a triangle turned over is put right by its corners' facing)
    g = np.cross(P[T[:, 1]] - P[T[:, 0]], P[T[:, 2]] - P[T[:, 0]]); f = (g * N[T].sum(1)).sum(1) < 0; T[f] = T[f][:, [0, 2, 1]]
    I = np.ascontiguousarray(T.ravel(), np.uint32); J = np.zeros_like(I); LIB.meshopt_optimizeVertexCache(J.ctypes.data, I.ctypes.data, len(I), len(P))
    u, first = np.unique(J, return_index=True); order = u[np.argsort(first)]; back = np.zeros(len(P), np.uint32); back[order] = np.arange(len(order))
    return dict(P=P[order], N=N[order], X=X[order], UV=UV[order], C=C[order], T=back[J].reshape(-1, 3))


def shadows(P, T, grid):
    """how much of the sky she covers from each of a few ways, in square metres"""
    from embreex import rtcore_scene as rs
    from embreex.mesh_construction import TriangleMesh
    scene = rs.EmbreeScene(); TriangleMesh(scene, P[T].astype(np.float32)); out = []
    for d in SEEN:
        d = d / np.linalg.norm(d); r = unit(np.cross([0.0, 0.0, 1.0], d)); u = np.cross(d, r); g = np.arange(-20, 20, grid) + grid / 2; a, b = np.meshgrid(g, g)
        at = a.reshape(-1, 1) * r + b.reshape(-1, 1) * u + d * 40
        out.append((scene.run(at.astype(np.float32), np.tile(-d, (len(at), 1)).astype(np.float32)) >= 0).sum() * grid * grid)
    return np.array(out)


def filled(level, whole):
    """a level let out along its corners' facings until it covers as much of the sky as she does: taking triangles off a round
    thing always cuts inside it, and a wing a tenth thinner is a plane a tenth paler against the sky"""
    have = [m for m in level if m is not None]; o, Ps, Ns, Ts = 0, [], [], []
    for m in have:
        Ps.append(m["P"].astype(float)); Ns.append(m["N"].astype(float)); Ts.append(m["T"].astype(np.int64) + o); o += len(m["P"])
    P, N, T = np.concatenate(Ps), np.concatenate(Ns), np.concatenate(Ts)
    # (the corners at one place move as one, so nothing opens)
    _, w = np.unique(np.round(P, 4), axis=0, return_inverse=True); w = w.reshape(-1); way = np.stack([np.bincount(w, N[:, c]) for c in range(3)], 1); way = unit(way)[w]
    lo, hi = 0.0, MOST
    for _ in range(6):
        by = (lo + hi) / 2
        if (shadows(P + way * by, T, GRID) / whole).mean() < 1: lo = by
        else: hi = by
    o = 0
    for m in have:
        n = len(m["P"]); m["P"] = (P + way * lo)[o:o + n].astype(np.float32); o += n
    return lo


def far_of(pack):
    kinds = joined(pack, LEVEL)
    o, Ps, Ts = 0, [], []
    for m in kinds:
        if m is None: continue
        Ps.append(m[0]); Ts.append(m[5] + o); o += len(m[0])
    sky = open_sky(np.concatenate(Ps).astype(float), np.concatenate(Ts)); at = 0
    for m in kinds:
        if m is None: continue
        n = len(m[5]); k = sky[at:at + n]; m[5] = m[5][k > 0]; m.append(k[k > 0]); at += n
    levels = [[None if m is None or not len(m[5]) else fewer(m, **L) for m in kinds] for L in FAR]
    whole = shadows(np.concatenate(Ps).astype(float), np.concatenate(Ts), GRID)
    return levels, int((sky > 0).sum()), len(sky), [filled(L, whole) for L in levels]


def glazed(levels):
    """her panes in the colour every aircraft's model file gives them (its paint "glass"): the new B-17's are kept white, for
    the clear glass she wears close to, and white panes far off would be lamps"""
    for m in (L[2] for L in levels):
        if m is not None and (m["C"][:, :3] == 255).all(): m["C"][:, :3] = PANE
    return levels


def write(path, was, levels):
    q16 = lambda v: np.clip(np.round(np.asarray(v) * 32767), -32767, 32767).astype("<i2")
    P0 = np.concatenate([m["P"] for m in levels[0] if m is not None])
    head = [struct.pack("<24s9f", b"body", 0, 0, 0, *P0.min(0), *P0.max(0))]; body = []
    for L in levels:
        for m in L:
            head.append(struct.pack("<2I", *(0, 0) if m is None else (len(m["P"]), m["T"].size)))
            if m is None: continue
            nv = len(m["P"])
            body += [m["P"].astype("<f4").tobytes(), np.c_[q16(m["N"]), np.zeros(nv, "<i2")].astype("<i2").tobytes(), q16(m["X"]).tobytes(), m["UV"].astype("<f4").tobytes(), m["C"].astype(np.uint8).tobytes(), m["T"].astype("<u4").tobytes()]
    data = struct.pack("<8s3I", b"TCHULL02", 1, 3, 3) + was[20:44] + b"".join(head) + b"".join(body)
    open(path, "wb").write(data + struct.pack("<I", zlib.crc32(data)))
    return len(data) + 4


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("kinds", nargs="*"); ap.add_argument("--game", default=os.path.join(HERE, "..", "..", "unreal", "TheaterCommand")); ap.add_argument("--out"); ap.add_argument("--lib"); ap.add_argument("--source"); a = ap.parse_args(); library(a.lib, a.source)
    hull = os.path.join(a.game, "Content", "Models", "Hull"); out = a.out or os.path.join(hull, "Far"); os.makedirs(out, exist_ok=True)
    for kind in a.kinds or sorted(os.path.basename(f)[:-5] for f in glob.glob(os.path.join(hull, "*.hull"))):
        t0 = time.time(); f = os.path.join(hull, kind + ".hull"); pack = read(f)
        levels, kept, of, by = far_of(pack); glazed(levels); size = write(os.path.join(out, kind + ".hull"), open(f, "rb").read(44), levels)
        many = [sum(0 if m is None else len(m["T"]) for m in L) for L in levels]
        print(f"{kind:15s} {of:7,} triangles, {kept:7,} seen from outside; far {many[0]:5,} / {many[1]:5,} / {many[2]:5,}; {size / 1024:.0f} KB; let out {', '.join(f'{100 * b:.1f}' for b in by)} cm; {time.time() - t0:.1f} s", flush=True)


if __name__ == "__main__": main()
