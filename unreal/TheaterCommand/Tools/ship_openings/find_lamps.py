#!/usr/bin/env python3
"""Where each warship's fighting searchlights stand, read off the model she is drawn with, for Battle/ShipLamps.h.

    Tools/ship_openings/find_lamps.py            prints the table's rows
    Tools/ship_openings/find_lamps.py --check    holds the header to the models (exit 1 where a row is off)

A searchlight's glass is a round pane of its own on the hull's group, 0.8 to 1.6 m across, that looks out level. Of a ship's
the highest are taken: they see over her upper works. Two that stand alike to port and starboard are one row; one on her
middle line (or nearly: it turns) serves both sides. BY_HAND are the ships whose models have none.
"""
import re
import sys
from concurrent.futures import ProcessPoolExecutor

import numpy as np

import find_openings as models

HEADER = models.ROOT / "Source/TheaterCommand/Battle/ShipLamps.h"
KINDS = ("Battleship", "Cruiser", "Destroyer", "Arizona", "Iowa", "Yamato")  # (the classes that fight with a light: SeaNight::Lights)
BY_HAND = {"Cruiser": (17.0, 4.3, 15.8)}  # (on the wing platforms abaft her bridge)
LEAST, MOST, SIDES = 0.8, 1.6, 10
MIDDLE = 1.2  # metres off her middle line: one lamp there, with no fellow, serves both sides


def lamps(name):
    """Her searchlights: metres ahead of amidships, to starboard and over the waterline."""
    points, paints, groups, corners, about = models.read(name)
    where = np.flatnonzero((paints[corners[:, 0]] == about["paint_names"].index("glass")) & (groups[corners[:, 0]] == 0))
    piece = models.pieces(points, corners[where])
    found = []
    for one in np.unique(piece):
        mine = corners[where[piece == one]]
        if len(mine) < SIDES:
            continue
        at = points[mine.ravel()]
        size = at.max(0) - at.min(0)
        wide, tall = float(np.hypot(size[0], size[1])), float(size[2])
        a, b, c = (points[mine[:, k]] for k in range(3))
        way = np.cross(b - a, c - a).sum(0)
        level = float(np.hypot(way[0], way[1]) / max(np.linalg.norm(way), 1e-9))
        if LEAST <= wide <= MOST and abs(wide - tall) < 0.2 * wide and level > 0.8:
            found.append((at.max(0) + at.min(0)) / 2.0)
    return found


def row(name):
    """Her row: ahead, out to either side (0: on her middle line), up."""
    if name in BY_HAND:
        return name, BY_HAND[name]
    found = sorted(lamps(name), key=lambda at: -at[2])
    for at in found:
        if any(abs(at[0] - o[0]) < 0.3 and abs(at[1] + o[1]) < 0.3 and abs(at[2] - o[2]) < 0.3 for o in found if o is not at):
            return name, (at[0], abs(at[1]), at[2])
        if abs(at[1]) < MIDDLE:
            return name, (at[0], 0.0, at[2])
    return name, None


def main():
    names = [p.name[:-9] for p in sorted(models.SHIPS.glob("*.near.shp")) if p.name.startswith(KINDS)]
    with ProcessPoolExecutor(3) as pool:
        rows = dict(pool.map(row, names))
    if "--check" not in sys.argv:
        for name, at in rows.items():
            print(f'\t\t{{ "{name}", {at[0]:.1f}, {at[1]:.1f}, {at[2]:.1f} }},' if at else f"\t\t// {name}: none")
        return 0
    said = {m[1]: tuple(float(m[k]) for k in (2, 3, 4))
            for m in re.finditer(r'\{ "(\w+)", (-?[\d.]+), (-?[\d.]+), (-?[\d.]+) \}', HEADER.read_text())}
    wrong = [f"{n}: the header says {said.get(n)}, her model {at}" for n, at in rows.items()
             if at is None or n not in said or max(abs(a - b) for a, b in zip(said[n], at)) > 0.1]
    wrong += [f"{n}: no such model" for n in said if n not in rows]
    print("\n".join(wrong) if wrong else f"find_lamps: {len(said)} ships' searchlights stand where their models have them")
    return 1 if wrong else 0


if __name__ == "__main__":
    sys.exit(main())
