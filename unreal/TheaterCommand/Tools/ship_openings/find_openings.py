#!/usr/bin/env python3
"""Every ship's real openings, read off the model she is drawn with (the owner, 25 December 2026, of smoke on a ship that
was hit: "Shouldn't smoke be coming out of the windows? It's not just coming out a random side of the ship").

    Tools/ship_openings/find_openings.py [Ship ...]

Reads Content/Models/Ships/Fine/<Ship>.near.shp and .json (Tools/ship_fine_in.py packs them) and writes
Content/Data/Battle/ship-openings.json, which Battle/ShipOpenings reads. The models paint each part with a paint of its own,
so the openings are found by paint and shape: glass is a porthole or a window; a tall narrow piece of door paint a door, and
of black an open doorway; a level one of door paint a hatch; a wide one of door paint, or a stack of seams, a shutter of a
hangar's side; a wide black one a casemate; a great level black one a carrier's lift; and where the sides of a carrier's
hangar end under her flight deck is a hangar's end. What stands behind something else (a gun, a boat) is left out.

A line of the file is one opening, whole numbers: its kind (KINDS' place), x, y, z of its middle in centimetres, the way it
faces in degrees about the ship (from +X toward +Y; 999 straight up), how wide and how high it is in centimetres, and what
the smoke has to climb past: how far her side goes on up above its middle, and how far that stands out over it (a flight
deck, a gun gallery, the flare of her bow), in centimetres too; 0 and 0 where nothing does or it faces ahead or astern. The
frame is the game's (Battle/ShipDecks.h): her bow toward -X, her right hand at -Y, z up from her waterline.
"""
import json
import struct
import sys
import zlib
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parents[2]
SHIPS = ROOT / "Content/Models/Ships/Fine"
OUT = ROOT / "Content/Data/Battle/ship-openings.json"
KINDS = ["window", "door", "casemate", "shutter", "hangar_end", "lift", "hatch"]
LOWEST = 1.1  # metres over the waterline: the sea washes what is lower
CELL = 0.25   # metres: the side picture's cells
HIGHEST, FARTHEST = 16.0, 9.0  # metres: no smoke is led farther up her side, nor farther out round an edge


def read(name):
    """A packed ship, unpacked: points (x toward her bow, y to her right hand), paints and groups a point, corners."""
    packed = (SHIPS / f"{name}.near.shp").read_bytes()
    assert packed[:4] == b"SHP1", name
    raw = zlib.decompress(packed[8:])
    n, tris, _ = struct.unpack("<3I", raw[:12])
    box = np.frombuffer(raw[12:36], "<f4").astype(np.float64)
    at, points = 36, np.zeros((n, 3))
    for k in range(3):
        steps = np.frombuffer(raw[at:at + 2 * n], "<u2").astype(np.int64)
        points[:, k] = np.cumsum(steps) % 65536 / 65535.0 * box[3 + k] + box[k]
        at += 2 * n
    at += 3 * n  # (the facings)
    paints = np.frombuffer(raw[at:at + n], np.uint8)
    groups = np.frombuffer(raw[at + 5 * n:at + 6 * n], np.uint8)
    at += 6 * n
    left = np.frombuffer(raw[at:], np.uint8)
    ends = np.flatnonzero(left < 128)
    starts = np.concatenate([[0], ends[:-1] + 1])
    codes = np.zeros(len(ends), np.int64)
    for b in range(int((ends - starts).max()) + 1):
        live = starts + b <= ends
        codes[live] |= (left[starts[live] + b] & 127).astype(np.int64) << (7 * b)
    before = np.concatenate([[-1], (np.cumsum(codes == 0) - 1)[:-1]])
    corners = (before + 1 - codes).reshape(-1, 3)
    assert len(corners) == tris and corners.min() >= 0 and corners.max() < n, name
    return points, paints, groups, corners, json.loads((SHIPS / f"{name}.json").read_text())


