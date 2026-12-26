#!/usr/bin/env python3
"""
The finer ships (22 December 2026) from the battle modeller's files into the game: Content/Models/Ships/Fine.

    python3 Tools/ship_fine_in.py <out folder> <model.json or model.json.gz> [more models]

Each model (tools/battle-models/shipfine.py's finished form: near, mid and far meshes, each point its paint, wear, soot,
salt, shade and part) becomes
  <Name>.json              her paints, her sockets and her turrets, no mesh: read once a battle, a few kilobytes;
  <Name>.near.shp          one form's mesh, packed (below), a tenth of the numbers written out;
  <Name>.mid.shp
  <Name>.far.shp

A .shp is the four letters "SHP1", the length of what follows once unpacked (uint32, little-endian), then zlib. Unpacked
(Battle/ShipFineCore reads it, Tools/ship_fine/fine_core_test.cpp holds the two to each other):
  uint32 points, uint32 triangles, uint32 groups, 6 floats: the box's least x, y, z and its size x, y, z (metres);
  points x uint16 for x, then for y, then for z: shares of the box in 65535ths, each less the one before it (wrapping);
  points x int8 for the facing's x, then y, then z, in 127ths, each less the one before it (wrapping);
  points x uint8 for paint, wear, soot, salt, shade (255ths), group;
  triangles x 3 corners, each as a varint of (highest corner seen yet, plus one, less this corner).
Her paint is cut clean along her waterline and her boat bays are shut on the way in (ship_paint_lines.py, which also does it to ships already here).
Groups: 0 her hull; for turret K (her turrets in the .json's order) 1 + 2K its house and all that rides on it, and
2 + 2K its guns, which rise and run back together.
"""
import gzip
import json
import os
import struct
import sys
import zlib

import numpy as np

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..", "tools", "battle-models"))
import ship_paint_lines  # noqa: E402  (the clean edges between her hull's paint, the black band at her waterline and the red under it)
import turnout  # noqa: E402  (whether her hull's plates all look outward: the game draws a plate from its face only)

FORMS = ("near", "mid", "far")


def read(path):
    with (gzip.open(path, "rt") if path.endswith(".gz") else open(path)) as f:
        return json.load(f)


def turrets_of(model):
    """Her turrets in the file's order, and each part's group."""
    parts = model["parts"]
    names = [p["name"] for p in parts]
    muzzles = {}
    for s in model["sockets"]:
        if s["name"].startswith("muzzle.turret."):
            muzzles.setdefault(s["name"][len("muzzle."):].rsplit(".", 1)[0], []).append(s["at"])
    group = [0] * len(parts)
    out = []
    for i, name in enumerate(names):
        if not name.startswith("turret.") or ".gun." in name:
            continue
        guns = [j for j, n in enumerate(names) if n.startswith(name + ".gun.")]
        if not guns or name not in muzzles:
            print("  %s has no gun or no muzzle: left on the hull" % name)
            continue
        first = parts[guns[0]]
        for j in guns[1:]:
            a, b = first["pivot"], parts[j]["pivot"]
            if abs(a[0] - b[0]) > 0.02 or abs(a[2] - b[2]) > 0.02:
                print("  %s: her guns do not rise about one line (%s, %s)" % (name, a, b))
        k = len(out)
        group[i] = 1 + 2 * k
        for j in guns:
            group[j] = 2 + 2 * k
        pivot = [first["pivot"][0], parts[i]["pivot"][1], first["pivot"][2]]
        rest = float(np.degrees(np.arctan2(muzzles[name][0][1] - first["pivot"][1], muzzles[name][0][0] - first["pivot"][0])))
        if abs(rest) < 1.0:
            rest = 0.0
        elif abs(abs(rest) - 180.0) < 1.0:
            rest = 180.0
        out.append({
            "name": name, "pivot": parts[i]["pivot"], "axis": parts[i].get("axis", [0, 0, 1]), "limits": parts[i].get("limits", [-140, 140]),
            "guns": {"pivot": pivot, "axis": first.get("axis", [0, -1, 0]), "limits": first.get("limits", [-3, 40]),
                     "slide": first.get("slide", [-1, 0, 0]), "back": float(first.get("slide_limits", [0, 0])[1])},
            "rest": rest, "muzzles": muzzles[name]})
    # (what rides on a turret, a tub or a rangefinder on her roof, goes round with it)
    for i, p in enumerate(parts):
        at = i
        while group[at] == 0 and parts[at].get("parent", -1) >= 0:
            at = parts[at]["parent"]
        if group[i] == 0:
            group[i] = group[at]
    return out, np.array(group, np.uint8)


def varints(values):
    """Unsigned numbers, seven bits a byte, the low ones first."""
    values = np.asarray(values, np.uint64)
    out = np.zeros((len(values), 5), np.uint8)
    keep = np.zeros((len(values), 5), bool)
    left = values.copy()
    live = np.ones(len(values), bool)
    for b in range(5):
        keep[:, b] = live
        low = (left & np.uint64(127)).astype(np.uint8)
        left = left >> np.uint64(7)
        more = live & (left > 0)
        out[:, b] = low | np.where(more, 128, 0).astype(np.uint8)
        live = more
    return out[keep].tobytes()


