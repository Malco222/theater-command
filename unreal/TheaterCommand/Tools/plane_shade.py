"""Plane shade: the light that cannot reach into an aircraft's corners, baked into its file with Blender (Brian, 15
December 2026: "use blender or whatever you need to help improving the graphics to make it look even more realistic").

    python plane_shade.py Content/Models/Fw190.json [B17Fine.json ...]       bake each file in place (a `shade` per point)
    python plane_shade.py --all Content/Models                               every aircraft file in the folder
    python plane_shade.py --check Content/Models/Fw190.json                  say what a file's shade is, change nothing

A file with men added by Tools/plane_crew.py (B17Fine) is not baked again here: that tool shades its own men and
keeps the rest; to bake such a file anew, take it without them, bake it, set that tool's BASE, and run it.

Run by Blender's own Python (Blender --background --python plane_shade.py -- ARGS) or by any Python with the bpy module
(pip install bpy). Only Blender's ray caster (mathutils.bvhtree) and point finder (mathutils.kdtree) are used.

The battle draws each point of an aircraft in its paint's colour; with the Battle rules card's "Shadow in the
aircraft's corners" (row flyPlaneShade) that colour is times the point's `shade`, 0 to 1, 1 where the file has none. This fills it
for the near shape and the far one, so a machine stops looking like a kit straight out of the box:

- SHADOW (ambient occlusion): from each point, 48 rays spread over its facing (more of them toward the facing, as the
  light of the sky falls), out to a reach of 7 % of the span (0.5 m to 2.2 m: a fighter's wing root, a bomber's nacelles),
  a near hit counting more than a far one. What a point's own hemisphere is shut in by is how much sky it sees.
  The wing roots, the gap between a nacelle and the wing, under the tailplane where it meets the fuselage, the cockpit
  and its crew, the turrets' wells, the wheel wells and the radiator's mouth darken; open skin stays its own colour.
- What casts no shadow: the airscrews and their blur discs (they turn: a blade's shadow is nowhere for long), the racked
  bombs (gone after the bomb run), and the glass (the sky comes in through the hood).
- What takes no shadow: the airscrews, the glass and its glints, the lamps and the lenses, and the nose art's panel
  (its own picture, its own light).
- The far shape takes the near one's (the nearest near points that face the same way), a little less of it, so the two
  match as one gives way to the other. Each far point takes it from near points of its own kind: a man's from the men,
  the rest from the rest (22 December 2026). A man sits a hand's breadth under the hood's frame and the cockpit's sill,
  shut in on every side, and their far points took his shade for their own: the far Zero's skin beside the hood stood
  0.85 for 1. A file with nobody in it is baked as before, to the number. The plain Dauntless, Kate and Val (the files of 19
  November, which the finer row's "off" is pinned to byte for byte) have not been baked since and keep the far shade of
  the rule before; bake them again only with those pins.

Each file keeps every other number as it was: the arrays are added (or replaced) as the last key of `near` and `far`.
"""
import json
import math
import multiprocessing
import os
import re
import sys

import numpy as np

try:
    import bpy  # noqa: F401  (brings mathutils when run by plain Python with the bpy module)
except ImportError:
    pass
from mathutils import Vector
from mathutils.bvhtree import BVHTree
from mathutils.kdtree import KDTree

RAYS = 48
REACH_OF_SPAN, REACH_LO, REACH_HI = 0.07, 0.5, 2.2
LIFT = 0.004                     # (metres off the skin a ray starts: past its own triangle)
STEP = 0.03                      # (a hit nearer than this is a rivet's head, a scribed line's strip or a patch laid on the
#                                  skin: no shadow worth the name, so the ray goes on past it; at most SKIPS times)
SKIPS = 4
OCC0, OCC1 = 0.06, 0.62          # (shut in less than OCC0 counts nothing: open skin stays its own colour; a wing
#                                  root, a quarter to a half shut in, is well into the ramp; OCC1 and over in full)
RAMP = 0.85
LO = 0.40                        # (the darkest a point goes)
FAR_K = 0.8                      # (the far shape takes this much of it)
# how much a point shut in darkens, by its paint: paint and metal outside, and the cockpit's inside a little more
K_OF = {"default": 0.62, "inside": 0.66, "room": 0.66, "leather": 0.62, "skin": 0.5, "suit": 0.62, "vest": 0.62,
        "goggles": 0.5, "boot": 0.62, "head": 0.5, "tyre": 0.45, "engine": 0.45, "exhaust": 0.5, "soot": 0.45}