def pieces(points, corners):
    """Which piece each triangle belongs to: triangles that touch (to 2 cm) are one."""
    _, same = np.unique(np.rint(points * 50.0).astype(np.int64), axis=0, return_inverse=True)
    t = same.ravel()[corners]
    label = np.arange(t.max() + 1)
    while True:
        least, new = label[t].min(1), label.copy()
        for k in range(3):
            np.minimum.at(new, t[:, k], least)
        new = new[new]
        if np.array_equal(new, label):
            return label[t[:, 0]]
        label = new


class Side:
    """How far out she stands, cell by cell, seen from one hand."""

    def __init__(self, points, corners, hand):
        a, b, c = (points[corners[:, k]] for k in range(3))
        area = np.linalg.norm(np.cross(b - a, c - a), axis=1) / 2.0
        many = np.minimum(np.ceil(area / CELL ** 2 * 6.0).astype(np.int64), 20000) + 1
        of = np.repeat(np.arange(len(corners)), many)
        dice = np.random.default_rng(1944)
        u, v = np.sqrt(dice.random(len(of))), dice.random(len(of))
        q = a[of] * (1 - u)[:, None] + b[of] * (u * (1 - v))[:, None] + c[of] * (u * v)[:, None]
        self.low, self.hand = q.min(0), hand
        self.cols = int((q[:, 0].max() - self.low[0]) / CELL) + 1
        self.rows = int((q[:, 2].max() - self.low[2]) / CELL) + 1
        self.out = np.full((self.cols, self.rows), -1.0e6)
        np.maximum.at(self.out, self.cell(q[:, 0], q[:, 2]), q[:, 1] * hand)

    def cell(self, x, z):
        return (np.clip(((x - self.low[0]) / CELL).astype(np.int64), 0, self.cols - 1),
                np.clip(((z - self.low[2]) / CELL).astype(np.int64), 0, self.rows - 1))

    def open(self, at, size):
        """Whether most of a piece is what the eye meets first there (a rail or a stanchion before it is let pass)."""
        x = np.linspace(at[0] - 0.4 * size[0], at[0] + 0.4 * size[0], 5)
        z = np.linspace(at[2] - 0.4 * size[2], at[2] + 0.4 * size[2], 5)
        x, z = (g.ravel() for g in np.meshgrid(x, z))
        return np.mean(self.out[self.cell(x, z)] < at[1] * self.hand + 0.5 * size[1] + 0.6) > 0.6

    def above(self, at, size, wide):
        """How far she goes on up above a piece's middle, and how far out over it the farthest of that stands. A deck's edge
        ends it, but not a flight deck over an open gallery."""
        reach = max(0.5 * wide, 0.5)
        cols = self.cell(np.array([at[0] - reach, at[0] + reach]), np.zeros(2))[0]
        first = self.cell(np.zeros(1), np.array([at[2] + 0.5 * size[2]]))[1][0]
        # (half of its breadth has to stand there: a rail or a stay does not count)
        over = np.median(self.out[cols[0]:cols[1] + 1, first:first + int(HIGHEST / CELL)], axis=0) - at[1] * self.hand
        last, out = -1, 0.0
        for row, far in enumerate(over):
            gap = (row - last - 1) * CELL
            if gap > 4.0:
                break
            if far > -0.5 and (gap <= 0.75 or far > 0.3):
                last, out = row, max(out, far)
        return (last + 1) * CELL + 0.5 * size[2], min(out, FARTHEST)


def hangar(sides, beam, lifts):
    """A carrier's hangar: where its sides begin and end under her flight deck, and how high that is."""
    deck = float(np.median([at[2] for at, _ in lifts]))
    solid = np.ones(sides[1].cols, bool)
    for side in sides.values():
        rows = side.cell(np.zeros(2), np.array([deck - 3.6, deck - 2.2]))[1]
        solid &= np.mean(side.out[:, rows[0]:rows[1] + 1] > 0.22 * beam, axis=1) > 0.6
    # (the longest stretch of it: the posts under the ends of the flight deck stand by themselves)
    runs = np.flatnonzero(solid)
    run = max(np.split(runs, np.flatnonzero(np.diff(runs) > 2.0 / CELL) + 1), key=len)
    return deck, run[0] * CELL + sides[1].low[0], (run[-1] + 1) * CELL + sides[1].low[0]


