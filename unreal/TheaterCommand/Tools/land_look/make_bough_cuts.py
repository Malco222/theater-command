"""
Fits the outlines the leaf cards are cut to (release 2, the trial "leaftrees"): Source/TheaterCommand/Battle/LandBoughCuts.h,
from T_LandBoughs.png. A card is mostly holes, and the graphics chip pays for the holes as for the leaves: in a thick wood
of spruces it looked through some eighty screens of them. Six corners drawn close round each cell's leaves in place of its
four take off a third of that, for two triangles more a card. The cells the trial "filmtrees" draws anew (FILM, from
T_LandBoughsFilm.png) follow the picture's own 32.

    python3 Tools/land_look/make_bough_cuts.py [--check]        (numpy and Pillow; about a minute)

Run it again whenever the picture is made again. --check writes nothing: it fails where a leaf of the picture lies outside
the outline the header holds.

For every cell, in shares of the cell (x to the right, y up from the branch's foot):
    Cut    the card's six corners, counter-clockwise as the picture is seen
    Edge   how far left and right the leaves reach at nine heights from the foot to the tip, for a card laid in strips
           (LandTree's Strip: a fir's limb, a palm's leaf)
Both stand a little off the leaves (some eight of the cell's 512 pixels), since the smaller pictures blur them outward.
"""
import argparse
import os
import re
import sys
from multiprocessing import Pool

import numpy as np
from PIL import Image, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))
PICTURE, FILM_PICTURE = os.path.join(HERE, "T_LandBoughs.png"), os.path.join(HERE, "T_LandBoughsFilm.png")
HEADER = os.path.join(HERE, "..", "..", "Source", "TheaterCommand", "Battle", "LandBoughCuts.h")
CELLS, ACROSS, CELL = 32, 4, 512
FILM = [6, 8, 9, 10, 11, 13, 20, 21, 24, 27]  # make_bough_textures.py's own list
ALL = CELLS + len(FILM)
CORNERS, HEIGHTS = 6, 9
LEAF = 70         # alpha from which a pixel counts as leaf (the material cuts at 128)
OFF = 8           # pixels the outline stands off the leaves
LOW, HIGH = 0.002, 0.998
STARTS, STEPS = 40, 360