CLEAR = {"glass", "glint", "lens", "blur", "blur_tip"}
NO_SHADE = CLEAR | {"blade", "blade_tip", "hub", "lamp_red", "lamp_green", "lamp_white", "decal", "decal_rim"}
MEN = {"skin", "suit", "vest", "leather", "goggles", "boot", "head"}     # (a man's paints, as Tools/planes_fine.py's MEN)


def ray_dirs(n):
    """n cosine-weighted directions about +z (a fixed spiral: every point gets the same set)."""
    i = np.arange(n) + 0.5
    r = np.sqrt(i / n)
    th = i * math.pi * (3 - math.sqrt(5))
    return np.stack([r * np.cos(th), r * np.sin(th), np.sqrt(1 - r * r)], 1)


def arrays(M):
    P = np.array(M["points"], float).reshape(-1, 3)
    N = np.array(M["facings"], float).reshape(-1, 3)
    N /= np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-9)
    T = np.array(M["triangles"], np.int64).reshape(-1, 3)
    paints = np.array(M["paints"], int)
    # (a plain build's file names no parts: all one)
    part = np.array(M["part"], int) if len(M.get("part") or []) == len(paints) else np.zeros(len(paints), int)
    return P, N, T, paints, part


_JOB = {}


def _occlude(rows):
    """The share of each point's hemisphere shut in (by the job's tree, within its reach), for the points `rows`."""
    tree, P, N, reach, D = _JOB["tree"], _JOB["P"], _JOB["N"], _JOB["reach"], _JOB["D"]
    out = np.zeros(len(rows))
    up = np.array((0.0, 0.0, 1.0))
    side = np.array((1.0, 0.0, 0.0))
    for j, i in enumerate(rows):
        n = N[i]
        t1 = np.cross(n, up if abs(n[2]) < 0.9 else side)
        t1 /= np.linalg.norm(t1)
        t2 = np.cross(n, t1)
        W = D[:, :1] * t1 + D[:, 1:2] * t2 + D[:, 2:3] * n
        o = Vector(P[i] + n * LIFT)
        hit = 0.0
        for v in W:
            d = Vector(v)
            start, gone = o, 0.0
            for _ in range(SKIPS + 1):
                loc, _, _, dist = tree.ray_cast(start, d, reach - gone)
                if loc is None:
                    break
                gone += dist
                if gone >= STEP:
                    hit += 1.0 - 0.6 * (gone / reach)
                    break
                start = loc + d * 0.002
                gone += 0.002
        out[j] = hit / len(W)
    return out


def near_shade(D, log=print):
    """The near shape's shade, one number a point (see the module's words)."""
    M = D["near"]
    names = D.get("paint_names") or []
    P, N, T, pa, part = arrays(M)
    spin = {k for k, p in enumerate(D.get("parts") or []) if p.get("kind") == "spin" or p.get("name") == "bombs"}
    clear = {k for k, n in enumerate(names) if n in CLEAR}
    skip = {k for k, n in enumerate(names) if n in NO_SHADE}
    moving = np.isin(part, list(spin))
    casts = ~(moving[T].any(1) | np.isin(pa[T[:, 0]], list(clear)))
    span = float(D.get("span") or (P[:, 1].max() - P[:, 1].min()))
    reach = min(max(REACH_OF_SPAN * span, REACH_LO), REACH_HI)
    tree = BVHTree.FromPolygons([tuple(p) for p in P.tolist()], [tuple(t) for t in T[casts].tolist()], epsilon=0.0)
    takes = np.flatnonzero(~moving & ~np.isin(pa, list(skip)))
    _JOB.update(tree=tree, P=P, N=N, reach=reach, D=ray_dirs(RAYS))
    chunks = [c for c in np.array_split(takes, 64) if len(c)]
    procs = max(1, (os.cpu_count() or 2))
    with multiprocessing.get_context("fork").Pool(procs) as pool:
        parts = pool.map(_occlude, chunks)
    occ = np.zeros(len(P))
    for c, o in zip(chunks, parts):
        occ[c] = o
    # (points at one place, split where the skin turns a corner, agree: the mean of each place's shade)
    key = np.round(P / 0.001).astype(np.int64)
    _, inv = np.unique(key, axis=0, return_inverse=True)
    inv = inv.ravel()
    occ = np.bincount(inv, occ) / np.bincount(inv)
    occ = occ[inv]
    k = np.array([K_OF.get(names[p] if p < len(names) else "", K_OF["default"]) for p in pa])
    s = 1.0 - k * np.clip((occ - OCC0) / (OCC1 - OCC0), 0.0, 1.0) ** RAMP
    s[moving | np.isin(pa, list(skip))] = 1.0
    s = np.clip(s, LO, 1.0)
    log(f"    near: {len(P)} points, {int(casts.sum())} of {len(T)} triangles cast shadow, reach {reach:.2f} m;"
        f" in shadow {int((s < 0.995).sum())} (mean {s.mean():.3f}, darkest {s.min():.2f})")
    return s