def openings(name):
    points, paints, groups, corners, about = read(name)
    names = about["paint_names"]
    a, b, c = (points[corners[:, k]] for k in range(3))
    cross = np.cross(b - a, c - a)
    area = np.linalg.norm(cross, axis=1) / 2.0
    sides = {hand: Side(points, corners, hand) for hand in (1, -1)}
    paint, hull = paints[corners[:, 0]], groups[corners[:, 0]] == 0
    found, seams, lifts = [], [], []
    carrier = "carrier" in about["name"].lower() or name in ("Akagi", "Kaga", "Essex", "Hiryu", "Soryu", "Shokaku", "Yorktown")
    # (a gun house's plates are seams too)
    ceiling = 1e9
    for what in ("black", "glass", "door", "seam"):
        if what not in names:
            continue
        where = np.flatnonzero((paint == names.index(what)) & hull)
        if not len(where):
            continue
        piece = pieces(points, corners[where])
        order = np.argsort(piece, kind="stable")
        where, piece = where[order], piece[order]
        cuts = np.concatenate([[0], np.flatnonzero(np.diff(piece)) + 1, [len(piece)]])
        for first, last in zip(cuts[:-1], cuts[1:]):
            mine = where[first:last]
            p = points[corners[mine].ravel()]
            low, high = p.min(0), p.max(0)
            at, size = (low + high) / 2.0, high - low
            way = cross[mine].sum(0) / 2.0 / max(area[mine].sum(), 1e-9)
            if way[2] > 0.6 and what == "black" and size[0] > 6.0 and 6.0 < size[1]:
                lifts.append((at, size))
                continue
            if at[2] - size[2] / 2.0 < LOWEST:
                continue
            if what == "door" and size[2] < 0.3 and 0.45 < min(size[:2]) and max(size[:2]) < 2.5:
                found.append(("hatch", at, None, max(size[:2]), min(size[:2])))
                continue
            if what == "seam":
                if 1.4 < size[0] < 6.0 and 0.8 < size[2] < 2.2 and abs(at[1]) > 0.25 * points[:, 1].max():
                    found.append(("shutter", at, size, size[0], size[2]))
                elif 3.0 < size[0] < 13.0 and size[2] < 0.35 and size[1] < 0.5:
                    seams.append((at, size))
                continue
            flat = np.hypot(way[0], way[1])
            if flat < 0.45:
                continue
            across = abs(way[1]) > abs(way[0])
            wide, tall = float(np.hypot(size[0], size[1])), float(size[2])
            if what == "glass" and tall >= 0.8 and abs(wide - tall) < 0.15:
                continue  # (a searchlight)
            if what == "glass" and 0.2 <= tall <= 2.0 and wide <= 8.0:
                kind = "window"
            elif what in ("door", "black") and 1.15 <= tall <= 2.3 and 0.4 <= wide <= 1.4:
                kind = "door"
            elif what == "door" and 1.4 < wide < 6.0 and 0.8 < tall < 2.4 and across:
                kind = "shutter"
            elif what == "black" and 3.0 < wide < 6.5 and 1.4 < tall < 3.2 and across:
                kind = "casemate"
            else:
                continue
            found.append((kind, at, size, wide, tall, way))
    # A louvre is a stack of seams, one over another: a shutter as wide as they are and as high as the stack.
    if carrier and lifts:
        ceiling = float(np.median([at[2] for at, _ in lifts])) + 0.5
    stacks = {}
    for at, size in seams:
        if carrier and at[2] < ceiling and abs(at[1]) > 0.25 * points[:, 1].max():
            stacks.setdefault((round(at[0]), round(size[0]), at[1] > 0), []).append((at, size))
    for stack in stacks.values():
        z = [at[2] for at, _ in stack]
        if len(stack) >= 3 and 1.0 < max(z) - min(z) < 6.5:
            at = np.array([stack[0][0][0], np.mean([s[0][1] for s in stack]), (max(z) + min(z)) / 2.0])
            size = np.array([stack[0][1][0], 0.3, max(z) - min(z)])
            found.append(("shutter", at, size, size[0], size[2]))
    out = []
    for kind, at, size, wide, tall, *way in found:
        if kind == "hatch":
            out.append((kind, at, 999, wide, tall, 0.0, 0.0))
            continue
        hand = 1 if at[1] > 0 else -1
        way = way[0] if way else np.array([0.0, float(hand), 0.0])
        over = out_by = 0.0
        if abs(way[1]) > abs(way[0]):
            side = sides[1 if way[1] > 0 else -1]
            if not side.open(at, size):
                continue
            over, out_by = side.above(at, size, wide)
        out.append((kind, at, np.degrees(np.arctan2(way[1], way[0])), wide, tall, over, out_by))
    if carrier and lifts:
        beam = points[:, 1].max()
        deck, after, fore = hangar(sides, beam, lifts)
        for at, size in lifts:
            out.append(("lift", at, 999, size[0], size[1], 0.0, 0.0))
        for x, way in ((after, 180.0), (fore, 0.0)):
            # (a bow closed up to the flight deck has no hangar's end)
            if min(x - points[:, 0].min(), points[:, 0].max() - x) < 8.0:
                continue
            # (the flight deck goes on over it to her end, or most of the way)
            rows = sides[1].cell(np.zeros(2), np.array([deck - 0.6, deck + 0.3]))[1]
            held = np.max(sides[1].out[:, rows[0]:rows[1] + 1], axis=1) > 0.3 * beam
            col, step = sides[1].cell(np.array([x]), np.zeros(1))[0][0], 1 if way == 0.0 else -1
            end = col
            while 0 <= end + step < sides[1].cols and held[end + step]:
                end += step
            out.append(("hangar_end", np.array([x, 0.0, deck - 3.2]), way, 1.1 * beam, 4.5, 3.2, min(abs(end - col) * CELL, 3.0 * FARTHEST)))
    # Portholes stand every few metres: one of a cluster is enough, and the larger one of two.
    out.sort(key=lambda o: (o[0] == "window", -o[3] * o[4]))
    kept = []
    for one in out:
        near = 2.4 if one[0] == "window" else 0.8
        if all(np.linalg.norm(one[1] - k[1]) > (near if k[0] == one[0] or one[0] == "window" else 0.8) for k in kept):
            kept.append(one)
    kept.sort(key=lambda o: (KINDS.index(o[0]), o[1][0], o[1][1]))
    lines = []
    for kind, at, way, wide, tall, over, out_by in kept:
        # (into the game's frame: a half turn about the upright)
        turned = 999 if way == 999 else int(round((way + 180.0 + 180.0) % 360.0 - 180.0))
        lines.append([KINDS.index(kind), *(int(round(100.0 * v)) for v in (-at[0], -at[1], at[2])), turned,
                      *(int(round(100.0 * v)) for v in (wide, tall, over, out_by))])
    return lines