def pack(mesh, group_of_part, lines=None):
    """A form's file; lines: her paint lines (ship_paint_lines.lines_of), and the paint is cut clean along them."""
    points = np.array(mesh["points"], np.float64).reshape(-1, 3)
    facings = np.array(mesh["facings"], np.float64).reshape(-1, 3)
    n = len(points)
    facings /= np.maximum(np.linalg.norm(facings, axis=1, keepdims=True), 1e-9)
    tris = np.array(mesh["triangles"], np.int64).reshape(-1, 3)
    part = np.array(mesh["part"], np.int64)
    group = group_of_part[part]
    # (a triangle whose corners ride on different groups stays with the hull: its corners are copied to it)
    g = group[tris]
    torn = ~((g[:, 0] == g[:, 1]) & (g[:, 1] == g[:, 2]))
    least, size = points.min(0), np.maximum(points.max(0) - points.min(0), 1e-6)
    q = np.rint((points - least) / size * 65535.0).astype(np.int64)
    f = np.rint(facings * 127.0).astype(np.int64)

    def byte(name, top=255):
        v = np.array(mesh[name], np.float64) if name in mesh else np.zeros(n)
        return np.clip(np.rint(v), 0, top).astype(np.int64)
    shade = np.clip(np.rint(np.array(mesh["shade"], np.float64) * 255.0), 0, 255).astype(np.int64) if "shade" in mesh else np.full(n, 255)
    rows = np.column_stack([q, f, byte("paints"), byte("wear", 100), byte("soot", 100), byte("salt", 100), shade, group.astype(np.int64)])
    corners = rows[tris.reshape(-1)]
    if torn.any():
        corners = corners.reshape(-1, 3, rows.shape[1])
        corners[torn, :, -1] = 0
        corners = corners.reshape(-1, rows.shape[1])
    # (no triangle that has shrunk to a line in the packing)
    a, b, c = (corners[k::3, :3] for k in range(3))
    flat = np.all(a == b, 1) | np.all(b == c, 1) | np.all(a == c, 1)
    corners = corners.reshape(-1, 3, rows.shape[1])[~flat]
    order = np.argsort(corners[:, 0, -1], kind="stable")  # (group by group; within one, the file's own order)
    corners = corners[order]
    if lines is not None:
        corners = ship_paint_lines.cut(corners, lines, least, size)[0]
        ship_paint_lines.shut(corners, lines["names"], least, size)
    data, m, tall = seal(corners, least, size)
    return data, m, tall, int(flat.sum()), int(torn.sum()), n


def seal(corners, least, size):
    """The file's bytes, its points and its triangles: corners is triangles x 3 x 12 whole numbers (place, facing, paint,
    wear, soot, salt, shade, group), the groups in turn; least and size are the box."""
    corners = corners.reshape(-1, corners.shape[-1])
    # one point for each different corner, numbered as it is first met
    as_bytes = np.ascontiguousarray(corners).view(np.dtype((np.void, corners.dtype.itemsize * corners.shape[1]))).ravel()
    _, first, back = np.unique(as_bytes, return_index=True, return_inverse=True)
    rank = np.empty(len(first), np.int64)
    rank[np.argsort(first, kind="stable")] = np.arange(len(first))
    index = rank[back.ravel()]
    kept = corners[np.sort(first)]
    high = np.maximum.accumulate(index)
    before = np.concatenate([[-1], high[:-1]])
    codes = before + 1 - index
    assert codes.min() >= 0
    m = len(kept)
    raw = [struct.pack("<3I6f", m, len(index) // 3, int(kept[:, -1].max()) + 1, *least, *size)]
    for k in range(3):
        raw.append(np.diff(kept[:, k], prepend=0).astype(np.uint16).astype("<u2").tobytes())
    for k in range(3, 6):
        raw.append(np.diff(kept[:, k], prepend=0).astype(np.uint8).tobytes())
    for k in range(6, 12):
        raw.append(kept[:, k].astype(np.uint8).tobytes())
    raw.append(varints(codes))
    raw = b"".join(raw)
    return b"SHP1" + struct.pack("<I", len(raw)) + zlib.compress(raw, 9), m, len(index) // 3


def main(out, paths):
    os.makedirs(out, exist_ok=True)
    total = 0
    for path in paths:
        name = os.path.basename(path).split(".")[0]
        model = read(path)
        if model.get("kind") != "ship":
            sys.exit("%s is not a ship" % path)
        print(name)
        for form in FORMS:
            plates, area = turnout.mend(model[form], model["paint_names"], model["length"], look=True)
            if plates:
                sys.exit("%s, %s: %d plates of her hull (%.1f square metres) look inward: tools/battle-models/turnout.py" % (name, form, plates, area))
        turrets, group = turrets_of(model)
        head = {"name": model["name"], "about": model.get("about", ""), "kind": "ship"}
        for k in ("length", "beam", "draught", "waterline", "rust"):
            if k in model:
                head[k] = model[k]
        head["colours"], head["paint_names"] = model["colours"], model["paint_names"]
        head["turrets"] = turrets
        head["sockets"] = [{k: s[k] for k in ("name", "at", "facing") if k in s} for s in model["sockets"]]
        head["forms"] = {}
        lines = ship_paint_lines.lines_of(pack(model["near"], group)[0], model["paint_names"])
        for form in FORMS:
            data, points, tris, flat, torn, was = pack(model[form], group, lines)
            with open(os.path.join(out, "%s.%s.shp" % (name, form)), "wb") as f:
                f.write(data)
            head["forms"][form] = {"points": points, "triangles": tris}
            total += len(data)
            print("  %-4s %7d points (%d in the file), %7d triangles, %d flat and %d torn, %5.2f MB" % (form, points, was, tris, flat, torn, len(data) / 1e6))
        with open(os.path.join(out, name + ".json"), "w") as f:
            json.dump(head, f, separators=(",", ":"))
            f.write("\n")
        print("  %d turrets: %s" % (len(turrets), " ".join(t["name"][7:] + ("%+d" % t["rest"] if t["rest"] else "") for t in turrets)))
    print("%.1f MB in all" % (total / 1e6))


if __name__ == "__main__":
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    main(sys.argv[1], sys.argv[2:])
