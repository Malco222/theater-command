"""
Paints the ground battle's BOUGHS: the leafy branches that M_LandBoughs (Tools/build_content.py) lays on the cards of
the trees and hedges built by Battle/LandTree (release 2, the trial "leaftrees"; Brian, 22 December: "the trees look
blocky"). T_LandLeaves holds four small sprays for the near level alone; past it a tree was solid triangles. Here every
level has its own picture: a branch end for close by, and a whole bough, some four and a half metres of tree, for far
off, so a tree is cut out leaf by leaf at every distance.

    python3 Tools/land_look/make_bough_textures.py [--only 0,8] [--out folder]      (numpy and Pillow; a minute or two)

writes, beside this script:

T_LandBoughs.png   2048 by 4096 px, thirty-two cells of 512 (eight rows of four, from the top left), each a card's whole
                   picture, the branch's foot at the bottom middle:
                       0 oak            1 round (hazel, maple)  2 oval (elm, beech, apple)  3 thorn (hawthorn)
                       4 ash (feathered) 5 birch, poplar        6 fir, spruce               7 pine
                       8 bough, dense    9 bough, dense, other 10 bough, airy              11 fir bough
                      12 olive          13 olive bough         14 date palm's leaf          15 cypress, juniper
                      16 bare twigs     17 bare bough          18 birch's bare twigs        19 thorn's bare twigs
                      20 fir under snow 21 fir limb under snow 22 willow's hanging shoots   23 big leaves (the jungle)
                      24 their bough    25 coconut palm's leaf 26 bamboo                    27 fir limb, from above
                      28 twigs in snow  29 bough in snow       30 thorn in snow             31 pine bough
                   RGB  linear numbers, not colours: 0.5 is the card's paint as it is. Every cell has the same mean over
                        its leaves (LEVEL), so a tree keeps its brightness as it goes from one level to the next. The
                        cells in snow (20, 21, 28, 29, 30) carry their own colours, white and green or brown, for a card
                        painted SNOW_PAINT (LandTree's Snowy): snow and needles can't both be shades of one paint.
                   A    the leaves and twigs (1); between them 0, written as 1/255 (as T_LandLeaves).

Each cell is a branch grown in three dimensions (twigs off twigs, a leaf at each place on its own stalk and turned its
own way), seen from the front, nearer leaves over further ones, each half of a leaf lit by the way it faces, and what
lies deep between others darkened. The boughs are made of the same branches, sixteen or so of them on one limb, so near
and far are the same tree. Everything is made from numbers with a fixed seed: nothing is fetched and nothing copied.

The cloud's painter (Tools/land_field/land_field_picture.cpp) reads the same picture.
"""
import argparse
import math
import os

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))
CELL = 512
ACROSS = 4
DOWN = 8
SS = 3  # drawn at three times the size, then brought down: soft edges
SEED = 19441222
LEVEL = 0.47  # every cell's mean over its leaves

# The paint a card in snow wears (sRGB), and the colours its picture holds beneath it (sRGB).
SNOW_PAINT = (178, 184, 192)
UNDER = {"fir": (44, 62, 46), "twig": (92, 80, 70)}

LIGHT = np.array([0.18, 0.62, 0.76])  # (toward the light: mostly the viewer's side, from above)
LIGHT = LIGHT / np.linalg.norm(LIGHT)


def unit(v):
    n = np.linalg.norm(v)
    return v / n if n > 1e-9 else np.array([0.0, 1.0, 0.0])


def turned(v, axis, angle):
    """v turned about axis (a unit vector) by angle."""
    c, s = math.cos(angle), math.sin(angle)
    return v * c + np.cross(axis, v) * s + axis * float(np.dot(axis, v)) * (1.0 - c)


def across(v, rng):
    """A unit vector square to v, its way round v by chance."""
    w = rng.standard_normal(3)
    w = w - v * float(np.dot(w, v))
    return unit(w)


# ---- a leaf's outline: half of it, as (along, out) from its stalk (0) to its tip (1); out in its half widths --------

def half_outline(kind):
    if kind == "oak":
        steps = 13
        return [(i / steps, (0.62 + 0.38 * abs(math.sin(4.0 * math.pi * i / steps))) * math.sin(math.pi * (i / steps) ** 1.15) ** 0.8) for i in range(steps + 1)]
    if kind == "thorn":
        return [(0.0, 0.0), (0.2, 0.45), (0.34, 1.0), (0.45, 0.55), (0.62, 0.85), (0.74, 0.42), (1.0, 0.0)]
    if kind == "round":
        return [(0.0, 0.0), (0.06, 0.45), (0.22, 0.88), (0.45, 1.0), (0.68, 0.84), (0.86, 0.42), (1.0, 0.0)]
    if kind == "small":  # birch, poplar: a little diamond
        return [(0.0, 0.0), (0.22, 0.8), (0.36, 1.0), (0.65, 0.55), (1.0, 0.0)]
    if kind == "narrow":  # olive, willow, an ash's leaflet
        return [(0.0, 0.0), (0.2, 0.7), (0.45, 1.0), (0.75, 0.6), (1.0, 0.0)]
    if kind == "needle":
        return [(0.0, 0.7), (0.5, 1.0), (1.0, 0.1)]
    return [(0.0, 0.0), (0.12, 0.58), (0.32, 0.97), (0.52, 1.0), (0.74, 0.72), (0.9, 0.3), (1.0, 0.0)]  # oval


HALVES = {k: np.array(half_outline(k)) for k in ("oak", "thorn", "round", "small", "narrow", "needle", "oval")}


class Branch:
    """Leaves and twigs in metres: x right, y up the card, z toward the viewer."""

    def __init__(self):
        self.leaves = []  # (foot, way, normal, length, width, kind, tone, tint)
        self.twigs = []   # (from, to, radius from, radius to)
        self.snow = []    # (from, to, half width from, half width to, tone): snow lying along a twig
        self.under = None # what is under the snow (UNDER), when the picture carries its own colours

    def leaf(self, foot, way, normal, length, width, kind, tone, tint):
        self.leaves.append((foot, way, normal, length, width, kind, tone, tint))

    def put(self, other, at, x, y, z, scale, tone):
        """Another branch set into this one: its axes laid along x, y, z."""
        m = np.stack([x, y, z], axis=1)
        for foot, way, normal, length, width, kind, t, tint in other.leaves:
            self.leaves.append((at + m @ (foot * scale), m @ way, m @ normal, length * scale, width * scale, kind, t * tone, tint))
        for a, b, r0, r1 in other.twigs:
            self.twigs.append((at + m @ (a * scale), at + m @ (b * scale), r0 * scale, r1 * scale))
        for a, b, w0, w1, t in other.snow:
            self.snow.append((at + m @ (a * scale), at + m @ (b * scale), w0 * scale, w1 * scale, t * tone))


def grow_twig(b, at, way, length, radius, bend, rng, steps=8):
    """A twig as a run of short pieces, bending as it goes. Returns its points and their ways."""
    pts, ways = [at], [way]
    axis = across(way, rng)
    for k in range(steps):
        way = unit(turned(way, axis, bend / steps * (0.5 + rng.random())) + 0.05 * rng.standard_normal(3))
        nxt = pts[-1] + way * (length / steps)
        b.twigs.append((pts[-1], nxt, radius * (1.0 - 0.75 * k / steps), radius * (1.0 - 0.75 * (k + 1) / steps)))
        pts.append(nxt)
        ways.append(way)
    return pts, ways


def leaf_facing(way, rng, spread, up=0.55):
    """The way a leaf's face looks: toward the light and the viewer, each its own way; square to the leaf."""
    n = np.array([0.0, up, 1.0 - 0.4 * up]) + spread * rng.standard_normal(3)
    n = n - way * float(np.dot(n, way))
    return unit(n)


