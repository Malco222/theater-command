#!/usr/bin/env python3
"""Clean paint lines at a ship's waterline (26 December 2026; Content/Models/Ships/Fine, all three forms of every ship).

A hull has her own paint above, a black band along the waterline (the boot topping) and red under it. The modeller gives
one paint to each plate by the middle of the plate. Amidships the plates' edges run level and so do the lines; toward bow
and stern the rows of plates climb and dive, and there the edge of the red stepped up and down by a metre and more. Nobody
sees that on a ship that floats. It stands in full view when she rears up or rolls over to sink, which the camera films to
the end.

This cuts every hull plate that crosses one of the two lines along that line and paints the pieces: above the upper line
her hull's paint, between them the black, below the lower one the red. The shape, the light and the dirt stay as they are.
The lines are read off the ship herself: where most of the edge between two paints runs in her near form.

A cut plate is more points, and the points are numbered as they are first met, so the files that count a ship's points or
name a sailor's or a gun's by number are put right with her: Ships/Crew, Ships/Mounts, Ships/Stations, Data/SeaRush.json
and Data/SeaAboard.json.
A ship whose lines are clean already is not touched, so it can be run again at any time. ship_fine_in.py cuts a new ship
as it packs her.

It also shuts the boat bays in a hull's side (the Yamato's, 25 m long and 3 m high on each quarter). The modeller laid them
on her side as flat sheets in the darkest steel, and once the sea lit a ship's shadow side they stood there as pure black
boxes. In battle such a bay is shut: the sheets take the paint of her plates' seams, a shade darker than her side. No point
moves.

Usage: Tools/ship_paint_lines.py [--check] [name ...]      (--check: only says what it would do; no name: every ship)
"""
import glob
import json
import os
import re
import struct
import sys
import zlib

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
CONTENT = os.path.join(HERE, "..", "Content")
SHIPS = os.path.join(CONTENT, "Models", "Ships")
FORMS = ("near", "mid", "far")
# a corner: place (3), facing (3), paint, wear, soot, salt, shade, group
PAINT, GROUP, WIDE = 6, 11, 12
# metres: a plate that reaches less than this over a line is left whole
LEAST_CUT = 0.01
# metres: a plate in the hull's paint that dips less than this under the upper line is the lower edge of a belt, not her side
BELT = 0.3
# square metres: a flat sheet of bare steel this large on a hull's side is a boat bay (the next largest anywhere is under 9)
BAY = 30.0


def unpack(data):
    """A .shp file: its corners (triangles x 3 x 12 whole numbers), its triangles' point numbers, the box's least and size."""
    if data[:4] != b"SHP1":
        raise SystemExit("not a ship's mesh")
    raw = zlib.decompress(data[8:])
    n, triangles, _ = struct.unpack("<3I", raw[:12])
    box = np.frombuffer(raw[12:36], "<f4").astype(np.float64)
    points = np.zeros((n, WIDE), np.int64)
    at = 36
    for k in range(3):
        points[:, k] = np.cumsum(np.frombuffer(raw[at:at + 2 * n], "<u2").astype(np.int64)) % 65536
        at += 2 * n
    for k in range(3, 6):
        points[:, k] = (np.cumsum(np.frombuffer(raw[at:at + n], np.uint8).astype(np.int64)) + 128) % 256 - 128
        at += n
    for k in range(6, WIDE):
        points[:, k] = np.frombuffer(raw[at:at + n], np.uint8)
        at += n
    left = np.frombuffer(raw[at:], np.uint8).astype(np.int64)
    last = np.flatnonzero(left < 128)
    first = np.concatenate([[0], last[:-1] + 1])
    codes = np.zeros(len(last), np.int64)
    for b in range(5):
        more = first + b <= last
        codes[more] |= (left[first[more] + b] & 127) << (7 * b)
    if len(codes) != 3 * triangles:
        raise SystemExit("a ship's mesh with corners missing")
    index = np.zeros(len(codes), np.int64)
    high = -1
    for k, code in enumerate(codes.tolist()):
        index[k] = high + 1 - code
        if code == 0:
            high += 1
    index = index.reshape(-1, 3)
    return points[index], index, box[:3], box[3:]


def lines_of(data, paint_names):
    """The paints and the heights of the two lines: {"hull", "boot", "antifoul": their numbers; "low", "high": metres; "names":
    all her paints}, or None for a ship without the three paints. A line is where half of the length of the edge between its
    two paints lies lower and half higher, to the nearest five centimetres."""
    names = list(paint_names)
    if any(name not in names for name in ("hull", "boot", "antifoul")):
        return None
    out = {name: names.index(name) for name in ("hull", "boot", "antifoul")}
    corners, _, least, size = unpack(data)
    low = edge_height(corners, out["boot"], out["antifoul"], least, size)
    high = edge_height(corners, out["hull"], out["boot"], least, size)
    if low is None or high is None or high - low < 0.2:
        return None
    out["low"], out["high"], out["names"] = low, high, names
    return out


