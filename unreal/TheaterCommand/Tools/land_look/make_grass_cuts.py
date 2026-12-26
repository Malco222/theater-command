"""
Fits the outlines the grass's and the corn's cards are cut to: Source/TheaterCommand/Battle/LandGrassCuts.h, from
T_LandGrass.png (make_grass_textures.py). A card of LandGrass.cpp stands on a grid of two or three points each way, and
between its blades it is mostly holes, which the graphics chip looks through as it does the blades. The empty strip over a
clump and its two upper corners are a quarter of what it looks through: here the grid's outer points are drawn in to the
blades. A point of a fold stays on its fold and a corner in its own part of the card, so the card lies in the same planes as
before, its picture where it was, and it has no point and no triangle more.

    python3 Tools/land_look/make_grass_cuts.py [--check]        (numpy and Pillow; some seconds)

Run it again whenever the picture is made again. --check writes nothing: it fails where a blade of the picture lies outside
the outline the header holds.

What must lie inside: every pixel the material would keep (alpha from 128), in the picture and in its smaller ones down to
the fifth, made as the engine makes them (the mean of four, then the alpha raised until as much of the picture is kept as
in the full one), and half a pixel of each round it, since the chip reads between them. The fifth is what a card 62 m off
(LandGrass::LaidTo) is drawn from.
"""
import argparse
import os
import re
import sys

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
PICTURE = os.path.join(HERE, "T_LandGrass.png")
BATTLE = os.path.join(HERE, "..", "..", "Source", "TheaterCommand", "Battle")
HEADER, CARDS = os.path.join(BATTLE, "LandGrassCuts.h"), os.path.join(BATTLE, "LandGrass.cpp")
SMALLEST = 5
KEPT = 128
SPARE = 2.0       # px the outline is fitted off what must lie inside (the header's numbers are rounded)
RIM = 1.5         # px of a cell's edge no card shows (LandGrass.cpp's Card)
STEPS = 64
# How much a part of the card at the height t weighs: its foot is mostly hidden by the grass before it.
FOOT, TIP = 0.35, 1.65

# The grids the cards are laid in (their bends and folds, as Card takes them), cell by cell.
GRIDS = [(c, 2, 1) for c in ("CornA", "CornB")] + [(c, 2, 2) for c in ("TallA", "TallB", "Feather", "Weeds")] + \
        [(c, 1, 2) for c in ("ShortA", "ShortB", "SwardA", "SwardB", "Flowers")] + \
        [(c, 1, 1) for c in ("SwardA", "SwardB", "HillA", "HillB")]


def cells():
    """LandGrass.cpp's own cells: left, top, wide, high (px)."""
    found = re.findall(r"\b(\w+)\{ (\d+), (\d+), (\d+), (\d+), [\d.]+ \}", open(CARDS).read())
    return {name: tuple(int(v) for v in at) for name, *at in found}