def broadleaf(rng, kind, size, leaf_len, leaf_wide, sides, per_twig, spread=0.95, fan=0.9, bunch=0.0, droop=0.0, feather=0, tones=0.13):
    """A broadleaf's branch end, size metres from foot to tip: a stem, side twigs off it one after the other, twigs off
    those, and leaves along each. bunch: the share of a twig's leaves gathered at its end (oak). droop: how far the
    twigs hang. feather: leaflets a side on each leaf's stalk (ash); 0 for a plain leaf."""
    b = Branch()
    foot = np.array([0.0, 0.0, 0.0])
    stem, ways = grow_twig(b, foot, unit(np.array([0.08 * rng.standard_normal(), 1.0, 0.0])), size * 0.86, 0.009 * size, 0.35 * rng.standard_normal(), rng, 12)
    twigs = [(stem, ways, size * 0.86, 0.35)]
    for k in range(sides):
        t = 0.12 + 0.8 * (k + 0.6 * rng.random()) / sides
        i = min(len(stem) - 2, int(t * (len(stem) - 1)))
        side = 1.0 if k % 2 == 0 else -1.0
        out = unit(np.array([side * fan * (0.75 + 0.5 * rng.random()), 0.62 + 0.3 * rng.random() - droop, 0.55 * rng.standard_normal()]))
        length = size * (0.56 - 0.3 * t) * (0.8 + 0.45 * rng.random())
        pts, w2 = grow_twig(b, stem[i], out, length, 0.0055 * size, 0.5 * rng.standard_normal() + 0.2, rng, 7)
        if droop > 0.0:
            pts = [p - np.array([0.0, droop * 0.5 * (j / 7.0) ** 2 * length, 0.0]) for j, p in enumerate(pts)]
        twigs.append((pts, w2, length, 0.12))
        for q in range(2 + int(length > 0.3 * size)):
            j = 2 + int(rng.integers(0, 4))
            s2 = 1.0 if q % 2 == 0 else -1.0
            way = unit(w2[j] + 0.9 * s2 * unit(np.cross(w2[j], np.array([0.0, 0.0, 1.0]))) + 0.5 * rng.standard_normal(3) - np.array([0.0, droop, 0.0]))
            p3, w3 = grow_twig(b, pts[j], way, length * (0.4 + 0.25 * rng.random()), 0.0035 * size, 0.4 * rng.standard_normal(), rng, 5)
            twigs.append((p3, w3, length * 0.5, 0.05))
    for pts, w2, length, start in twigs:
        n = max(3, int(round(per_twig * length / (0.45 * size))))
        for k in range(n):
            t = start + (1.0 - start) * (k + rng.random()) / n
            if bunch > 0.0 and rng.random() < bunch:
                t = 1.0 - 0.22 * rng.random() ** 1.5
            f = min(0.999, t) * (len(pts) - 1)
            i = int(f)
            at = pts[i] + (pts[i + 1] - pts[i]) * (f - i)
            way = w2[i]
            turn = across(way, rng)
            open_ = 0.6 + 0.5 * rng.random()
            leaf_way = unit(way * math.cos(open_) + turn * math.sin(open_) - np.array([0.0, 0.25 * rng.random() + droop, 0.0]))
            length_ = leaf_len * (0.72 + 0.5 * rng.random())
            tone, tint = 1.0 + tones * rng.standard_normal(), 0.5 + 0.09 * rng.standard_normal()
            if feather:
                # an ash's leaf: a stalk with leaflets down both sides and one at its end
                stalk = length_
                nrm = leaf_facing(leaf_way, rng, 0.45)
                sidew = unit(np.cross(leaf_way, nrm))
                b.twigs.append((at, at + leaf_way * stalk, 0.0016, 0.0008))
                for q in range(feather):
                    p = at + leaf_way * stalk * (0.25 + 0.7 * q / feather)
                    for s in (-1.0, 1.0):
                        w = unit(leaf_way * 0.55 + sidew * s)
                        b.leaf(p, w, unit(nrm + 0.2 * rng.standard_normal(3)), stalk * 0.42, stalk * 0.15, "narrow", tone * (1.0 + 0.05 * rng.standard_normal()), tint)
                b.leaf(at + leaf_way * stalk * 0.95, leaf_way, nrm, stalk * 0.42, stalk * 0.16, "narrow", tone, tint)
            else:
                b.leaf(at, leaf_way, leaf_facing(leaf_way, rng, 0.5 * spread), length_, leaf_wide * (0.8 + 0.4 * rng.random()), kind, tone, tint)
    return b


def conifer(rng, size, needle, pine=False):
    """A fir's or a spruce's branch end: a flat frond, side twigs paired along a stem and set with needles; a pine's:
    fewer twigs, long needles in brushes at their ends."""
    b = Branch()
    stem, ways = grow_twig(b, np.zeros(3), np.array([0.0, 1.0, 0.0]), size * 0.92, 0.011 * size, 0.2 * rng.standard_normal(), rng, 14)
    runs = [(stem, ways, 0.15)]
    n = 9 if pine else 19
    for k in range(n):
        t = 0.08 + 0.88 * (k + 0.4 * rng.random()) / n
        i = min(len(stem) - 2, int(t * (len(stem) - 1)))
        for s in (-1.0, 1.0):
            out = unit(np.array([s, 0.62 + 0.2 * rng.random(), 0.28 * rng.standard_normal()]))
            length = size * (0.5 * (1.0 - t) ** 0.8 + 0.07) * (0.8 + 0.4 * rng.random())
            pts, w2 = grow_twig(b, stem[i], out, length, 0.005 * size, -0.35 * s * 0.0 + 0.2 * rng.standard_normal(), rng, 6)
            pts = [p - np.array([0.0, 0.16 * (j / 6.0) ** 2 * length, 0.0]) for j, p in enumerate(pts)]
            runs.append((pts, w2, 0.05 if not pine else 0.45))
            if not pine and length > 0.16 * size:
                for q in range(int(length / (0.055 * size))):
                    j = 1 + int(rng.integers(0, 5))
                    s2 = 1.0 if q % 2 == 0 else -1.0
                    way = unit(w2[j] + 0.75 * s2 * unit(np.cross(w2[j], np.array([0.0, 0.0, 1.0]))) + 0.2 * rng.standard_normal(3))
                    p3, w3 = grow_twig(b, pts[j], way, length * (0.2 + 0.22 * rng.random()), 0.003 * size, 0.1, rng, 4)
                    runs.append((p3, w3, 0.0))
    for pts, w2, start in runs:
        tone, tint = 1.0 + 0.12 * rng.standard_normal(), 0.5 + 0.07 * rng.standard_normal()
        length = float(np.linalg.norm(pts[-1] - pts[0]))
        step = 0.02 if not pine else 0.012
        for k in range(max(4, int(length * (1.0 - start) / step))):
            f = min(0.999, start + (1.0 - start) * rng.random()) * (len(pts) - 1)
            i = int(f)
            at = pts[i] + (pts[i + 1] - pts[i]) * (f - i)
            for s in (-1.0, 1.0):
                turn = unit(across(w2[i], rng) + 0.9 * s * unit(np.cross(w2[i], np.array([0.0, 0.0, 1.0]))))
                open_ = 0.5 + 0.35 * rng.random()
                way = unit(w2[i] * math.cos(open_) + turn * math.sin(open_))
                b.leaf(at, way, leaf_facing(way, rng, 0.35), needle * (0.8 + 0.4 * rng.random()), needle * (0.17 if not pine else 0.07), "needle",
                       tone * (1.0 + 0.1 * rng.standard_normal() + 0.12 * (f / (len(pts) - 1))), tint)
    return b


def pine(rng):
    """A pine's branch: its long needles in brushes at the ends of its twigs, the brushes over one another."""
    b = Branch()
    for k in range(9):
        t = k / 8.0
        s = 1.0 if k % 2 == 0 else -1.0
        out = unit(np.array([s * (0.95 - 0.7 * t) * (0.7 + 0.5 * rng.random()), 0.75, 0.45 * rng.standard_normal()]))
        z = unit(np.array([0.0, 0.3, 1.0]) + 0.4 * rng.standard_normal(3))
        z = unit(z - out * float(np.dot(z, out)))
        at = np.array([0.0, 0.12 + 0.75 * t, 0.0])
        b.put(conifer(rng, 0.62, 0.12, pine=True), at, np.cross(out, z), out, z, 0.95 + 0.3 * rng.random(), 1.0 + 0.12 * rng.standard_normal())
    b.twigs.append((np.zeros(3), np.array([0.0, 0.95, -0.02]), 0.012, 0.005))
    return b