def edge_height(corners, one, other, least, size):
    def edges(paint):
        place = corners[(corners[:, 0, PAINT] == paint) & (corners[:, 0, GROUP] == 0)][:, :, :3]
        ends = np.concatenate([place[:, [0, 1]], place[:, [1, 2]], place[:, [2, 0]]])
        turned = [k for k in range(len(ends)) if tuple(ends[k, 0]) > tuple(ends[k, 1])]
        ends[turned] = ends[turned][:, ::-1]
        return {row.tobytes(): row for row in ends}
    mine, theirs = edges(one), edges(other)
    shared = [row for key, row in mine.items() if key in theirs]
    if not shared:
        return None
    metres = np.array(shared) / 65535.0 * size + least
    long, height = np.linalg.norm(metres[:, 0] - metres[:, 1], axis=1), metres[:, :, 2].mean(1)
    order = np.argsort(height, kind="stable")
    half = np.searchsorted(np.cumsum(long[order]), 0.5 * long.sum())
    return float(np.round(height[order[half]] * 20.0) / 20.0) + 0.0


def between(a, b, level):
    """The corner where the side from a to b passes the level. The same place whichever plate asks: the ends are taken in
    the order of their places."""
    if tuple(a[:3]) > tuple(b[:3]):
        a, b = b, a
    share = (level - a[2]) / float(b[2] - a[2])
    out = np.rint(a + (b - a) * share).astype(np.int64)
    out[2] = level
    facing = a[3:6] + (b[3:6] - a[3:6]) * share
    long = float(np.linalg.norm(facing))
    if long > 1e-6:
        out[3:6] = np.rint(facing / long * 127.0).astype(np.int64)
    return out


def halves(plate, level, slack):
    """A plate cut along a level: its pieces, each wound as the plate is. One that hardly reaches over is left whole."""
    over = plate[:, 2] - level
    if over.max() <= slack or over.min() >= -slack:
        return [plate]
    ring = []
    for k in range(3):
        a, b = plate[k], plate[(k + 1) % 3]
        ring.append(a)
        if (a[2] - level) * (b[2] - level) < 0:
            ring.append(between(a, b, level))
    out = []
    for side in (1, -1):
        part = [c for c in ring if (c[2] - level) * side >= 0]
        out += [np.array([part[0], part[k], part[k + 1]]) for k in range(1, len(part) - 1)]
    return [p for p in out if not (np.array_equal(p[0, :3], p[1, :3]) or np.array_equal(p[1, :3], p[2, :3]) or np.array_equal(p[0, :3], p[2, :3]))]


def cut(corners, lines, least, size):
    """The corners with the paint cut clean; for each of these plates the number of the old one it is (-1: cut or painted);
    and how many plates were cut and how many only painted over."""
    grid = 65535.0 / size[2]
    low, high = (int(round((lines[k] - least[2]) * grid)) for k in ("low", "high"))
    slack, belt = LEAST_CUT * grid, BELT * grid
    paint, up = corners[:, 0, PAINT], corners[:, :, 2]
    mine = corners[:, 0, GROUP] == 0
    red, black, hull = (mine & (paint == lines[k]) for k in ("antifoul", "boot", "hull"))
    wrong = (red & (up.max(1) > low + slack)) | (black & ((up.min(1) < low - slack) | (up.max(1) > high + slack)))
    # (her side's own plates that hang down over the band; not what is painted like it and lies wholly lower, a submarine's planes)
    wrong |= hull & (up.min(1) < high - belt) & (up.max(1) > high + slack)
    pieces, source, cuts, painted, last = [], [], 0, 0, 0
    for k in np.flatnonzero(wrong):
        pieces.append(corners[last:k])
        source += range(last, k)
        last = k + 1
        parts = [p for whole in halves(corners[k], low, slack) for p in halves(whole, high, slack)]
        for p in parts:
            middle = p[:, 2].mean()
            p[:, PAINT] = lines["antifoul"] if middle < low else lines["boot"] if middle < high else lines["hull"]
        cuts, painted = cuts + (len(parts) > 1), painted + (len(parts) == 1)
        pieces.append(np.array(parts))
        source += [-1] * len(parts)
    pieces.append(corners[last:])
    source += range(last, len(corners))
    return np.concatenate(pieces), np.array(source), cuts, painted


def shut(corners, names, least, size):
    """Paints the boat bays in her side as her plates' seams are; how many plates that were (0: she has none, or they are shut)."""
    if "steel" not in names or "seam" not in names:
        return 0
    steel = np.flatnonzero((corners[:, 0, PAINT] == names.index("steel")) & (corners[:, 0, GROUP] == 0))
    place = corners[steel][:, :, :3] / 65535.0 * size + least
    out = np.cross(place[:, 1] - place[:, 0], place[:, 2] - place[:, 0]) / 2.0
    side = np.abs(out[:, 1]) > 0.7 * np.linalg.norm(out, axis=1)
    steel, out = steel[side], out[side]
    if not len(steel):
        return 0
    # (the sheets: plates that share a corner's place are one)
    _, spot = np.unique(corners[steel][:, :, :3].reshape(-1, 3), axis=0, return_inverse=True)
    spot = spot.reshape(-1, 3)
    sheet = np.arange(spot.max() + 1)
    while True:
        least_of, new = sheet[spot].min(1), sheet.copy()
        for k in range(3):
            np.minimum.at(new, spot[:, k], least_of)
        if np.array_equal(new, sheet):
            break
        sheet = new
    large = np.bincount(sheet[spot[:, 0]], np.linalg.norm(out, axis=1))[sheet[spot[:, 0]]] > BAY
    corners[steel[large], :, PAINT] = names.index("seam")
    return int(large.sum())


