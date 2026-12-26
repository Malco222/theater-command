#!/usr/bin/env python3
"""Lays every battle vehicle's far, plain shape out flat and tells its sheet what her near shape is like there (release 2,
the row "farworn"; Battle/LandFarSkin.h).

For each model of Content/Models/Battle that has a near sheet (unwrap.py) it writes Content/Models/Battle/Skin/<Name>.far:
"TCFAR1", two empty bytes, how long the rest is unpacked (32 bits), then packed (zlib):
  how long the layout is (32 bits), and the layout itself, as a .skin's but for the far mesh;
  how wide the sheet is (32 bits), and its spots, one number after the other (armour_far.cpp says what the eleven are).

The models' own files and the near sheets are not touched. After a model's file or her near sheet changed: run it again.
Usage: far.py [Name ...]     (needs numpy, Pillow and xatlas; TC_BAKE names the built armour_bake, TC_FAR the built
armour_far, TC_OUT another folder)
"""
import concurrent.futures
import json
import os
import re
import struct
import subprocess
import sys
import tempfile
import zlib

import numpy as np

from unwrap import BAKE, BATTLE, classes, fnv

SKIN = os.path.join(BATTLE, "Skin")
OUT = os.environ.get("TC_OUT", SKIN)
FAR = os.environ.get("TC_FAR", os.path.join(tempfile.gettempdir(), "armour_far"))
NUMBERS = 11
SPOT = 0.03  # metres a spot: a tank 140 m off, through the battles' usual lens, is drawn at about 0.03 to 0.09
COARSE = 0.042  # (and none is laid coarser than this, unless its sheet would be wider than the next)
MOST = 512


def owners(parts):
    """The moving part each part goes with (LandKit's Load: the fixed parts under it, a track's links in the track)."""
    out = []
    for i, p in enumerate(parts):
        up = p.get("parent", -1)
        up = -1 if up is None else up
        link = re.fullmatch(r"track_[lr]\.\d+", p["name"]) is not None
        moves = p.get("kind") in ("root", "turn", "spin", "slide", "free")
        if link and up >= 0:
            out.append(up)
        elif not moves and p["name"] not in ("track_l", "track_r") and up >= 0:
            out.append(out[up])
        else:
            out.append(i)
    return np.array(out, dtype=np.uint16)


def mesh(level):
    """A level's points, facings, triangles, parts and the four numbers of paint a point that armour_far wants."""
    n = len(level["paints"])
    lists = [np.array(level.get(k) or [0] * n, dtype=np.float32) for k in ("paints", "blend", "blend2", "soot")]
    return (np.array(level["points"], dtype=np.float32).reshape(-1, 3), np.array(level["facings"], dtype=np.float32).reshape(-1, 3),
            np.array(level["triangles"], dtype=np.uint32).reshape(-1, 3), np.array(level["part"], dtype=np.int32),
            np.clip(np.rint(np.stack(lists, axis=1)), 0, 255).astype(np.uint8))


def near_places(name, triangles):
    """Where each corner of the near mesh lies on her near sheet, six numbers a triangle (-1 for one never seen)."""
    data = open(os.path.join(SKIN, name + ".skin"), "rb").read()
    points, count, extra, moved, check, _ = struct.unpack_from("<6I", data, 8)
    if data[:8] != b"TCSKIN1\0" or count != len(triangles) or check != fnv(triangles.reshape(-1)):
        raise RuntimeError(f"{name}: her near sheet is of another mesh (run unwrap.py {name} first)")
    at = 32 + extra * 4
    spot = np.frombuffer(data, dtype=np.uint16, count=(points + extra) * 2, offset=at).reshape(-1, 2)
    at += (points + extra) * 4
    corner = np.frombuffer(data, dtype=np.uint32, count=moved, offset=at)
    to = np.frombuffer(data, dtype=np.uint32, count=moved, offset=at + moved * 4)
    corners = triangles.reshape(-1).copy()
    corners[corner] = to
    uv = spot[corners].astype(np.float32) / 65534.0
    uv[(spot[corners] == 65535).any(axis=1)] = -1.0
    uv = uv.reshape(-1, 6)
    uv[(uv < 0).any(axis=1)] = -1.0
    return uv


