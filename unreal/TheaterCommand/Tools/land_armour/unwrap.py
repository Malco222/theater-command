#!/usr/bin/env python3
"""Lays every battle vehicle's skin out flat and bakes its sheet (release 2, the row "armourskin").

For each model of Content/Models/Battle it writes, into Content/Models/Battle/Skin:
  <Name>.skin          where each point of the near mesh lies on the sheet, with the few points more that the cuts need
  T_Armour_<Name>.png  the sheet itself (armour_bake.cpp says what its four channels are)

The models' own files are not touched. Shapes met again on one vehicle (track links, road wheels) share one place.
Usage: unwrap.py [Name ...]     (needs numpy, Pillow and xatlas; TC_BAKE names the built armour_bake, TC_OUT another folder)
"""
import concurrent.futures
import json
import os
import subprocess
import sys
import tempfile

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
BATTLE = os.path.join(HERE, "..", "..", "Content", "Models", "Battle")
OUT = os.environ.get("TC_OUT", os.path.join(BATTLE, "Skin"))
BAKE = os.environ.get("TC_BAKE", os.path.join(tempfile.gettempdir(), "armour_bake"))
KINDS = ("tank", "carrier", "car", "aa", "gun", "bike")


def fnv(numbers):
    """The same short check of the triangles as LandKit reads (32 bits, over each whole number)."""
    h = np.uint32(2166136261)
    # (in runs: a running product cannot be done at once, so the numbers are folded sixteen thousand to a lane first)
    a = np.asarray(numbers, dtype=np.uint32)
    lanes = 64
    pad = (-len(a)) % lanes
    a = np.concatenate([a, np.zeros(pad, dtype=np.uint32)]).reshape(-1, lanes)
    lane = np.full(lanes, h, dtype=np.uint32)
    with np.errstate(over="ignore"):
        for row in a:
            lane = (lane ^ row) * np.uint32(16777619)
        for v in lane:
            h = (h ^ v) * np.uint32(16777619)
    return int(h)


def classes(model):
    """What shades each part (armour_bake.cpp's Class): 0 for one always there; a number for each set of swaps' choices that
    show a part, with what hangs on it; from 0x8000 up one for each part that rolls."""
    parts = model["parts"]
    names = [p["name"] for p in parts]
    shown_by = [set() for _ in parts]
    for group, swap in (model.get("swaps") or {}).items():
        if isinstance(swap, dict) and isinstance(swap.get("choices"), dict):
            for choice, what in swap["choices"].items():
                for part in (what.get("parts") or [] if isinstance(what, dict) else []):
                    if part in names:
                        shown_by[names.index(part)].add((group, choice))
    rolls = {w["part"] for w in (model.get("running") or {}).get("wheels") or []}
    numbers, out = {frozenset(): 0}, []
    alone = [False] * len(parts)
    for i, p in enumerate(parts):
        up = p.get("parent", -1)
        if up is not None and up >= 0:
            shown_by[i] |= shown_by[up]
            alone[i] = alone[up]
        alone[i] = alone[i] or p["name"] in rolls
        out.append(0x8000 + i if alone[i] else numbers.setdefault(frozenset(shown_by[i]), len(numbers)))
    return np.array(out, dtype=np.uint16)