def palm(rng, size):
    """A coconut palm's leaf: its rib arching up the card, narrow leaflets down both sides, hanging toward their tips."""
    b = Branch()
    stem, ways = grow_twig(b, np.zeros(3), np.array([0.0, 1.0, 0.0]), size * 0.95, 0.012 * size, 0.1, rng, 16)
    n = 46
    for k in range(n):
        t = 0.1 + 0.89 * k / n
        f = t * (len(stem) - 1)
        i = min(len(stem) - 2, int(f))
        at = stem[i] + (stem[i + 1] - stem[i]) * (f - i)
        long_ = size * 0.36 * math.sin(math.pi * (0.12 + 0.82 * t)) ** 0.7
        for s in (-1.0, 1.0):
            if rng.random() < 0.05:
                continue
            way = unit(np.array([s, 0.75 - 0.2 * rng.random(), 0.15 * rng.standard_normal()]))
            tone, tint = 1.0 + 0.1 * rng.standard_normal(), 0.5 + 0.05 * rng.standard_normal()
            # two pieces, the outer one hanging
            half = at + way * long_ * 0.55
            b.leaf(at, way, leaf_facing(way, rng, 0.25), long_ * 0.62, size * 0.022, "narrow", tone, tint)
            hang = unit(way - np.array([0.0, 0.7 + 0.3 * rng.random(), 0.0]))
            b.leaf(half - way * long_ * 0.12, hang, leaf_facing(hang, rng, 0.3), long_ * 0.6, size * 0.018, "narrow", tone * 0.92, tint)
    return b


def cypress(rng, size):
    """A cypress's or a juniper's side: upright plumes of tiny scales, close set."""
    b = Branch()
    for k in range(230):
        x = size * 0.42 * (2.0 * rng.random() - 1.0)
        y0 = size * 0.74 * rng.random()
        z = 0.12 * size * rng.standard_normal()
        length = size * (0.2 + 0.12 * rng.random())
        pts, w2 = grow_twig(b, np.array([x, y0, z]), unit(np.array([0.25 * x / size + 0.12 * rng.standard_normal(), 1.0, 0.1 * rng.standard_normal()])), length, 0.003 * size, 0.15, rng, 5)
        tone, tint = 1.0 + 0.14 * rng.standard_normal(), 0.5 + 0.07 * rng.standard_normal()
        for q in range(60):
            f = 0.999 * rng.random() * (len(pts) - 1)
            i = int(f)
            at = pts[i] + (pts[i + 1] - pts[i]) * (f - i)
            turn = across(w2[i], rng)
            way = unit(w2[i] * 0.85 + turn * 0.6)
            taper = 1.0 - 0.55 * f / (len(pts) - 1)
            b.leaf(at, way, leaf_facing(way, rng, 0.5), size * 0.05 * taper * (0.8 + 0.4 * rng.random()), size * 0.012, "narrow", tone * (0.9 + 0.2 * f / (len(pts) - 1)), tint)
    return b


def bough(rng, make, size, sprays, wide=0.5, heads=11, open_=0.0):
    """A whole bough, size metres across its card: a limb forking from the card's foot to its heads, the heads spread
    over a dome from its foot to its top (a spiral, so none lies bare), each head a lump of sprays (each made by make)
    standing out from it, the upper lumps nearer the viewer and lit. open_: how far the lumps are kept apart, the sky
    between them."""
    b = Branch()
    centre = np.array([0.0, 0.52 * size, 0.0])
    at_heads = [centre + np.array([0.0, 0.05 * size, 0.16 * size])]
    for k in range(heads):
        r = 0.36 * size * math.sqrt((k + 0.7) / heads)
        a = k * 2.39996 + 0.35 * rng.standard_normal()
        dome = 0.2 * size * (1.0 - (r / (0.36 * size)) ** 2)
        at_heads.append(centre + np.array([wide / 0.5 * r * math.cos(a), r * math.sin(a), dome - 0.06 * size + 0.05 * size * rng.standard_normal()]))
    base = np.array([0.0, 0.0, -0.12 * size])
    for h in at_heads:
        mid = base + (h - base) * 0.6 + np.array([0.0, 0.0, -0.05 * size]) + 0.03 * size * rng.standard_normal(3)
        # (drawn from under the leaves only: nothing bare at the card's foot, where it would hang in the air)
        start = base + (mid - base) * (0.62 + 0.2 * rng.random())
        b.twigs.append((start, mid, 0.005 * size, 0.0042 * size))
        b.twigs.append((mid, h, 0.0042 * size, 0.002 * size))
    tone_of = [1.0 + 0.1 * rng.standard_normal() for _ in at_heads]
    for k in range(sprays):
        q = k % len(at_heads)
        h = at_heads[q]
        away = unit(h - centre + np.array([0.0, 0.0, 0.08 * size]))
        out = unit(rng.standard_normal(3) * np.array([1.0, 0.85, 0.7]) + np.array([0.0, 0.3, 0.3]) + 0.75 * away)
        at = h - out * (0.05 - 0.04 * open_) * size + 0.02 * size * rng.standard_normal(3)
        z = unit(np.array([0.0, 0.45, 1.0]) + 0.5 * rng.standard_normal(3))
        z = unit(z - out * float(np.dot(z, out)))
        b.put(make(rng), at, np.cross(out, z), out, z, 0.75 + 0.35 * rng.random(), tone_of[q] * (1.0 + 0.07 * rng.standard_normal()))
    return b



# ---- winter ---------------------------------------------------------------------------------------------------------

def bare(rng, size, sides, thin=1.0, droop=0.0, fan=0.9, fine=3, crook=0.35, snow=0.0):
    """A branch end with its leaves down: a stem, side twigs, twigs off those and spurs off those, thin at their ends.
    snow: how thick it lies along them, in metres; nought for none."""
    b = Branch()
    b.under = "twig" if snow > 0.0 else None

    def one(at, way, length, radius, depth):
        pts, ways = grow_twig(b, at, way, length, radius, crook * rng.standard_normal(), rng, 9 if depth == 0 else 6)
        if droop > 0.0:
            # (hung: each point let down by how far it is along)
            n = len(pts)
            drop = [np.array([0.0, -droop * length * (j / (n - 1)) ** 2 * (0.3 if depth == 0 else 0.8), 0.0]) for j in range(n)]
            del b.twigs[-(n - 1):]
            pts = [p + d for p, d in zip(pts, drop)]
            for j in range(n - 1):
                f0, f1 = 1.0 - 0.75 * j / (n - 1), 1.0 - 0.75 * (j + 1) / (n - 1)
                b.twigs.append((pts[j], pts[j + 1], radius * f0, radius * f1))
        if snow > 0.0:
            for j in range(len(pts) - 1):
                level = 1.0 - abs(float(unit(pts[j + 1] - pts[j])[1])) ** 3
                if level < 0.3 or rng.random() < (0.15 if depth < 2 else 0.5):
                    continue
                up = np.array([0.0, 0.9 * radius + 0.9 * snow, 0.012])
                w = snow * (0.55 + 0.7 * rng.random()) * (1.0 if depth < 2 else 0.75) * (0.55 + 0.45 * level)
                b.snow.append((pts[j] + up, pts[j + 1] + up, w, w * 0.9, 1.0 + 0.05 * rng.standard_normal()))
        if depth >= fine:
            return
        count = sides if depth == 0 else max(3, int(sides * 0.62))
        for k in range(count):
            t = (0.12 if depth == 0 else 0.2) + 0.78 * (k + 0.7 * rng.random()) / count
            i = min(len(pts) - 2, int(t * (len(pts) - 1)))
            s = 1.0 if k % 2 == 0 else -1.0
            w = ways[i]
            aside = unit(np.cross(w, np.array([0.0, 0.0, 1.0])))
            out = unit(w * (0.75 + 0.25 * rng.random()) + aside * (s * fan * (0.7 + 0.6 * rng.random())) + np.array([0.0, 0.1, 0.55 * rng.standard_normal()]))
            one(pts[i], out, length * (0.62 - 0.3 * t) * (0.75 + 0.5 * rng.random()), radius * 0.6, depth + 1)

    one(np.zeros(3), unit(np.array([0.06 * rng.standard_normal(), 1.0, 0.0])), size * 0.88, 0.009 * size * thin, 0)
    return b