def far_shade(D, near_s, log=print):
    """The far shape's: each far point the near points of its own kind nearest it that face its way (a little less of it)."""
    Pn, Nn, _, pa_n, part_n = arrays(D["near"])
    P, N, _, pa, part = arrays(D["far"])
    names = D.get("paint_names") or []
    skip = {k for k, n in enumerate(names) if n in NO_SHADE}
    spin = {k for k, p in enumerate(D.get("parts") or []) if p.get("kind") == "spin" or p.get("name") == "bombs"}
    men = [k for k, n in enumerate(names) if n in MEN]
    trees = {}
    for man in (False, True):
        rows = np.flatnonzero(np.isin(pa_n, men) == man)
        if len(rows):
            trees[man] = KDTree(len(rows))
            for j in rows.tolist():
                trees[man].insert(Pn[j].tolist(), j)
            trees[man].balance()
    out = np.ones(len(P))
    for i in range(len(P)):
        if pa[i] in skip or part[i] in spin:
            continue
        tree = trees.get(bool(pa[i] in men))
        if tree is None:
            continue
        found = tree.find_n(P[i].tolist(), 12)
        w = v = 0.0
        for co, j, d in found:
            face = float(Nn[j] @ N[i])
            if face < 0.3:
                continue
            wt = face / (d + 0.02)
            w += wt
            v += wt * near_s[j]
        if w > 0:
            out[i] = 1.0 - FAR_K * (1.0 - v / w)
    log(f"    far: {len(P)} points, shaded {int((out < 0.995).sum())}, mean {out.mean():.3f}")
    return out


def numbers(s):
    return "[" + ",".join("1" if x >= 0.995 else ("%.2f" % x).rstrip("0").rstrip(".") for x in s) + "]"


def put(text, lod, s):
    """The file's text with `shade` as the last key of its `lod` object (replacing one there), nothing else changed."""
    at = text.find('"%s":{' % lod)
    if at < 0:
        raise ValueError("no %s shape" % lod)
    end = text.find("}", at)          # (the shape holds only lists of numbers: its first closing brace is its own)
    body = text[at:end]
    body = re.sub(r',"shade":\[[^\]]*\]', "", body)
    return text[:at] + body + ',"shade":' + numbers(s) + text[end:]


def bake(path, log=print):
    with open(path) as f:
        text = f.read()
    D = json.loads(text)
    if D.get("kind") != "aircraft" or "near" not in D:
        log(f"  {os.path.basename(path)}: not an aircraft with a near shape, left alone")
        return False
    log(f"  {os.path.basename(path)} ({D.get('name')}):")
    s = near_shade(D, log)
    text = put(text, "near", s)
    if "far" in D:
        text = put(text, "far", far_shade(D, s, log))
    json.loads(text)                  # (still a whole file)
    with open(path + ".tmp", "w") as f:
        f.write(text)
    os.replace(path + ".tmp", path)
    return True


def check(path, log=print):
    D = json.load(open(path))
    for lod in ("near", "far"):
        if lod in D:
            s = np.array(D[lod].get("shade") or [], float)
            n = len(D[lod]["paints"])
            log(f"  {os.path.basename(path)} {lod}: {n} points, shade {'none' if len(s) == 0 else f'{len(s)} (mean {s.mean():.3f}, darkest {s.min():.2f})'}"
                + ("" if len(s) in (0, n) else "  MISMATCH"))


def main(argv):
    if "--" in argv:
        argv = argv[argv.index("--") + 1:]
    if not argv:
        print(__doc__)
        return 2
    if argv[0] == "--check":
        for p in argv[1:]:
            check(p)
        return 0
    paths = argv
    if argv[0] == "--all":
        folder = argv[1]
        paths = []
        for name in sorted(os.listdir(folder)):
            p = os.path.join(folder, name)
            if name.endswith(".json") and os.path.getsize(p) > 50000:
                with open(p) as f:
                    head = f.read(4000)
                if '"kind":"aircraft"' in head.replace(" ", ""):
                    paths.append(p)
    for p in paths:
        bake(p)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