def one(name):
    import xatlas
    from PIL import Image

    model = json.load(open(os.path.join(BATTLE, name + ".json")))
    near = model["near"]
    P = np.array(near["points"], dtype=np.float32).reshape(-1, 3)
    N = np.array(near["facings"], dtype=np.float32).reshape(-1, 3)
    T = np.array(near["triangles"], dtype=np.uint32).reshape(-1, 3)
    part = np.array(near["part"], dtype=np.int32)
    paint = np.array(near["paints"], dtype=np.int32)
    tri_part = part[T[:, 0]]
    shade = classes(model)

    # The shapes: a part's triangles, numbered from its own first point; the same numbers and paints again are the same shape.
    groups = {}
    order = np.argsort(tri_part, kind="stable")
    for p in np.unique(tri_part):
        tris = order[tri_part[order] == p]
        pts = np.unique(T[tris])
        local = np.searchsorted(pts, T[tris])
        key = (len(pts), local.tobytes(), paint[pts].tobytes(), min(int(shade[p]), 0x8000))
        groups.setdefault(key, []).append((int(p), tris, pts, local))
    alike = np.repeat(np.arange(len(T), dtype=np.uint32)[:, None], 6, axis=1)
    for copies in groups.values():
        chosen = [copies[k * len(copies) // 6] for k in range(6)]
        rows = np.stack([c[1] for c in chosen], axis=1).astype(np.uint32)
        rows[:, 0] = copies[0][1]
        for _, tris, _, _ in copies:
            alike[tris] = rows

    with tempfile.TemporaryDirectory() as box:
        raw, seen_at, lay_at, sheet_at = (os.path.join(box, f) for f in ("mesh.raw", "seen.bin", "layout.raw", "sheet.rgba"))
        with open(raw, "wb") as f:
            f.write(np.array([len(P), len(T)], dtype=np.uint32).tobytes())
            f.write(P.tobytes() + N.tobytes() + T.tobytes())
            f.write(shade[tri_part].tobytes())
            f.write(alike.tobytes())
        subprocess.run([BAKE, "seen", raw, seen_at], check=True)
        seen = np.fromfile(seen_at, dtype=np.uint8).astype(bool)

        atlas = xatlas.Atlas()
        meshes = []
        area = 0.0
        for copies in groups.values():
            _, tris, pts, local = copies[0]
            shown = np.zeros(len(tris), dtype=bool)
            for _, other, _, _ in copies:
                shown |= seen[other]
            if not shown.any():
                continue
            q = P[pts]
            face = local[shown]
            area += float(np.linalg.norm(np.cross(q[face[:, 1]] - q[face[:, 0]], q[face[:, 2]] - q[face[:, 0]]), axis=1).sum() / 2)
            atlas.add_mesh(q, face.astype(np.uint32), N[pts])
            meshes.append((copies, shown))
        size = 2048 if area > 45 else 1024
        chart, pack = xatlas.ChartOptions(), xatlas.PackOptions()
        chart.max_iterations = 2
        chart.normal_deviation_weight = 2.0
        chart.normal_seam_weight = 1.0
        pack.resolution = size
        pack.padding = 3
        pack.bilinear = True
        pack.create_image = False
        # (the most spots a metre that still go on one sheet: found by halving, for the packer spills onto a second)
        fill = 0.72
        for _ in range(24):
            pack.texels_per_unit = float(np.sqrt(size * size * fill / area))
            atlas.generate(chart, pack)
            if atlas.atlas_count == 1 and atlas.width <= size and atlas.height <= size:
                break
            fill *= 0.88
        else:
            raise RuntimeError(f"{name}: her skin did not go on one sheet")

        uv = np.full((len(P), 2), np.nan, dtype=np.float32)
        laid = np.zeros(len(T), dtype=bool)
        corners = T.copy()
        extra_from, extra_uv = [], []
        # (the sheet's first corner is left plain, for what lies nowhere on it)
        edge = 8 / size
        scale = np.array([atlas.width, atlas.height], dtype=np.float32) / size * (1 - edge)
        for k, (copies, shown) in enumerate(meshes):
            back, faces, places = atlas[k]
            places = places * scale + edge
            base = copies[0][3][shown]
            seen_first = np.unique(back, return_index=True)  # (each of the shape's own points, and its first laid one)
            more = np.setdiff1d(np.arange(len(back)), seen_first[1])
            assert (back[faces] == base).all()
            for _, tris, pts, _ in copies:
                uv[pts[seen_first[0]]] = places[seen_first[1]]
                number = np.empty(len(back), dtype=np.int64)
                number[seen_first[1]] = pts[seen_first[0]]
                number[more] = len(P) + len(extra_from) + np.arange(len(more))
                extra_from.extend(pts[back[more]].tolist())
                extra_uv.extend(places[more].tolist())
                corners[tris[shown]] = number[faces]
                laid[tris[shown]] = True
        # (what is never seen lies nowhere: the sheet is not read there)
        uv = np.concatenate([uv, np.array(extra_uv, dtype=np.float32).reshape(-1, 2)])
        lay = np.nan_to_num(uv, nan=-1.0)[corners].reshape(-1, 6).astype(np.float32)
        lay[~laid] = -1.0
        lay.tofile(lay_at)
        subprocess.run([BAKE, "sheet", raw, lay_at, str(size), sheet_at], check=True)
        sheet = np.fromfile(sheet_at, dtype=np.uint8).reshape(size, size, 4)

    os.makedirs(OUT, exist_ok=True)
    # (the last bits of each are grain: without them the file is a third the size and BC7 keeps little more anyway)
    sheet[:5, :5] = (0, 255, 0, 0)
    sheet = np.minimum(255, (sheet.astype(np.int32) + 4) // 8 * 8).astype(np.uint8)
    # (never quite nothing in the alpha: a picture's importer may fill in the colours it finds under a clear spot)
    sheet[..., 3] = np.maximum(sheet[..., 3], 8)
    Image.fromarray(sheet, "RGBA").save(os.path.join(OUT, f"T_Armour_{name}.png"))
    place = np.where(np.isnan(uv), 65535, np.clip(np.rint(np.nan_to_num(uv) * 65534.0), 0, 65534)).astype(np.uint16)
    changed = np.nonzero(corners.reshape(-1) != T.reshape(-1))[0].astype(np.uint32)
    with open(os.path.join(OUT, name + ".skin"), "wb") as f:
        f.write(b"TCSKIN1\0")
        f.write(np.array([len(P), len(T), len(extra_from), len(changed), fnv(T.reshape(-1)), size], dtype=np.uint32).tobytes())
        f.write(np.array(extra_from, dtype=np.uint32).tobytes())
        f.write(place.tobytes())
        f.write(changed.tobytes())
        f.write(corners.reshape(-1)[changed].astype(np.uint32).tobytes())
    return f"{name}: {area:.0f} square metres seen, {1000 * np.sqrt(area / (size * size * fill)):.1f} mm a spot, {atlas.chart_count} pieces, {len(extra_from)} points more on {len(P)}"


def main():
    names = sys.argv[1:]
    if not names:
        for f in sorted(os.listdir(BATTLE)):
            if f.endswith(".json"):
                with open(os.path.join(BATTLE, f)) as t:
                    if json.load(t).get("kind") in KINDS:
                        names.append(f[:-5])
    with concurrent.futures.ProcessPoolExecutor(max_workers=min(3, len(names))) as crew:
        for line in crew.map(one, names):
            print(line, flush=True)


if __name__ == "__main__":
    main()