def run_of(new_number, first, many, what):
    """Where a run of points went (a sailor's, a gun's: all of them on plates of their own, so they stay together)."""
    now = new_number[first:first + many]
    if len(now) != many or now.min() < 0 or not np.array_equal(now, np.arange(now[0], now[0] + many)):
        raise SystemExit("%s: points %d and the %d after it do not lie together any more" % (what, first, many - 1))
    return int(now[0])


def write(path, text):
    with open(path, "w") as f:
        f.write(text)


def renumber(path, keys, new_number, old_points, points):
    """A file's runs of points (lists of [first, many] under the names in keys) and its count of them, the rest as it was."""
    with open(path) as f:
        text = f.read()
    run = r"\[(\d+), ?(\d+)\]"

    def turned(was):
        return re.sub(run, lambda one: one.group(0).replace(one.group(1), str(run_of(new_number, int(one.group(1)), int(one.group(2)), path)), 1), was.group(0))
    text = re.sub(r'"(?:%s)": ?(?:%s|\[(?:%s(?:, ?)?)*\])' % ("|".join(keys), run, run), turned, text)
    count = re.compile(r'("near(?:_points)?": ?)%d\b' % old_points)
    if len(count.findall(text)) != 1:
        raise SystemExit("%s is not this near form's" % path)
    write(path, count.sub(lambda was: was.group(1) + str(points), text))


def one_place(path, old, new):
    with open(path) as f:
        text = f.read()
    if text.count(old) != 1:
        raise SystemExit("%s: %r stands there %d times" % (path, old, text.count(old)))
    write(path, text.replace(old, new))


def mend(name, look):
    import ship_fine_in  # (it uses this file too)
    fine = os.path.join(SHIPS, "Fine", name)
    with open(fine + ".json") as f:
        head = json.load(f)
    data = {}
    for form in FORMS:
        with open("%s.%s.shp" % (fine, form), "rb") as f:
            data[form] = f.read()
    lines = lines_of(data["near"], head["paint_names"])
    if lines is None:
        print("%-16s no such lines" % name)
        return
    told, new = [], {}
    for form in FORMS:
        corners, index, least, size = unpack(data[form])
        after, source, cuts, painted = cut(corners, lines, least, size)
        bays = shut(after, head["paint_names"], least, size)
        told.append("%s %d cut, %d painted%s" % (form, cuts, painted, ", %d of a boat bay shut" % bays if bays else ""))
        if cuts or painted or bays:
            new[form] = (ship_fine_in.seal(after, least, size), index, source)
    print("%-16s red under %.2f m, black under %.2f m: %s" % (name, lines["low"], lines["high"], "; ".join(told)))
    if look or not new:
        return
    if "near" in new:
        (packed, points, _), index, source = new["near"]
        old_points = head["forms"]["near"]["points"]
        new_number = np.full(old_points, -1, np.int64)
        kept = source >= 0
        new_number[index[source[kept]]] = unpack(packed)[1][kept]
        renumber(os.path.join(SHIPS, "Crew", name + ".json"), ["points"], new_number, old_points, points)
        renumber(os.path.join(SHIPS, "Mounts", name + ".json"), ["turns", "lifts"], new_number, old_points, points)
        renumber(os.path.join(SHIPS, "Stations", name + ".json"), ["points"], new_number, old_points, points)
        for path in (os.path.join(CONTENT, "Data", "SeaRush.json"), os.path.join(CONTENT, "Data", "SeaAboard.json")):
            with open(path) as f:
                hers = '"%s": {"near_points": %d,' % (name, old_points)
                if hers not in f.read():
                    print("  not in %s" % os.path.basename(path))
                    continue
            one_place(path, hers, hers.replace(" %d," % old_points, " %d," % points))
    for form, ((packed, points, triangles), _, _) in new.items():
        with open("%s.%s.shp" % (fine, form), "wb") as f:
            f.write(packed)
        head["forms"][form] = {"points": points, "triangles": triangles}
    write(fine + ".json", json.dumps(head, separators=(",", ":")) + "\n")


def main(words):
    look = "--check" in words
    names = [w for w in words if not w.startswith("--")] or sorted(os.path.basename(p)[:-5] for p in glob.glob(os.path.join(SHIPS, "Fine", "*.json")))
    for name in names:
        mend(name, look)


if __name__ == "__main__":
    main(sys.argv[1:])