def bare_bough(rng, size=4.6, heads=9, snow=0.0):
    """A whole bough with its leaves down: limbs from under its foot fanning to its heads, bare twigs on each."""
    b = Branch()
    b.under = "twig" if snow > 0.0 else None
    base = np.array([0.0, 0.0, 0.0])
    for k in range(heads):
        a = 0.5 * math.pi + (k / (heads - 1) - 0.5) * 2.3 + 0.12 * rng.standard_normal()
        long_ = size * (0.42 + 0.2 * rng.random()) * (0.72 + 0.28 * math.sin(a))
        out = unit(np.array([math.cos(a), max(0.12, math.sin(a)), 0.4 * rng.standard_normal()]))
        z = unit(np.array([0.0, 0.1, 1.0]) + 0.3 * rng.standard_normal(3))
        z = unit(z - out * float(np.dot(z, out)))
        start = base + out * (0.16 * size * rng.random())
        b.put(bare(rng, 1.0, 9, thin=0.72, fine=3, crook=0.45, snow=snow / long_), start, np.cross(out, z), out, z, long_ * 1.05, 1.0 + 0.1 * rng.standard_normal())
        far = base + out * long_ * (0.5 + 0.3 * rng.random())
        out2 = unit(out + np.array([0.3 * rng.standard_normal(), 0.5, 0.3 * rng.standard_normal()]))
        z2 = unit(z - out2 * float(np.dot(z, out2)))
        b.put(bare(rng, 1.0, 9, thin=0.6, fine=3, crook=0.45, snow=snow / (0.5 * size)), far, np.cross(out2, z2), out2, z2, 0.42 * size * (0.8 + 0.4 * rng.random()), 1.0 + 0.1 * rng.standard_normal())
    return b


def snowed(b, rng, thick, share):
    """Snow along a fir's twigs: pads as wide as the needles are long, broken here and there, the needles' tips dark
    round them."""
    b.under = "fir"
    for a, c, r0, r1 in list(b.twigs):
        if rng.random() > share:
            continue
        w = thick * (0.6 + 0.7 * rng.random())
        up = np.array([0.0, 0.012, 0.035])
        b.snow.append((a + up, c + up, w, w * 0.85, 1.0 + 0.05 * rng.standard_normal()))
    return b


def fir_limb(rng, snow=0.0, size=3.6):
    """A spruce's whole limb from above: a long stem, its side fronds paired and shortening to the tip, hanging a
    little, over one another."""
    b = Branch()
    stem, ways = grow_twig(b, np.zeros(3), np.array([0.0, 1.0, 0.0]), size * 0.9, 0.012 * size, 0.15 * rng.standard_normal(), rng, 14)
    n = 11
    for k in range(n):
        t = 0.03 + 0.9 * (k + 0.3 * rng.random()) / n
        i = min(len(stem) - 2, int(t * (len(stem) - 1)))
        for s in (-1.0, 1.0):
            reach = size * (0.46 * (1.0 - t) ** 0.7 + 0.1) * (0.8 + 0.4 * rng.random())
            out = unit(np.array([s, 0.62 + 0.3 * rng.random(), -0.12 + 0.2 * rng.standard_normal()]))
            z = unit(np.array([0.12 * s, 0.1, 1.0]) + 0.22 * rng.standard_normal(3))
            z = unit(z - out * float(np.dot(z, out)))
            one = conifer(rng, 1.0, 0.055 / reach * 1.1)
            if snow > 0.0:
                snowed(one, rng, snow / reach, 0.4)
            b.put(one, stem[i] + np.array([0.0, 0.0, 0.05 * rng.random()]), np.cross(out, z), out, z, reach, 1.0 + 0.1 * rng.standard_normal())
    tip = conifer(rng, 1.0, 0.055 / (0.4 * size))
    if snow > 0.0:
        snowed(tip, rng, snow / (0.4 * size), 0.4)
        b.under = "fir"
    b.put(tip, stem[-4], np.array([1.0, 0, 0]), np.array([0, 1.0, 0]), np.array([0, 0, 1.0]), 0.4 * size, 1.0)
    return b


# ---- the spruces of the trial "filmtrees" ---------------------------------------------------------------------------

def brush(b, pts, ways, needle, rng, tone, tint, step=0.0042):
    """A shoot set close with short needles on its two sides and over it, as a spruce's are: from two metres a soft rod,
    not a row of leaves."""
    lengths = [float(np.linalg.norm(q - p)) for p, q in zip(pts[:-1], pts[1:])]
    for k in range(max(4, int(sum(lengths) / step))):
        f = min(0.999, (k + rng.random()) * step / max(1e-6, sum(lengths))) * (len(pts) - 1)
        i = int(f)
        at, w = pts[i] + (pts[i + 1] - pts[i]) * (f - i), ways[i]
        aside = unit(np.cross(w, np.array([0.0, 0.0, 1.0])))
        for s in (-1.0, 1.0):
            turn = unit(aside * s + np.array([0.0, 0.0, 0.9 * rng.standard_normal()]))
            open_ = 0.75 + 0.3 * rng.random()
            way = unit(w * math.cos(open_) + turn * math.sin(open_))
            # (young needles, at the shoot's end, are the paler)
            b.leaf(at, way, leaf_facing(way, rng, 0.45), needle * (0.75 + 0.45 * rng.random()), needle * 0.15, "needle",
                   tone * (0.94 + 0.2 * f / (len(pts) - 1) + 0.1 * rng.standard_normal()), tint)


def spruce(rng, size=4.0, branches=19, needle=0.034, snow=0.0, shoots_apart=0.07, hang=0.2):
    """A spruce's limb as long as its card is on the tree: a stem, side branches one over the next with the sky between
    their ends, each combed with short shoots that hang a little, every shoot a brush of needles. Drawn at its own size:
    conifer's, made for a card half as long, had needles as long as a hand. snow: how thick it lies on it, metres."""
    b = Branch()
    stem, ways = grow_twig(b, np.zeros(3), np.array([0.0, 1.0, 0.0]), size * 0.93, 0.0065 * size, 0.16 * rng.standard_normal(), rng, 16)
    brush(b, stem[8:], ways[8:], needle, rng, 1.0, 0.5)
    runs = []
    for k in range(branches):
        for s in (-1.0, 1.0):
            t = 0.05 + 0.88 * (k + 0.55 * rng.random() + (0.25 if s > 0.0 else 0.0)) / branches
            i = min(len(stem) - 2, int(t * (len(stem) - 1)))
            long_ = size * (0.44 * (1.0 - t) ** 0.8 + 0.05) * (0.72 + 0.42 * rng.random()) * (0.75 + 0.25 * min(1.0, t / 0.12))
            out = unit(np.array([s, 0.5 + 0.35 * rng.random() + 0.35 * t, 0.2 * rng.standard_normal()]))
            pts, w2 = grow_twig(b, stem[i], out, long_, 0.0028 * size, 0.18 * rng.standard_normal(), rng, 9)
            del b.twigs[-9:]
            pts = [p - np.array([0.0, hang * (j / 9.0) ** 2 * long_, 0.0]) for j, p in enumerate(pts)]
            for j in range(9):
                b.twigs.append((pts[j], pts[j + 1], 0.0028 * size * (1.0 - 0.08 * j), 0.0028 * size * (1.0 - 0.08 * (j + 1))))
            tone, tint = 1.0 + 0.13 * rng.standard_normal(), 0.5 + 0.08 * rng.standard_normal()
            brush(b, pts[2:], w2[2:], needle, rng, tone, tint)
            runs.append((pts, long_))
            for q in range(int(long_ * 0.86 / shoots_apart)):
                f = min(0.96, 0.12 + (q + 0.5 * rng.random()) * shoots_apart / long_) * 9.0
                j = min(8, int(f))
                s2 = 1.0 if q % 2 == 0 else -1.0
                side = unit(np.cross(w2[j], np.array([0.0, 0.0, 1.0])))
                way = unit(w2[j] * 0.75 + side * (0.85 * s2) + np.array([0.0, -0.18, 0.25 * rng.standard_normal()]))
                p3, w3 = grow_twig(b, pts[j] + (pts[j + 1] - pts[j]) * (f - j), way, (0.018 * size + 0.3 * long_ * (1.0 - f / 9.0)) * (0.7 + 0.6 * rng.random()), 0.0014 * size, 0.2 * rng.standard_normal(), rng, 4)
                brush(b, p3, w3, needle, rng, tone * (1.0 + 0.07 * rng.standard_normal()), tint)
                runs.append((p3, 0.0))
    if snow > 0.0:
        # (it lies along the branches and on some of the shoots in small clots, thick here and gone there, the needles dark
        # round it: drawn as one even band a twig, it is a white worm)
        b.under = "fir"
        for pts, long_ in runs:
            main = long_ > 0.0
            if rng.random() > (0.9 if main else 0.5):
                continue
            whole = float(np.linalg.norm(pts[-1] - pts[0]))
            turn, fine = 6.28 * rng.random(), 9.0 + 5.0 * rng.random()
            for q in range(int(whole * 0.92 / (0.45 * snow))):
                f = (q + rng.random()) * 0.45 * snow / whole
                lies = 0.5 + 0.5 * math.sin(turn + fine * f * (1.0 if main else 0.6)) + 0.35 * rng.standard_normal()
                if lies < (0.42 if main else 0.55):
                    continue
                g = min(0.999, f + 0.04) * (len(pts) - 1)
                i = int(g)
                w = snow * (0.28 + 0.5 * min(1.2, lies)) * (0.6 + 0.6 * rng.random()) * (1.0 if main else 0.75)
                at = pts[i] + (pts[i + 1] - pts[i]) * (g - i) + np.array([0.35 * snow * rng.standard_normal(), 0.012 + 0.3 * snow * rng.standard_normal(), 0.03])
                along = unit(pts[i + 1] - pts[i] + 0.25 * whole / (len(pts) - 1) * rng.standard_normal(3)) * (w * (0.3 + 0.9 * rng.random()))
                b.snow.append((at - along, at + along, w, w * (0.55 + 0.4 * rng.random()), 1.0 + 0.07 * rng.standard_normal()))
    return b