def main(names):
    every = sorted(p.stem for p in SHIPS.glob("*.json"))
    book = json.loads(OUT.read_text())["ships"] if names and OUT.exists() else {}
    names = names or every
    with ProcessPoolExecutor() as pool:
        book.update(zip(names, pool.map(openings, names)))
    for name in names:
        count = [sum(1 for o in book[name] if o[0] == k) for k in range(len(KINDS))]
        print(f"{name:16s} " + "  ".join(f"{kind} {n}" for kind, n in zip(KINDS, count) if n))
    head = {"what": "Each ship's real openings: portholes, doors, casemates, hangar shutters, lifts. Made by Tools/ship_openings/find_openings.py off the "
                    "models; read by Battle/ShipOpenings. Whole numbers: kind, x, y, z in cm (her bow toward -X, her right hand at -Y), the way it faces in "
                    "degrees (999 up), width and height, and how far her side goes on up above it and stands out over it, in cm.", "kinds": KINDS}
    text = json.dumps(head, indent=1)[:-2] + ',\n "ships": {\n'
    text += ",\n".join(f'  "{n}": ' + json.dumps(book[n], separators=(",", ":")) for n in sorted(book)) + "\n }\n}\n"
    OUT.write_text(text)
    print(f"{OUT.relative_to(ROOT)}: {len(book)} ships, {len(text) // 1024} KB")


if __name__ == "__main__":
    main(sys.argv[1:])