def alphas():
    """The picture's alpha and its smaller ones', as the engine makes a cut-out's."""
    last = np.asarray(Image.open(PICTURE).convert("RGBA").getchannel("A")).astype(np.int64)
    want = (last >= KEPT).mean()
    out = [last]
    for _ in range(SMALLEST):
        last = (last[0::2, 0::2] + last[0::2, 1::2] + last[1::2, 0::2] + last[1::2, 1::2] + 2) // 4
        over = np.cumsum(np.bincount(last.ravel(), minlength=256)[::-1])[::-1]
        cut = 255
        while cut > 1 and over[cut] < want * last.size:
            cut -= 1
        out.append(np.minimum(255, last * KEPT // cut))
    return out


def must(pictures, cell):
    """The corners of all that must lie inside, in shares of what a card shows of the cell (u to the right, t up)."""
    left, top, wide, high = cell
    out = []
    for level, a in enumerate(pictures):
        px = 1 << level
        here = a[top // px:(top + high + px - 1) // px, left // px:(left + wide + px - 1) // px] >= KEPT
        # (each row's two ends and each column's: an outline may bend in at a fold)
        ends = [(x, y) for y in np.flatnonzero(here.any(axis=1)) for x in np.flatnonzero(here[y])[[0, -1]]]
        ends += [(x, y) for x in np.flatnonzero(here.any(axis=0)) for y in np.flatnonzero(here[:, x])[[0, -1]]]
        for x, y in ends:
            x0, x1 = (left // px + x - 0.5) * px, (left // px + x + 1.5) * px
            y0, y1 = (top // px + y - 0.5) * px, (top // px + y + 1.5) * px
            out += [(x0, y0), (x1, y0), (x0, y1), (x1, y1)]
    p = np.array(out)
    u = (p[:, 0] - left - RIM) / (wide - 2 * RIM)
    t = (top + high - RIM - p[:, 1]) / (high - 2 * RIM)
    return np.clip(np.c_[u, t], 0.0, 1.0)


def hull(p):
    p = np.unique(np.round(p, 7), axis=0)

    def half(p):
        h = []
        for q in p:
            while len(h) > 1 and (h[-1][0] - h[-2][0]) * (q[1] - h[-2][1]) - (h[-1][1] - h[-2][1]) * (q[0] - h[-2][0]) <= 0:
                h.pop()
            h.append(q)
        return h
    a, b = half(p), half(p[::-1])
    return np.array(a[:-1] + b[:-1])


def clipped(h, axis, at, below):
    """The part of the polygon h where its axis is under at (or over it)."""
    side = (at - h[:, axis]) if below else (h[:, axis] - at)
    out = []
    for k in range(len(h)):
        n = (k + 1) % len(h)
        if side[k] >= 0:
            out.append(h[k])
        if side[k] * side[n] < 0:
            out.append(h[k] + (h[n] - h[k]) * side[k] / (side[k] - side[n]))
    return np.array(out)


def weight(p):
    """The polygon's area, its upper parts the more."""
    x, y = p[:, 0], p[:, 1]
    nx, ny = np.roll(x, -1), np.roll(y, -1)
    k = x * ny - nx * y
    a = 0.5 * k.sum()
    return abs(FOOT * a + (TIP - FOOT) * (k * (y + ny)).sum() / 6.0)


def touch(a, h, turn):
    """The way from a that just passes the polygon h by on one side (turn 1: all of h on its left)."""
    w = h - a
    far = np.hypot(w[:, 0], w[:, 1]) > 1e-9
    w = w[far]
    best = w[0]
    for q in w[1:]:
        if turn * (best[0] * q[1] - best[1] * q[0]) < 0:
            best = q
    return best / np.hypot(*best)


def meet(a, v, b, w):
    k = v[0] * w[1] - v[1] * w[0]
    if abs(k) < 1e-9:
        return None
    s = ((b[0] - a[0]) * w[1] - (b[1] - a[1]) * w[0]) / k
    return a + v * s


def corner(a, b, h, box):
    """a and b on two folds' ends, a before b going round counter-clockwise; the third point of the least a-c-b round h."""
    c = meet(a, touch(a, h, 1), b, touch(b, h, -1))
    side = lambda q: (b[0] - a[0]) * (q[1] - a[1]) - (b[1] - a[1]) * (q[0] - a[0])
    if min(side(q) for q in h) >= -1e-6:
        return 0.5 * (a + b)  # (nothing stands past the line between them)
    if c is None or side(c) > -1e-6:
        return None
    if c[0] < box[0] - 1e-9 or c[0] > box[1] + 1e-9 or c[1] < box[2] - 1e-9 or c[1] > box[3] + 1e-9:
        return None
    return c


def quarters(h):
    """A grid of three by three: its rim's eight points, each fold's end on its fold."""
    steps = np.linspace(0.0, 0.5, STEPS + 1)
    middle = np.array([0.5, 0.5])
    # (going round: right, top, left, bottom; each quarter between two neighbours)
    ends = [lambda s: np.array([1.0 - s, 0.5]), lambda s: np.array([0.5, 1.0 - s]), lambda s: np.array([s, 0.5]), lambda s: np.array([0.5, s])]
    boxes = [(0.5, 1.0, 0.5, 1.0), (0.0, 0.5, 0.5, 1.0), (0.0, 0.5, 0.0, 0.5), (0.5, 1.0, 0.0, 0.5)]
    cost, made = [], []
    for q, box in enumerate(boxes):
        part = clipped(clipped(h, 0, 0.5, box[1] <= 0.5), 1, 0.5, box[3] <= 0.5)
        c, m = np.full((STEPS + 1, STEPS + 1), np.inf), {}
        for i, s in enumerate(steps):
            a = ends[q](s)
            for j, r in enumerate(steps):
                b = ends[(q + 1) % 4](r)
                on = 0 if q % 2 == 0 else 1  # (the axis along which a's fold runs)
                line_a = part[np.abs(part[:, 1 - on] - 0.5) < 1e-6]
                line_b = part[np.abs(part[:, on] - 0.5) < 1e-6]
                if len(line_a) and np.abs(line_a[:, on] - 0.5).max() > abs(a[on] - 0.5) + 1e-9:
                    continue
                if len(line_b) and np.abs(line_b[:, 1 - on] - 0.5).max() > abs(b[1 - on] - 0.5) + 1e-9:
                    continue
                at = corner(a, b, part, box)
                if at is None:
                    continue
                c[i, j], m[i, j] = weight(np.array([middle, a, at, b])), at
        cost.append(c)
        made.append(m)
    # (the least of the four together: over the right and the left end, the best top and bottom)
    best = None
    for r in range(STEPS + 1):
        for l in range(STEPS + 1):
            up, down = cost[0][r] + cost[1][:, l], cost[2][l] + cost[3][:, r]
            t, b = int(up.argmin()), int(down.argmin())
            if best is None or up[t] + down[b] < best[0]:
                best = (up[t] + down[b], r, t, l, b)
    _, r, t, l, b = best
    right, top, left, bottom = ends[0](steps[r]), ends[1](steps[t]), ends[2](steps[l]), ends[3](steps[b])
    return [made[2][l, b], bottom, made[3][b, r], left, middle, right, made[1][t, l], top, made[0][r, t]]


def chain(a, b, h, box):
    """From a to b counter-clockwise round h in three sides: the two points between, the least area with a and b."""
    va, vb = touch(a, h, 1), touch(b, h, -1)
    best = None
    base = np.arctan2(b[1] - a[1], b[0] - a[0]) - 0.5 * np.pi  # (straight out from the fold)
    for turn in np.radians(np.linspace(-60.0, 60.0, 241)):
        n = np.array([np.cos(base + turn), np.sin(base + turn)])
        along = np.array([-n[1], n[0]])
        on = n * (h @ n).max()
        c, d = meet(a, va, on, along), meet(b, vb, on, along)
        if c is None or d is None or (d - c) @ along <= 1e-6 or (c - a) @ va < -1e-9 or (d - b) @ vb < -1e-9:
            continue
        if min(c[0], d[0]) < box[0] - 1e-9 or max(c[0], d[0]) > box[1] + 1e-9 or min(c[1], d[1]) < box[2] - 1e-9 or max(c[1], d[1]) > box[3] + 1e-9:
            continue
        w = weight(np.array([a, c, d, b]))
        if best is None or w < best[0]:
            best = (w, c, d)
    return best


def halves(h, upright):
    """A grid of two by three (upright: one fold standing in its middle) or three by two (one lying across it)."""
    steps = np.linspace(0.0, 0.5, STEPS // 2 + 1)
    line = 0 if upright else 1
    parts = [clipped(h, line, 0.5, True), clipped(h, line, 0.5, False)]
    on = np.array([p[1 - line] for part in parts for p in part if abs(p[line] - 0.5) < 1e-6])
    lo, hi = on.min(), on.max()
    point = (lambda v: np.array([0.5, v])) if upright else (lambda v: np.array([v, 0.5]))
    boxes = [(0.0, 0.5, 0.0, 1.0), (0.5, 1.0, 0.0, 1.0)] if upright else [(0.0, 1.0, 0.0, 0.5), (0.0, 1.0, 0.5, 1.0)]
    best = None
    for s in steps:
        if s > lo + 1e-9:
            continue
        for r in steps:
            if 1.0 - r < hi - 1e-9:
                continue
            low, high = point(s), point(1.0 - r)
            # (the first half lies left of the fold or under it; counter-clockwise: from the top down, or from the left on)
            one = chain(high, low, parts[0], boxes[0]) if upright else chain(low, high, parts[0], boxes[0])
            if one is None:
                continue
            two = chain(low, high, parts[1], boxes[1]) if upright else chain(high, low, parts[1], boxes[1])
            if two is not None and (best is None or one[0] + two[0] < best[0]):
                best = (one[0] + two[0], low, high, one, two)
    _, low, high, one, two = best
    if upright:
        return [one[2], low, two[1], one[1], high, two[2]]
    return [one[1], one[2], low, high, two[2], two[1]]


def whole(h):
    """A grid of two by two: its four corners, by trying."""
    rng = np.random.default_rng(1944)
    best, kept = np.inf, None
    for start in range(12):
        turned = np.zeros(4)
        score, step = np.inf, 0.35
        for _ in range(500):
            now = turned + rng.normal(0.0, step, 4) * (rng.random(4) < 0.5) * (score < np.inf)
            step *= 0.99
            n = np.array([[np.cos(a), np.sin(a)] for a in now + np.arange(4) * 0.5 * np.pi])
            d = (n @ h.T).max(axis=1)
            p = []
            for k in range(4):
                m = (k + 1) % 4
                c = n[k, 0] * n[m, 1] - n[k, 1] * n[m, 0]
                if c < 0.2:
                    break
                p.append([(d[k] * n[m, 1] - d[m] * n[k, 1]) / c, (n[k, 0] * d[m] - n[m, 0] * d[k]) / c])
            if len(p) < 4 or np.min(p) < -1e-9 or np.max(p) > 1.0 + 1e-9:
                continue
            w = weight(np.array(p))
            if w < score:
                score, turned = w, now
                if w < best:
                    best, kept = w, p
    return [kept[2], kept[3], kept[1], kept[0]]


def rim(at, bends, folds):
    """The outline of a grid's points (row by row from the foot, left to right), counter-clockwise."""
    row = folds + 1
    ring = list(range(row)) + [row * k + folds for k in range(1, bends + 1)] + [row * bends + k for k in range(folds - 1, -1, -1)] + \
        [row * k for k in range(bends - 1, 0, -1)]
    return np.array([at[k] for k in ring])


def outside(points, at, bends, folds):
    """How far the furthest of the points lies outside the grid, part by part (a rim may bend in at a fold)."""
    row = folds + 1
    worst = np.full(len(points), np.inf)
    for k in range(bends):
        for e in range(folds):
            quad = np.array([at[row * k + e], at[row * k + e + 1], at[row * (k + 1) + e + 1], at[row * (k + 1) + e]])
            far = np.full(len(points), -np.inf)
            for a, b in zip(quad, np.roll(quad, -1, axis=0)):
                length = np.hypot(*(b - a))
                if length > 1e-6:
                    far = np.maximum(far, ((b[1] - a[1]) * (points[:, 0] - a[0]) - (b[0] - a[0]) * (points[:, 1] - a[1])) / length)
            worst = np.minimum(worst, far)
    return worst.max()


def fit(pictures, cell, bends, folds):
    points = must(pictures, cell)
    spare = np.array([SPARE / cell[2], SPARE / cell[3]])
    grown = np.clip(np.concatenate([points + spare * s for s in ((-1, -1), (1, -1), (-1, 1), (1, 1))]), 0.0, 1.0)
    h = hull(grown)
    at = quarters(h) if (bends, folds) == (2, 2) else whole(h) if (bends, folds) == (1, 1) else halves(h, folds == 2)
    return np.clip(np.array(at), 0.0, 1.0)


def write():
    pictures, places = alphas(), cells()
    rows = ["#pragma once", "",
            "// Written by Tools/land_look/make_grass_cuts.py from T_LandGrass.png: not by hand. The outlines the grass's and the",
            "// corn's cards are cut to, so that the graphics chip does not look through the empty air over a clump and at its corners.",
            "", "namespace LandGrass", "{",
            "\t/** A card's grid drawn in to the blades of its cell: the places of its points on what a card shows of the cell (from",
            "\t * its left side, and up from its foot), row by row from the foot; Left and Top say which cell. */",
            "\tstruct Cut", "\t{", "\t\tint Left, Top, Bends, Folds;", "\t\tfloat At[9][2];", "\t};",
            f"\tconstexpr Cut Cuts[{len(GRIDS)}] = {{"]
    for name, bends, folds in GRIDS:
        at = fit(pictures, places[name], bends, folds)
        x = rim(at, bends, folds)
        size = 0.5 * abs(np.dot(x[:, 0], np.roll(x[:, 1], -1)) - np.dot(x[:, 1], np.roll(x[:, 0], -1)))
        rows.append(f"\t\t{{ {places[name][0]}, {places[name][1]}, {bends}, {folds}, {{ " + ", ".join(f"{{ {u:.3f}f, {t:.3f}f }}" for u, t in at) +
                    f" }} }}, // {name}: {size * 100:.0f}% of the cell")
    rows += ["\t};", "}", ""]
    with open(HEADER, "w") as f:
        f.write("\n".join(rows))
    print(f"wrote {os.path.normpath(HEADER)}")


def check():
    text = open(HEADER).read()
    pictures, places, bad, seen = alphas(), cells(), 0, 0
    for name, bends, folds in GRIDS:
        left, top, wide, high = places[name]
        line = re.search(rf"\{{ {left}, {top}, {bends}, {folds}, \{{ (.*?) \}} \}}", text)
        if not line:
            print(f"  FAIL {name}, {bends} by {folds}: no outline in the header")
            bad += 1
            continue
        at = np.array([float(v) for v in re.findall(r"(-?\d+\.\d+)f", line.group(1))]).reshape(-1, 2)
        far = outside(must(pictures, places[name]), at, bends, folds)
        seen += 1
        if len(at) != (bends + 1) * (folds + 1) or at.min() < 0.0 or at.max() > 1.0 or far > 1e-4:
            print(f"  FAIL {name}, {bends} by {folds}: a blade lies {far * wide:.1f} px outside its outline")
            bad += 1
    print(f"every blade lies inside its card's outline ({seen} outlines)" if not bad else f"{bad} outlines wrong: run make_grass_cuts.py")
    return bad


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--check", action="store_true")
    if ap.parse_args().check:
        sys.exit(1 if check() else 0)
    write()