def spruce_tiers(rng, size=6.4):
    """A piece of a spruce's side seen from far off: its limbs' ends in tiers, each over the dark of the one above."""
    b = Branch()
    for row in range(6):
        high = 0.02 + 0.135 * row
        wide = 0.47 * (1.0 - 0.13 * row)
        count = 6 - row // 2
        for k in range(count):
            x = wide * size * (2.0 * (k + 0.5 * (row % 2) * 0.6 + 0.35 * rng.random()) / count - 0.86)
            out = unit(np.array([0.55 * x / (wide * size) + 0.2 * rng.standard_normal(), 0.75 + 0.25 * rng.random(), 0.35]))
            z = unit(np.array([0.0, -0.35, 1.0]) + 0.2 * rng.standard_normal(3))
            z = unit(z - out * float(np.dot(z, out)))
            long_ = size * (0.36 - 0.02 * row) * (0.8 + 0.35 * rng.random())
            b.put(spruce(rng, 1.0, 12, 0.042 / long_, shoots_apart=0.05, hang=0.4), np.array([x * 0.72, high * size + 0.03 * size * rng.standard_normal(), 0.25 * (6 - row) / 6.0]),
                  np.cross(out, z), out, z, long_, 1.0 + 0.12 * rng.standard_normal())
    return b


# ---- warmer lands ---------------------------------------------------------------------------------------------------

def shoots(rng, size=2.4):
    """A willow's hanging shoots: long whips side by side from the card's foot, which hangs uppermost, a narrow leaf at
    every few centimetres on each."""
    b = Branch()
    for k in range(64):
        x0 = 0.12 * size * rng.standard_normal()
        lean = 0.32 * x0 / (0.12 * size) * 0.5 + 0.1 * rng.standard_normal()
        length = size * (0.45 + 0.5 * rng.random())
        pts, ways = grow_twig(b, np.array([x0, 0.12 * size * rng.random(), 0.12 * size * rng.standard_normal()]), unit(np.array([lean, 1.0, 0.1 * rng.standard_normal()])), length, 0.0022 * size, 0.12, rng, 10)
        tone, tint = 1.0 + 0.12 * rng.standard_normal(), 0.5 + 0.08 * rng.standard_normal()
        n = int(length / 0.03)
        for q in range(n):
            f = 0.999 * (q + rng.random()) / n * (len(pts) - 1)
            i = int(f)
            at = pts[i] + (pts[i + 1] - pts[i]) * (f - i)
            s = 1.0 if q % 2 == 0 else -1.0
            way = unit(ways[i] * 0.85 + np.array([0.5 * s, 0.0, 0.0]) + 0.22 * rng.standard_normal(3))
            b.leaf(at, way, leaf_facing(way, rng, 0.5), 0.12 * (0.75 + 0.5 * rng.random()), 0.026, "narrow", tone, tint)
    return b


def big_leaves(rng, size=1.7, leaf=0.27):
    """A jungle tree's branch end: big leathery leaves in whorls at the ends of a few stout twigs."""
    b = Branch()
    stem, ways = grow_twig(b, np.zeros(3), np.array([0.0, 1.0, 0.0]), size * 0.72, 0.01 * size, 0.3 * rng.standard_normal(), rng, 9)
    ends = [(stem[-1], ways[-1])]
    for k in range(13):
        t = 0.1 + 0.8 * (k + 0.5 * rng.random()) / 13
        i = min(len(stem) - 2, int(t * (len(stem) - 1)))
        s = 1.0 if k % 2 == 0 else -1.0
        out = unit(np.array([s * (0.8 + 0.4 * rng.random()), 0.55 + 0.3 * rng.random(), 0.6 * rng.standard_normal()]))
        pts, w2 = grow_twig(b, stem[i], out, size * (0.44 - 0.22 * t) * (0.8 + 0.4 * rng.random()), 0.006 * size, 0.3, rng, 6)
        ends.append((pts[-1], w2[-1]))
        ends.append((pts[3], w2[3]))
    for at, way in ends:
        tone, tint = 1.0 + 0.12 * rng.standard_normal(), 0.5 + 0.08 * rng.standard_normal()
        for q in range(7):
            turn = across(way, rng)
            open_ = 0.7 + 0.6 * rng.random()
            lw = unit(way * math.cos(open_) + turn * math.sin(open_) - np.array([0.0, 0.25 * rng.random(), 0.0]))
            length = leaf * (0.7 + 0.5 * rng.random())
            b.leaf(at, lw, leaf_facing(lw, rng, 0.42), length, length * 0.42, "oval", tone * (1.0 + 0.08 * rng.standard_normal()), tint)
    return b


def coconut(rng, size=4.6):
    """A coconut palm's leaf: its rib up the card, its leaflets long, close and hanging, the whole feather full."""
    b = Branch()
    stem = [np.array([0.0, size * 0.95 * j / 16.0, 0.0]) for j in range(17)]
    for j in range(16):
        b.twigs.append((stem[j], stem[j + 1], 0.011 * size * (1.0 - 0.045 * j), 0.011 * size * (1.0 - 0.045 * (j + 1))))
    n = 84
    for k in range(n):
        t = 0.12 + 0.875 * k / n
        f = t * (len(stem) - 1)
        i = min(len(stem) - 2, int(f))
        at = stem[i] + (stem[i + 1] - stem[i]) * (f - i)
        long_ = size * 0.36 * min(1.0, 1.9 * (1.02 - t)) ** 0.6 * min(1.0, 0.45 + 2.2 * (t - 0.1)) * (0.85 + 0.25 * rng.random())
        for s in (-1.0, 1.0):
            if rng.random() < 0.07:
                continue
            way = unit(np.array([s, 0.5 + 0.25 * rng.random(), 0.18 * rng.standard_normal()]))
            tone, tint = 1.0 + 0.13 * rng.standard_normal(), 0.5 + 0.06 * rng.standard_normal()
            b.leaf(at, way, leaf_facing(way, rng, 0.3), long_ * 0.66, size * 0.0165, "narrow", tone, tint)
            hang = unit(way + np.array([0.0, 0.35 - 0.6 * rng.random(), 0.0]))
            b.leaf(at + way * long_ * 0.42, hang, leaf_facing(hang, rng, 0.35), long_ * 0.6, size * 0.014, "narrow", tone * 0.93, tint)
    return b


def bamboo(rng, size=2.2):
    """A bamboo culm's side: thin branches climbing off it, narrow leaves in hands at their ends, hanging."""
    b = Branch()
    for k in range(52):
        x = size * 0.36 * (2.0 * rng.random() - 1.0)
        y = size * (0.06 + 0.74 * rng.random())
        at = np.array([x * 0.55, y, 0.14 * size * rng.standard_normal()])
        out = unit(np.array([1.3 * x / (0.36 * size) + 0.3 * rng.standard_normal(), 0.75 + 0.3 * rng.random(), 0.3 * rng.standard_normal()]))
        pts, w2 = grow_twig(b, at, out, size * (0.16 + 0.1 * rng.random()), 0.0025 * size, 0.6, rng, 5)
        tone, tint = 1.0 + 0.13 * rng.standard_normal(), 0.5 + 0.09 * rng.standard_normal()
        for j in (2, 3, 4, 5):
            for q in range(4):
                way = unit(w2[j] * 0.6 + across(w2[j], rng) * 0.7 - np.array([0.0, 0.3 + 0.6 * rng.random(), 0.0]))
                b.leaf(pts[j], way, leaf_facing(way, rng, 0.45), 0.2 * (0.7 + 0.5 * rng.random()), 0.03, "narrow", tone, tint)
    b.twigs.append((np.array([0.0, 0.0, -0.2]), np.array([0.06 * size, 0.9 * size, -0.2]), 0.008 * size, 0.003 * size))
    return b