def leaves(k, off=OFF):
    """The cell's leaves as a mask, grown by off pixels, its foot at the bottom row."""
    a = Image.open(PICTURE if k < CELLS else FILM_PICTURE).convert("RGBA").getchannel("A")
    k = k if k < CELLS else FILM[k - CELLS]
    a = a.crop(((k % ACROSS) * CELL, (k // ACROSS) * CELL, (k % ACROSS + 1) * CELL, (k // ACROSS + 1) * CELL))
    if off:
        a = a.filter(ImageFilter.MaxFilter(2 * off + 1))
    return np.asarray(a) >= LEAF


def ends(on):
    """The two ends of every row of the mask, as points in shares of the cell, y up."""
    out = []
    for y in np.flatnonzero(on.any(axis=1)):
        x = np.flatnonzero(on[y])
        for s in (x[0], x[-1] + 1):
            out += [(s / CELL, 1.0 - y / CELL), (s / CELL, 1.0 - (y + 1) / CELL)]
    return np.clip(np.array(out), LOW, HIGH)


def outline(points, angles):
    """The polygon whose sides face the angles and just touch the points; None where two sides are nearly one."""
    angles = np.sort(np.mod(angles, 2.0 * np.pi))
    n = np.c_[np.cos(angles), np.sin(angles)]
    d = (n @ points.T).max(axis=1)
    m, e = np.roll(n, -1, axis=0), np.roll(d, -1)
    k = n[:, 0] * m[:, 1] - n[:, 1] * m[:, 0]
    if (k < 0.03).any():
        return None
    return np.c_[(d * m[:, 1] - e * n[:, 1]) / k, (n[:, 0] * e - m[:, 0] * d) / k]


def area(p):
    return 0.5 * abs(np.dot(p[:, 0], np.roll(p[:, 1], -1)) - np.dot(p[:, 1], np.roll(p[:, 0], -1)))


def fit(k):
    on = leaves(k)
    points = ends(on)
    rng = np.random.default_rng(1944 + k)
    best, corners = 9.0, None
    for start in range(STARTS):
        angles = rng.uniform(0.0, 2.0 * np.pi, CORNERS)
        if start % 2 == 0:  # (the cell's own four sides and two more: always inside it)
            angles[:4] = np.arange(4) * 0.5 * np.pi
        score, step = 9.0, 0.5
        for _ in range(STEPS):
            turned = angles + rng.normal(0.0, step, CORNERS) * (rng.random(CORNERS) < 0.4)
            step *= 0.99
            p = outline(points, turned)
            if p is None or p.min() < LOW - 1e-6 or p.max() > HIGH + 1e-6:
                continue  # (past the cell's rim its neighbour's leaves would show)
            if area(p) < score:
                score, angles = area(p), turned
                if score < best:
                    best, corners = score, p
    # Its edges, height by height: the furthest leaf from half way below to half way above.
    edge = []
    rows = 1.0 - (np.arange(CELL) + 0.5) / CELL
    for h in range(HEIGHTS):
        near = np.abs(rows - h / (HEIGHTS - 1)) <= 1.0 / (HEIGHTS - 1)
        x = np.flatnonzero((on & near[:, None]).any(axis=0))
        edge.append((max(LOW, x[0] / CELL), min(HIGH, (x[-1] + 1) / CELL)) if len(x) else (0.45, 0.55))
    return corners, edge, best


def names():
    text = open(os.path.join(os.path.dirname(HEADER), "LandTree.h")).read()
    body = re.search(r"enum Cell : int\s*\{(.*?)\};", text, re.S).group(1)
    return re.findall(r"^\s*(\w+)\s*(?:= \d+)?,?", re.sub(r"//.*", "", body), re.M)


def write():
    with Pool() as pool:
        made = pool.map(fit, range(ALL))
    rows = ["#pragma once", "",
            "// Written by Tools/land_look/make_bough_cuts.py from T_LandBoughs.png: not by hand. The outlines the leaf cards are cut",
            "// to, in shares of a cell of the picture (x to the right, y up from the branch's foot), the cells as LandTree::Cell.",
            "", "namespace LandTree", "{",
            f"\tconstexpr int CutCorners = {CORNERS}, CutHeights = {HEIGHTS};", "",
            '\t/** The cells the trial "filmtrees" draws anew (T_LandBoughsFilm.png): their outlines follow the 32 of the plain picture. */',
            f"\tconstexpr int FilmCells[{len(FILM)}] = {{ " + ", ".join(str(k) for k in FILM) + " };", "",
            "\t/** The six corners round a cell's leaves, counter-clockwise as the picture is seen. */",
            f"\tconstexpr float CutAt[{ALL}][CutCorners][2] = {{"]
    called = names()
    called += [f"{called[k]}, the film's" for k in FILM]
    for k, (corners, _, size) in enumerate(made):
        rows.append("\t\t{ " + ", ".join(f"{{ {x:.3f}f, {y:.3f}f }}" for x, y in corners) + f" }}, // {called[k]}: {size * 100:.0f}% of the cell")
    rows += ["\t};", "",
             "\t/** How far left and right a cell's leaves reach, at nine heights from its foot to its tip. */",
             f"\tconstexpr float CutEdge[{ALL}][CutHeights][2] = {{"]
    for k, (_, edge, _) in enumerate(made):
        rows.append("\t\t{ " + ", ".join(f"{{ {a:.3f}f, {b:.3f}f }}" for a, b in edge) + f" }}, // {called[k]}")
    rows += ["\t};", "}", ""]
    with open(HEADER, "w") as f:
        f.write("\n".join(rows))
    print(f"wrote {os.path.normpath(HEADER)}: the outlines take {np.mean([m[2] for m in made]) * 100:.0f}% of their cells")


def check():
    text = open(HEADER).read()
    def table(name, inner):
        body = text[text.index(name):]
        v = [float(x) for x in re.findall(r"(-?\d+\.\d+)f", body[:body.index("};")])]
        return np.array(v).reshape(ALL, inner, 2)
    corners = table("CutAt[", CORNERS)
    bad = 0
    for k in range(ALL):
        p, points = corners[k], ends(leaves(k, 2))
        a, b = p, np.roll(p, -1, axis=0)
        side = (b[:, 0] - a[:, 0]) * (points[:, 1:2] - a[:, 1]) - (b[:, 1] - a[:, 1]) * (points[:, 0:1] - a[:, 0])
        if side.min() < -1e-3 or p.min() < 0.0 or p.max() > 1.0:
            print(f"  FAIL cell {k}: a leaf lies outside its outline")
            bad += 1
    print("every leaf lies inside its card's outline" if not bad else f"{bad} cells wrong: run make_bough_cuts.py")
    return bad


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--check", action="store_true")
    if ap.parse_args().check:
        sys.exit(1 if check() else 0)
    write()