def raw(path, points, facings, triangles, moves, shade, uv, paint):
    with open(path, "wb") as f:
        f.write(struct.pack("<2I", len(points), len(triangles)))
        f.write(points.tobytes() + facings.tobytes() + triangles.tobytes())
        f.write(moves.astype(np.uint16).tobytes() + shade.astype(np.uint16).tobytes())
        f.write(uv.astype(np.float32).tobytes() + paint.tobytes())


def one(name):
    import xatlas
    from PIL import Image

    model = json.load(open(os.path.join(BATTLE, name + ".json")))
    parts = model["parts"]
    own, shade = owners(parts), classes(model)
    # (the far mesh numbers its parts without the track links)
    whole = np.array([i for i, p in enumerate(parts) if re.fullmatch(r"track_[lr]\.\d+", p["name"]) is None], dtype=np.int32)
    P, N, T, part, paint = mesh(model["far"])
    part = whole[part]
    Pn, Nn, Tn, part_n, paint_n = mesh(model["near"])
    tri_part = part[T[:, 0]]

    # The shapes met again on her (road wheels) share one place, as on the near sheet.
    groups = {}
    order = np.argsort(tri_part, kind="stable")
    for p in np.unique(tri_part):
        tris = order[tri_part[order] == p]
        pts = np.unique(T[tris])
        local = np.searchsorted(pts, T[tris])
        middle = P[pts] - np.array(parts[p]["pivot"], dtype=np.float32)
        key = (local.tobytes(), paint[pts].tobytes(), np.rint(middle * 500).astype(np.int32).tobytes(), int(shade[p]) if shade[p] < 0x8000 else 0x8000)
        groups.setdefault(key if shade[p] >= 0x8000 else (int(p),), []).append((int(p), tris, pts, local))

    with tempfile.TemporaryDirectory() as box:
        asks, seen_at, far_at, near_at, sheet_at, out_at = (os.path.join(box, f) for f in ("asks.raw", "seen.bin", "far.raw", "near.raw", "sheet.rgba", "out.bin"))
        with open(asks, "wb") as f:
            f.write(struct.pack("<2I", len(P), len(T)))
            f.write(P.tobytes() + N.tobytes() + T.tobytes())
            f.write(shade[tri_part].tobytes())
            f.write(np.repeat(np.arange(len(T), dtype=np.uint32)[:, None], 6, axis=1).tobytes())
        subprocess.run([BAKE, "seen", asks, seen_at], check=True)
        seen = np.fromfile(seen_at, dtype=np.uint8).astype(bool)

        meshes, area = [], 0.0
        atlas = xatlas.Atlas()
        for copies in groups.values():
            _, tris, pts, local = copies[0]
            shown = np.zeros(len(tris), dtype=bool)
            for _, other, _, _ in copies:
                shown |= seen[other]
            q = P[pts]
            big = np.linalg.norm(np.cross(q[local[:, 1]] - q[local[:, 0]], q[local[:, 2]] - q[local[:, 0]]), axis=1) / 2
            shown &= big > 1e-7
            if not shown.any():
                continue
            area += float(big[shown].sum())
            atlas.add_mesh(q, local[shown].astype(np.uint32), N[pts])
            meshes.append((copies, shown))
        # (big pieces, folded over her edges: her facing is told in her own axes, so a piece may turn a corner)
        chart, pack = xatlas.ChartOptions(), xatlas.PackOptions()
        chart.max_iterations = 4
        chart.normal_deviation_weight = 1.0
        chart.normal_seam_weight = 0.2
        chart.max_cost = 4.0
        pack.padding = 2
        pack.bilinear = True
        pack.create_image = False
        size = int(np.clip(np.ceil(np.sqrt(area / 0.62) / SPOT / 64) * 64, 128, MOST))
        done = False
        while not done:
            # (a small thing of many pieces loses much to the room between them: a wider sheet, once its spots get coarse)
            pack.resolution = size
            fill = 0.85
            least = min(0.8, area / (size * COARSE) ** 2) if size < MOST else 0.05
            while fill > least and not done:
                pack.texels_per_unit = float(np.sqrt(size * size * fill / area))
                atlas.generate(chart, pack)
                done = atlas.atlas_count == 1 and atlas.width <= size and atlas.height <= size
                fill = fill if done else fill * 0.93
            if not done:
                if size == MOST:
                    raise RuntimeError(f"{name}: her far skin did not go on one sheet")
                size += 64

        uv = np.full((len(P), 2), np.nan, dtype=np.float32)
        laid = np.zeros(len(T), dtype=bool)
        corners = T.copy()
        extra_from, extra_uv = [], []
        scale = np.array([atlas.width, atlas.height], dtype=np.float32) / size
        for k, (copies, shown) in enumerate(meshes):
            back, faces, places = atlas[k]
            places = places * scale
            base = copies[0][3][shown]
            seen_first = np.unique(back, return_index=True)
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
        uv = np.concatenate([uv, np.array(extra_uv, dtype=np.float32).reshape(-1, 2)])
        lay = np.nan_to_num(uv, nan=-1.0)[corners].reshape(-1, 6).astype(np.float32)
        lay[~laid] = -1.0
        first = lay.copy()
        for copies in groups.values():
            for _, tris, _, _ in copies[1:]:
                first[tris] = -1.0  # (one more of a shape whose first is told already)

        raw(far_at, P, N, T, own[tri_part], shade[tri_part], first, paint)
        tri_near = part_n[Tn[:, 0]]
        raw(near_at, Pn, Nn, Tn, own[tri_near], shade[tri_near], near_places(name, Tn), paint_n)
        sheet = np.array(Image.open(os.path.join(SKIN, f"T_Armour_{name}.png")).convert("RGBA"))
        sheet.tofile(sheet_at)
        told = subprocess.run([FAR, far_at, near_at, sheet_at, str(sheet.shape[0]), str(size), out_at], check=True, capture_output=True, text=True).stdout.strip()
        spots = np.fromfile(out_at, dtype=np.uint8).reshape(-1, NUMBERS)

    # (the last bits of the looks are grain, and pack badly)
    spots = spots.astype(np.int32)
    spots[:, :4] = np.minimum(255, (spots[:, :4] + 4) // 8 * 8)
    spots[:, 4:7] = np.minimum(255, (spots[:, 4:7] + 2) // 4 * 4)
    spots[:, 8:] = np.minimum(100, (spots[:, 8:] + 2) // 5 * 5)
    place = np.where(np.isnan(uv), 65535, np.clip(np.rint(np.nan_to_num(uv) * 65534.0), 0, 65534)).astype(np.uint16)
    changed = np.nonzero(corners.reshape(-1) != T.reshape(-1))[0].astype(np.uint32)
    layout = (b"TCSKIN1\0" + struct.pack("<6I", len(P), len(T), len(extra_from), len(changed), fnv(T.reshape(-1)), size) + np.array(extra_from, dtype=np.uint32).tobytes()
              + place.tobytes() + changed.tobytes() + corners.reshape(-1)[changed].astype(np.uint32).tobytes())
    body = struct.pack("<I", len(layout)) + layout + struct.pack("<I", size) + spots.astype(np.uint8).T.tobytes()
    os.makedirs(OUT, exist_ok=True)
    with open(os.path.join(OUT, name + ".far"), "wb") as f:
        f.write(b"TCFAR1\0\0" + struct.pack("<I", len(body)) + zlib.compress(body, 9))
    size_of = os.path.getsize(os.path.join(OUT, name + ".far"))
    return (f"{name}: {area:.0f} square metres, {1000 * np.sqrt(area / (size * size * fill)):.0f} mm a spot, {atlas.chart_count} pieces, "
            f"{len(extra_from)} points more on {len(P)}, {size_of // 1024} KB; {told}")


def main():
    names = sys.argv[1:] or sorted(f[:-5] for f in os.listdir(SKIN) if f.endswith(".skin"))
    with concurrent.futures.ProcessPoolExecutor(max_workers=min(3, len(names))) as crew:
        for line in crew.map(one, names):
            print(line, flush=True)


if __name__ == "__main__":
    main()