# ---- drawing --------------------------------------------------------------------------------------------------------

def fit(b, size, margin=0.015, whole=False):
    """What makes a branch fill its card: metres to the card's share, its foot at the bottom middle; a whole bough, which
    is hung by its middle, has its leaves in the middle of the card. (No leaf is cut by
    the card's rim but one in a thousand: a straight edge of leaves gives a card away.)"""
    pts = np.array([l[0] + l[1] * l[3] for l in b.leaves] or [t[1] for t in b.twigs])
    lo, hi = np.percentile(pts, 0.1, axis=0), np.percentile(pts, 99.9, axis=0)
    low = lo[1] if whole else min(0.0, lo[1])
    span = max(hi[0] - lo[0], hi[1] - low)
    if whole:
        low -= 0.5 * (span - (hi[1] - low))
    return (1.0 - 2.0 * margin) / span, 0.5 * (hi[0] + lo[0]), low


def draw(b, size, deep_dark=0.55, near_dark=0.6, twig_tone=0.45, midrib=True, whole=False):
    """The branch seen from the front: (value, warm, alpha), size x size."""
    S = size * SS
    scale, mid, low = fit(b, size, whole=whole)
    k = scale * S

    def at(p):
        return ((p[0] - mid) * k + 0.5 * S, S * (1.0 - 0.015) - (p[1] - low) * k)

    zs = np.array([l[0][2] + 0.5 * l[1][2] * l[3] for l in b.leaves] or [t[1][2] for t in b.twigs])
    bare_ = not b.leaves
    z0, z1 = np.percentile(zs, 2), np.percentile(zs, 98)
    span = max(1e-6, z1 - z0)
    alpha, value = Image.new("L", (S, S), 0), Image.new("L", (S, S), 0)
    warm, depth = Image.new("L", (S, S), 128), Image.new("L", (S, S), 0)
    white = Image.new("L", (S, S), 0)
    # (the way each leaf's face looks off the card's own: to its right and to its tip)
    aside, along = Image.new("L", (S, S), 128), Image.new("L", (S, S), 128)
    da, dv, dw, dz, ds, dx, dy = (ImageDraw.Draw(i) for i in (alpha, value, warm, depth, white, aside, along))
    things = []
    for l in b.leaves:
        things.append((l[0][2] + 0.5 * l[1][2] * l[3], 0, l))
    for t in b.twigs:
        things.append((0.5 * (t[0][2] + t[1][2]), 1, t))
    for w in b.snow:
        things.append((0.5 * (w[0][2] + w[1][2]) + 0.004, 2, w))
    things.sort(key=lambda q: q[0])
    for z, what, one in things:
        d = float(np.clip((z - z0) / span, 0.0, 1.0))
        zb = int(40 + 215 * d)
        if what == 1:
            a, c, r0, r1 = one
            pa, pc = at(a), at(c)
            # (bare twigs are the whole picture: none thinner than the picture can hold)
            w = max(1.15 * SS if bare_ else 1.0, (r0 + r1) * k)
            line = [pa, pc]
            if bare_:
                run = unit(c - a)
                twig_tone = 0.62 + 0.3 * abs(float(run[0])) + 0.12 * float(rng_of(a))
            iw = max(1, int(round(w)))
            da.line(line, fill=255, width=iw)
            dv.line(line, fill=int(128 * twig_tone * (0.8 + 0.4 * d)), width=iw)
            dw.line(line, fill=128 if bare_ else 215, width=iw)
            dz.line(line, fill=zb, width=iw)
            ds.line(line, fill=0, width=iw)
            dx.line(line, fill=128, width=iw)
            dy.line(line, fill=128, width=iw)
            continue
        if what == 2:
            a, c, w0, w1, tone = one
            pa, pc = at(a), at(c)
            iw = max(int(1.2 * SS), int(round((w0 + w1) * k)))
            v = int(np.clip(128 * tone * (0.9 + 0.12 * d), 8, 250))
            for dr, f in ((da, 255), (dv, v), (dw, 128), (dz, zb), (ds, 255), (dx, 128), (dy, 128)):
                dr.line([pa, pc], fill=f, width=iw)
                for p, wd in ((pa, iw), (pc, iw)):
                    r = 0.5 * wd
                    dr.ellipse([p[0] - r, p[1] - r, p[0] + r, p[1] + r], fill=f)
            continue
        foot, way, normal, length, width, kind, tone, tint = one
        side = np.cross(way, normal)
        half = HALVES[kind]
        fold = 0.32 if kind != "needle" else 0.0
        poly_all = []
        for s in (-1.0, 1.0):
            n = unit(normal + fold * s * side)
            # (a leaf that has turned its back is seen from its back: its face as the eye has it)
            faces = n if n[2] >= 0.0 else -n
            leans = [int(np.clip(round(127.5 + 127.5 * float(c)), 0, 255)) for c in faces[:2]]
            lit = float(np.dot(n, LIGHT))
            v = tone * (0.42 + 0.72 * max(0.0, lit) + (0.12 if lit < 0.0 else 0.0))
            edge = [foot + way * (length * u) + (side * s - normal * fold * 0.5) * (0.5 * width * o) for u, o in half]
            poly = [at(p) for p in edge]
            if kind == "needle":
                poly_all += poly if s > 0 else poly[::-1]
                if s > 0:
                    vv = int(np.clip(128 * v, 8, 250))
                    da.polygon(poly_all, fill=255)
                    dv.polygon(poly_all, fill=vv)
                    dw.polygon(poly_all, fill=int(np.clip(tint, 0.1, 0.9) * 255))
                    dz.polygon(poly_all, fill=zb)
                    ds.polygon(poly_all, fill=0)
                    dx.polygon(poly_all, fill=leans[0])
                    dy.polygon(poly_all, fill=leans[1])
                continue
            vv = int(np.clip(128 * v, 8, 250))
            da.polygon(poly, fill=255)
            dv.polygon(poly, fill=vv)
            dw.polygon(poly, fill=int(np.clip(tint, 0.1, 0.9) * 255))
            dz.polygon(poly, fill=zb)
            dx.polygon(poly, fill=leans[0])
            dy.polygon(poly, fill=leans[1])
        if midrib and length * k > 24 * SS / 3 and kind != "needle":
            dv.line([at(foot), at(foot + way * length * 0.92)], fill=int(np.clip(128 * tone * 1.22, 8, 250)), width=max(1, SS // 2))
    # what lies deep between others is dark: how far each place is behind the mean of what is round it, near and wide
    a = np.asarray(alpha, dtype=np.float32) / 255.0
    q = size  # (worked out at the picture's own size)
    aS = np.asarray(alpha.resize((q, q), Image.BOX), dtype=np.float32) / 255.0
    zf = Image.fromarray(np.uint8(np.asarray(depth, dtype=np.float32) * a))
    zS = np.asarray(zf.resize((q, q), Image.BOX), dtype=np.float32) / 255.0
    zS = np.where(aS > 0.05, zS / np.maximum(aS, 0.05), 0.0)

    def round_about(px):
        num = np.asarray(Image.fromarray(np.uint8(np.clip(zS * aS, 0, 1) * 255)).filter(ImageFilter.GaussianBlur(px)), dtype=np.float32) / 255.0
        den = np.asarray(Image.fromarray(np.uint8(aS * 255)).filter(ImageFilter.GaussianBlur(px)), dtype=np.float32) / 255.0
        return num / np.maximum(den, 0.02), den

    near, _ = round_about(size * 0.012)
    wide, _ = round_about(size * 0.06)
    shade = 1.0 - near_dark * np.clip((near - zS) * 1.6, 0.0, 0.7) - deep_dark * np.clip((wide - zS) * 1.1, 0.0, 0.8) - 0.22 * (1.0 - zS)
    shade = np.clip(shade, 0.3, 1.1)
    v = np.where(a > 0.5, np.asarray(value, dtype=np.float32), 0.0)
    w = np.where(a > 0.5, np.asarray(warm, dtype=np.float32), 0.0)
    small = lambda arr: np.asarray(Image.fromarray(arr.astype(np.float32), "F").resize((size, size), Image.BOX), dtype=np.float32)
    cover = small(np.where(a > 0.5, 1.0, 0.0))
    v = small(v) / np.maximum(cover, 1e-3) / 255.0
    w = small(w) / np.maximum(cover, 1e-3) / 255.0
    snow = small(np.where(a > 0.5, np.asarray(white, dtype=np.float32), 0.0)) / np.maximum(cover, 1e-3) / 255.0
    lean = [small(np.where(a > 0.5, np.asarray(i, dtype=np.float32) - 127.5, 0.0)) / np.maximum(cover, 1e-3) / 127.5 for i in (aside, along)]
    return v * shade, np.where(cover > 0.02, w, 0.5), cover, snow, shade, np.stack(lean, axis=-1)


def rng_of(p):
    """A number from 0 to 1 that goes with a place."""
    return math.modf(abs(math.sin(float(p[0]) * 127.1 + float(p[1]) * 311.7 + float(p[2]) * 74.7)) * 43758.5453)[0]


def dilate_into_clear(rgb, alpha, steps=40):
    """The colour between the leaves: each clear pixel takes its nearest leaf's (grown out a pixel at a time), so the
    smaller pictures keep the leaves' colour at their edges; beyond that the cell's mean."""
    have = alpha > 0.4
    mean = rgb[have].mean(axis=0) if have.any() else np.array([0.5, 0.5, 0.5])
    out = rgb.copy()
    for _ in range(steps):
        if have.all():
            break
        acc = np.zeros_like(out)
        cnt = np.zeros(have.shape, dtype=np.float32)
        for dy, dx in ((0, 1), (0, -1), (1, 0), (-1, 0)):
            sh = np.zeros_like(have)
            src = np.zeros_like(out)
            ys, yd = (slice(max(0, -dy), have.shape[0] - max(0, dy)), slice(max(0, dy), have.shape[0] - max(0, -dy)))
            xs, xd = (slice(max(0, -dx), have.shape[1] - max(0, dx)), slice(max(0, dx), have.shape[1] - max(0, -dx)))
            sh[yd, xd] = have[ys, xs]
            src[yd, xd] = out[ys, xs]
            acc += src * sh[..., None]
            cnt += sh
        grow = (~have) & (cnt > 0)
        out[grow] = acc[grow] / cnt[grow][:, None]
        have = have | grow
    out[~have] = mean
    return out


def oak(rng):
    return broadleaf(rng, "oak", 1.5, 0.125, 0.075, 11, 15, bunch=0.45)


def oval(rng):
    return broadleaf(rng, "oval", 1.4, 0.095, 0.055, 13, 17)


def airy(rng):
    return broadleaf(rng, "small", 1.5, 0.075, 0.052, 12, 17, droop=0.22, fan=0.8)


CELLS = [
    ("oak", lambda r: broadleaf(r, "oak", 1.4, 0.13, 0.08, 14, 19, bunch=0.4)),
    ("round", lambda r: broadleaf(r, "round", 1.2, 0.115, 0.1, 12, 14)),
    ("oval", lambda r: broadleaf(r, "oval", 1.3, 0.1, 0.058, 15, 20)),
    ("thorn", lambda r: broadleaf(r, "thorn", 1.0, 0.055, 0.045, 17, 25, fan=1.0)),
    ("ash", lambda r: broadleaf(r, "narrow", 1.5, 0.24, 0.0, 9, 6, feather=5, bunch=0.3)),
    ("birch", lambda r: broadleaf(r, "small", 1.4, 0.07, 0.05, 15, 22, droop=0.25, fan=0.8)),
    ("fir", lambda r: conifer(r, 1.3, 0.05)),
    ("pine", lambda r: pine(r)),
    ("bough", lambda r: bough(r, oak, 4.6, 48, open_=0.5)),
    ("bough2", lambda r: bough(r, oval, 4.6, 48, heads=12, open_=0.5)),
    ("airybough", lambda r: bough(r, airy, 4.6, 40, heads=11, open_=1.0)),
    ("firbough", lambda r: fir_bough(r)),
    ("olive", lambda r: broadleaf(r, "narrow", 1.2, 0.075, 0.02, 16, 26, fan=0.85, droop=0.08)),
    ("olivebough", lambda r: bough(r, lambda q: broadleaf(q, "narrow", 1.2, 0.09, 0.027, 11, 18, droop=0.1), 3.6, 52, heads=11)),
    ("palm", lambda r: palm(r, 4.0)),
    ("cypress", lambda r: cypress(r, 2.4)),
    ("twigs", lambda r: bare(r, 1.7, 13)),
    ("twigbough", lambda r: bare_bough(r)),
    ("birchtwigs", lambda r: bare(r, 1.7, 16, thin=0.75, droop=0.5, fan=0.6)),
    ("thorntwigs", lambda r: bare(r, 1.1, 19, thin=1.0, fan=1.15, crook=0.6)),
    ("snowfir", lambda r: snowed(conifer(r, 1.3, 0.05), r, 0.019, 0.42)),
    ("snowfirlimb", lambda r: fir_limb(r, snow=0.027)),
    ("shoots", lambda r: shoots(r)),
    ("bigleaf", lambda r: big_leaves(r)),
    ("bigbough", lambda r: bough(r, lambda q: big_leaves(q, 1.5, 0.3), 5.2, 44, heads=11, open_=0.5)),
    ("coconut", lambda r: coconut(r)),
    ("bamboo", lambda r: bamboo(r)),
    ("firlimb", lambda r: fir_limb(r)),
    ("snowtwigs", lambda r: bare(r, 1.7, 13, snow=0.0065)),
    ("snowtwigbough", lambda r: bare_bough(r, snow=0.013)),
    ("snowthorn", lambda r: bare(r, 1.1, 19, thin=1.0, fan=1.15, crook=0.6, snow=0.0045)),
    ("pinebough", lambda r: bough(r, lambda q: pine(q), 4.2, 22, heads=10, open_=0.6)),
]


def fir_bough(rng):
    """A fir's tier from the side: fronds hanging one over another from a limb, wide at the foot."""
    b = Branch()
    size = 4.4
    for k in range(26):
        t = (k + rng.random()) / 26
        y = size * (0.1 + 0.78 * t)
        reach = size * 0.5 * (1.0 - 0.72 * t)
        x = reach * (2.0 * rng.random() - 1.0) * 0.55
        s = 1.0 if x > 0 else -1.0
        out = unit(np.array([s * (0.5 + 0.9 * abs(x) / max(0.1, reach)), -0.25 - 0.35 * rng.random(), 0.5 + 0.4 * rng.random()]))
        zf = unit(np.array([0.0, 0.75, 0.65]) + 0.25 * rng.standard_normal(3))
        zf = unit(zf - out * float(np.dot(zf, out)))
        b.put(conifer(rng, 1.7, 0.07), np.array([x * 0.5, y, 0.35 * size * rng.random() * (1.0 - t)]), np.cross(out, zf), out, zf, (1.05 - 0.45 * t), 1.0 + 0.1 * rng.standard_normal())
    b.twigs.append((np.array([0.0, size * 0.12, -0.3]), np.array([0.0, size * 0.84, -0.1]), 0.045, 0.015))
    return b


def tufted(rng, make, size, heads=44, per=5, scale=0.5, wide=1.0, round_=0.6):
    """A whole bough as the eye has it from a hundred metres off: a score and more of tufts, each a dome of short sprays
    (made by make) that is lit on its top and dark at its foot, big ones and small, and between them the dark of others
    further in (not the sky: a bough full of holes has the outline of one big lobed leaf in the smaller pictures). Every leaf is turned round_ of
    the way to look out of its own tuft, so that a tuft keeps its light and its shade in the smaller pictures, where the
    leaves themselves run together: without that a crown far off is one flat green."""
    b = Branch()
    centre = np.array([0.0, 0.5 * size, 0.0])
    for q in range(heads):
        r = 0.42 * size * math.sqrt((q + 0.5) / heads) * (0.92 + 0.16 * rng.random())
        a = q * 2.39996 + 0.3 * rng.standard_normal()
        head = centre + np.array([wide * r * math.cos(a), r * math.sin(a), 0.2 * size * (1.0 - (r / (0.42 * size)) ** 2) + 0.05 * size * rng.standard_normal()])
        big = 0.42 + 0.75 * rng.random() ** 1.6
        behind = q % 4 == 3
        if behind:  # (one further in, wide and in the shade)
            head = centre + (head - centre) * np.array([0.8, 0.8, 0.0]) - np.array([0.0, 0.0, 0.1 * size])
            big = 1.15
        foot = centre + (head - centre) * 0.72 + np.array([0.0, -0.05 * size, -0.12 * size])
        b.twigs.append((foot, head, 0.0045 * size, 0.002 * size))
        away = unit(head - centre + np.array([0.0, 0.1 * size, 0.16 * size]))
        tone = (0.6 if behind else 1.0) + 0.1 * rng.standard_normal()
        first = len(b.leaves)
        for k in range(max(3, int(round(per * big * big)))):
            out = unit(rng.standard_normal(3) + 0.8 * away + np.array([0.0, 0.35, 0.2]))
            z = unit(np.array([0.0, 0.45, 1.0]) + 0.5 * rng.standard_normal(3))
            z = unit(z - out * float(np.dot(z, out)))
            b.put(make(rng), head - out * 0.12 * scale, np.cross(out, z), out, z, scale * big * (0.8 + 0.4 * rng.random()), tone * (1.0 + 0.06 * rng.standard_normal()))
        for k in range(first, len(b.leaves)):
            leaf = b.leaves[k]
            dome = unit(leaf[0] + 0.5 * leaf[3] * leaf[1] - head + 0.25 * scale * np.array([0.0, 0.0, 1.0]))
            b.leaves[k] = leaf[:2] + (unit(round_ * dome + (1.0 - round_) * leaf[2]),) + leaf[3:]
    return b

# The cells drawn anew for the trial "filmtrees" (T_LandBoughsFilm.png: every other cell as in T_LandBoughs.png).
FILM = {
    6: ("fir", lambda r: spruce(r)),
    8: ("bough", lambda r: tufted(r, oak, 4.6)),
    9: ("bough2", lambda r: tufted(r, oval, 4.6, 62)),
    10: ("airybough", lambda r: tufted(r, airy, 4.6, 54)),
    11: ("firbough", lambda r: spruce_tiers(r)),
    13: ("olivebough", lambda r: tufted(r, lambda q: broadleaf(q, "narrow", 1.2, 0.09, 0.027, 11, 18, droop=0.1), 3.6, 46, 6, 0.44)),
    20: ("snowfir", lambda r: spruce(r, snow=0.03)),
    21: ("snowfirlimb", lambda r: spruce(r, 4.4, 21, 0.036, snow=0.034)),
    24: ("bigbough", lambda r: tufted(r, lambda q: big_leaves(q, 1.5, 0.3), 5.2, 40, 4, 0.56)),
    27: ("firlimb", lambda r: spruce(r, 4.4, 21, 0.036)),
}


def cell(k, film=False):
    name, make = FILM[k] if film else CELLS[k]
    rng = np.random.default_rng(SEED + 101 * k)
    b = make(rng)
    far = name in ("bough", "bough2", "airybough", "firbough", "olivebough", "bigbough", "pinebough")
    v, w, a, snow, shade, lean = draw(b, CELL, midrib=not far, whole=far, deep_dark=0.75 if far else 0.5, near_dark=0.7 if far else 0.55)
    on = a > (0.5 if b.leaves else 0.3)
    warmth = (w - 0.5) * 2.0
    if b.under:
        # (its own colours: what is under the snow by its own light, the snow near white, blue in its shade)
        lin = lambda c: np.array([((x / 255.0 + 0.055) / 1.055) ** 2.4 for x in c])
        paint = 2.0 * lin(SNOW_PAINT)
        dark = v[..., None] * (1.0 / max(1e-3, float(v[on & (snow < 0.5)].mean()))) * lin(UNDER[b.under]) / paint
        lit = np.clip(0.55 + 0.45 * (shade - 0.45) / 0.45, 0.42, 1.0)[..., None]
        cold = 1.0 - (1.0 - lit) * np.array([1.0, 0.92, 0.78])
        rgb = dark + (0.96 * cold - dark) * np.clip(snow, 0.0, 1.0)[..., None]
    else:
        v = v * (LEVEL / max(1e-3, float(v[on].mean())))
        rgb = np.stack([v * (1.0 + 0.14 * warmth), v, v * (1.0 - 0.22 * warmth)], axis=-1)
    # (how each place looks off the card's face, and how open it lies: the leaves of a branch end look up and out, so half
    # of what they lean alike is the branch's own and taken off, or a card would be lit from its tip whichever way it hangs)
    lean = lean - 0.5 * lean[on].mean(axis=0)
    relief = np.concatenate([0.5 + 0.5 * lean, np.clip((shade - 0.3) / 0.8, 0.0, 1.0)[..., None]], axis=-1)
    relief = dilate_into_clear(relief, a)
    rgb = dilate_into_clear(rgb, a)
    # (nothing on the cell's rim: its neighbour's leaves would show there in the smaller pictures)
    rim = 3
    a = a.copy()
    a[:rim, :] = a[-1:, :] = 0.0
    a[:, :rim] = a[:, -rim:] = 0.0
    print(f"  {k:2d} {name:13s} {len(b.leaves):6d} leaves {len(b.twigs):5d} twigs, {on.mean() * 100:3.0f}% of the card, spread {float(v[on].std() / LEVEL):.2f}", flush=True)
    return rgb, a, relief


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--only", default="")
    ap.add_argument("--out", default=HERE)
    ap.add_argument("--jobs", type=int, default=0)
    args = ap.parse_args()
    which = [int(x) for x in args.only.split(",") if x] or list(range(len(CELLS)))
    from concurrent.futures import ProcessPoolExecutor
    N = CELL * ACROSS
    path = os.path.join(args.out, "T_LandBoughs.png")
    img = np.zeros((CELL * DOWN, N, 4), dtype=np.float32)
    img[..., :3] = 0.5
    film_path = os.path.join(args.out, "T_LandBoughsFilm.png")
    film = None
    if args.only and os.path.exists(path):  # (the cells not asked for stay as they are)
        had = np.asarray(Image.open(path).convert("RGBA"), dtype=np.float32) / 255.0
        img[:had.shape[0]] = had
        if os.path.exists(film_path):
            film = np.asarray(Image.open(film_path).convert("RGBA"), dtype=np.float32) / 255.0
    lean_path = os.path.join(args.out, "T_LandBoughsLean.png")
    lean = np.zeros((CELL * DOWN, N, 3), dtype=np.float32) + np.array([0.5, 0.5, 1.0], dtype=np.float32)
    if args.only and os.path.exists(lean_path):
        lean = np.asarray(Image.open(lean_path).convert("RGB"), dtype=np.float32) / 255.0
        lean = lean.copy()
    film = img.copy() if film is None else film.copy()

    def lay(into, k, rgb, a):
        y, x = (k // ACROSS) * CELL, (k % ACROSS) * CELL
        into[y:y + CELL, x:x + CELL, :3] = rgb
        into[y:y + CELL, x:x + CELL, 3] = a
        return slice(y, y + CELL), slice(x, x + CELL)

    with ProcessPoolExecutor(args.jobs or os.cpu_count()) as pool:
        plain, drawn = pool.map(cell, which), pool.map(cell, [k for k in which if k in FILM], [True] * len(FILM))
        for k, (rgb, a, relief) in zip(which, plain):
            lay(img, k, rgb, a)
            lean[lay(film, k, rgb, a)] = relief
        for k, (rgb, a, relief) in zip([k for k in which if k in FILM], drawn):
            lean[lay(film, k, rgb, a)] = relief
    for picture, name in ((img, path), (film, film_path)):
        out = np.uint8(np.clip(np.round(picture * 255.0), 0, 255))
        out[..., 3] = np.maximum(out[..., 3], 1)
        Image.fromarray(out, "RGBA").save(name)
        print(f"wrote {name}")
    Image.fromarray(np.uint8(np.clip(np.round(lean * 255.0), 0, 255)), "RGB").save(lean_path)
    print(f"wrote {lean_path}")


if __name__ == "__main__":
    main()
