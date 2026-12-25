#!/usr/bin/env python3
"""The burnt-out motor cars and lorry of a bombed city's streets (the row "citywrecks"; Battle/LandCity.cpp's slots KWreck, KWreckOver and KLorry).

Made from the game's own field car and lorry (Content/Models/Battle/Fiat508.json, Truck.json): what burns is taken off (tyres, canvas, seats,
wood, glass), what is left is let down onto its rims, opened, dented, buckled by the heat and painted point by point as burnt
steel looks a few days on: rust, grey scale, soot where the sky does not reach. The car gets a closed body with a roof over the field car's; a second one lies
on its side. Three levels: near, the middle, and a plain one. Written to Content/Models/City as the land kits' other models are (LandSteppe::ReadKit).

    pip install bpy numpy
    python3 tools/city-wrecks/make.py [CityCarWreck CityCarWreckOver CityLorryWreck] [--out DIR]
"""
import argparse
import json
import os
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bpy  # noqa: E402
from mathutils import Vector  # noqa: E402
from mathutils.kdtree import KDTree  # noqa: E402
import soup as so  # noqa: E402
from soup import Soup  # noqa: E402

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
MODELS = os.path.join(ROOT, "unreal", "TheaterCommand", "Content", "Models")

BURNS = {"rubber", "canvas", "glass", "wood", "leather", "rope", "cloth", "lamp", "torn"}


def base(name):
    """The near model: {part: Soup}, its stuffs the file's paints, and the parts' pivots; y to the left."""
    with open(os.path.join(MODELS, "Battle", name + ".json")) as f:
        d = json.load(f)
    n = d["near"]
    P = np.array(n["points"], float).reshape(-1, 3) * (1, -1, 1)
    T = np.array(n["triangles"], int).reshape(-1, 3)[:, [0, 2, 1]]
    N = np.array(n["facings"], float).reshape(-1, 3) * (1, -1, 1)
    F = np.cross(P[T[:, 1]] - P[T[:, 0]], P[T[:, 2]] - P[T[:, 0]])
    back = (F * N[T].sum(1)).sum(1) < 0
    T[back] = T[back][:, [0, 2, 1]]
    part = np.array(n["part"])[T[:, 0]]
    paint = np.array(d["paint_names"])[np.array(n["paints"])[T[:, 0]]]
    s = Soup(P, T, paint)
    return {p["name"]: s.keep(part == k) for k, p in enumerate(d["parts"])}, {p["name"]: np.array(p["pivot"]) * (1, -1, 1) for p in d["parts"]}


def named(s, stuff):
    return Soup(s.P, s.T, np.full(len(s.T), stuff, "U8"))


def pieces(s):
    """The connected pieces of a soup: (Soup, its lowest corner, its highest)."""
    return [(one, one.P.min(0), one.P.max(0)) for one in so.pieces(s)]


def holed(s, at, way, r, seed):
    """Holes torn by splinters: each at a place, through the plate the way said."""
    rng = np.random.default_rng(seed)
    knives = []
    for p, w, one in zip(np.atleast_2d(at), np.atleast_2d(way), np.broadcast_to(r, len(np.atleast_2d(at)))):
        w = w / np.linalg.norm(w)
        side = np.cross(w, (0.3, 0.2, 1.0))
        side /= np.linalg.norm(side)
        up = np.cross(w, side)
        pts = []
        for a in np.linspace(0, 2 * np.pi, 7, endpoint=False):
            rr = one * rng.uniform(0.6, 1.4)
            pts += [p + 0.12 * w + rr * (np.cos(a) * side + np.sin(a) * up), p - 0.12 * w + 0.8 * rr * (np.cos(a) * side + np.sin(a) * up)]
        knives.append(so.hull(pts, "knife"))
    out = Soup()
    for q in so.pieces(s):
        lo, hi = q.P.min(0) - 0.02, q.P.max(0) + 0.02
        mine = [k for k in knives if np.all(k.P.max(0) > lo) and np.all(k.P.min(0) < hi)]
        out.add(so.cut(q, *mine) if mine else q)
    return out


def rim(at, r, half, out, around=20):
    """A wheel's steel: the dished disc and the channel its tyre sat in. `out`: which way its outer face looks (1 left, -1 right)."""
    line = [(0.0, 0.62), (0.16, 0.62), (0.20, 0.30), (0.45, 0.62), (0.70, 0.20), (0.80, 0.80), (0.98, 1.0), (1.0, 0.86), (0.84, 0.45), (0.84, -0.45), (1.0, -0.86), (0.98, -1.0), (0.80, -0.80), (0.72, 0.02), (0.16, 0.10), (0.0, 0.10)]
    P, T = [], []
    n = len(line)
    for k in range(around):
        a = 2 * np.pi * k / around
        P += [(at[0] + r * q * np.cos(a), at[1] + out * half * y, at[2] + r * q * np.sin(a)) for q, y in line]
    for k in range(around):
        for j in range(n - 1):
            a, b, c, d = k * n + j, k * n + j + 1, (k + 1) % around * n + j, (k + 1) % around * n + j + 1
            T += [(a, b, c), (b, d, c)]
    return so.outward(Soup().put(P, T, "rim").weld())


def wheel(parts, pivots, name, wires=2, twin=0.0, seed=0):
    """A wheel burnt to its steel, where it was: (what is left with the tyre's wire beads lying round it, its radius)."""
    disc = parts[name].less(*BURNS)
    c = pivots[name]
    r = np.hypot(disc.P[:, 0] - c[0], disc.P[:, 2] - c[2]).max()
    side = np.sign(c[1])
    out = Soup()
    rng = np.random.default_rng(seed)
    for off in ((-twin, twin) if twin else (0.0,)):
        at = (c[0], c[1] + off, c[2])
        out.add(so.moved(rim(at, r, 0.055, side), about=at, pitch=37.0 * seed))
        for k in range(wires):
            ring = so.ring((0, 0, 0), r + 0.012 + 0.012 * k, 0.006, "wire", wob=0.05, seed=seed * 7 + k)
            out.add(so.moved(ring, at=(c[0] + rng.uniform(-0.01, 0.01), at[1] + (k - 0.5) * 0.1, c[2]), yaw=rng.uniform(-6, 6), roll=rng.uniform(-5, 5)))
    return out, r


def tyre(at, inner, outer, half):
    """A tyre that did not burn: its walls round, its tread flat."""
    mid, high = 0.5 * (inner + outer), 0.5 * (outer - inner)
    a = np.linspace(0, 2 * np.pi, 20, endpoint=False)
    b = np.radians([0, 38, 90, 142, 180, 235, 305])
    P = [(at[0] + (mid + high * np.cos(q)) * np.cos(p), at[1] + half * np.sign(np.sin(q)) * abs(np.sin(q)) ** 0.7, at[2] + (mid + high * np.cos(q)) * np.sin(p)) for p in a for q in b]
    m, n = len(b), len(a)
    T = []
    for i in range(n):
        for j in range(m):
            p, q, r, s = i * m + j, i * m + (j + 1) % m, (i + 1) % n * m + j, (i + 1) % n * m + (j + 1) % m
            T += [(p, q, r), (q, s, r)]
    return so.outward(Soup().put(P, T, "tyre"))


def springs(lo, hi, cols, rows, seed=0):
    """A seat burnt down to its frame and its coils."""
    rng = np.random.default_rng(seed)
    x0, y0, z0 = lo
    x1, y1, z1 = hi
    out = Soup()
    for a, b in (((x0, y0), (x1, y0)), ((x1, y0), (x1, y1)), ((x1, y1), (x0, y1)), ((x0, y1), (x0, y0))):
        out.add(so.bar((*a, z0), (*b, z0), 0.025, 0.02, "iron"))
    for i in range(cols):
        for j in range(rows):
            x, y = x0 + (i + 0.5) / cols * (x1 - x0), y0 + (j + 0.5) / rows * (y1 - y0)
            h = (z1 - z0) * rng.uniform(0.55, 1.05)
            lean = rng.uniform(-0.04, 0.04, 2)
            turns = [(x + 0.035 * np.cos(a) + lean[0] * t, y + 0.035 * np.sin(a) + lean[1] * t, z0 + h * t) for t, a in zip(np.linspace(0, 1, 5), np.arange(5) * 2.2)]
            out.add(so.tube(turns, 0.005, "wire", 3, caps=False))
    return out


def ash(half_x, half_y, seed, high=0.035):
    """What fell and burnt out under and about it: a low heap whose rim goes under the ground."""
    nx, ny = 15, 11
    X, Y = np.meshgrid(np.linspace(-1, 1, nx), np.linspace(-1, 1, ny), indexing="ij")
    k = np.maximum(np.abs(X), np.abs(Y)) / np.maximum(np.hypot(X, Y), 1e-6)
    X, Y = X * k, Y * k
    r = np.hypot(X, Y)
    p = np.stack([X * half_x, Y * half_y, np.zeros_like(X)], 2).reshape(-1, 3)
    wide = 1.0 + 0.28 * so.noise(p, 0.9, seed)
    p[:, :2] *= wide[:, None]
    lump = so.noise(p, 0.45, seed + 1) + 0.6 * so.noise(p, 0.2, seed + 2)
    p[:, 2] = high * (1.0 + 0.7 * lump) * (1.0 - r.ravel() ** 3) - 0.05 * r.ravel() ** 4
    T = []
    for i in range(nx - 1):
        for j in range(ny - 1):
            a, b, c, d = i * ny + j, i * ny + j + 1, (i + 1) * ny + j, (i + 1) * ny + j + 1
            T += [(a, c, b), (b, c, d)] if (i + j) % 2 else [(a, c, d), (a, d, b)]
    return Soup().put(p, T, "ash")


def litter(half_x, half_y, seed, bricks, scraps):
    """Bricks thrown there by the houses' fall, strips of sheet, the glass's crumbs."""
    rng = np.random.default_rng(seed)
    out = Soup()
    for _ in range(bricks):
        size = np.array([0.24, 0.115, 0.07]) * (rng.uniform(0.35, 1.0), 1, 1)
        b = so.box(-0.5 * size, 0.5 * size, "brick")
        out.add(so.moved(b, at=(rng.uniform(-1, 1) * half_x, rng.uniform(-1, 1) * half_y, 0.035), yaw=rng.uniform(0, 360), pitch=rng.uniform(-14, 14), roll=rng.uniform(-20, 20)))
    for _ in range(scraps):
        a, b = rng.uniform(0.12, 0.45), rng.uniform(0.04, 0.16)
        g = np.array([[(u * a, v * b, 0.05 * np.sin(3 * u + 2 * v) + 0.03 * v * v) for v in (-0.5, 0.5)] for u in (-0.5, 0.0, 0.5)])
        s = so.sheet(g, 0.006, "skin")
        out.add(so.moved(s, at=(rng.uniform(-1, 1) * half_x, rng.uniform(-1, 1) * half_y, 0.04), yaw=rng.uniform(0, 360), pitch=rng.uniform(-12, 12), roll=rng.uniform(-25, 25)))
    return out


def engine(x0, x1, z0, z1):
    """Four cylinders in line, as they stand when the bonnet is off: block, head, plugs, exhaust, fan, the radiator's core."""
    out = Soup()
    e = 0.13
    out.add(so.box((x0, -e, z0), (x1, e, z1 - 0.07), "iron"))
    out.add(so.box((x0 + 0.02, -e * 0.75, z1 - 0.07), (x1 - 0.02, e * 0.75, z1), "iron"))
    n = 4
    for k in range(n):
        x = x0 + (k + 0.6) / (n + 0.2) * (x1 - x0)
        out.add(so.tube([(x, 0.03, z1 - 0.01), (x, 0.045, z1 + 0.045)], 0.012, "iron", 5))
        out.add(so.tube([(x, e, z1 - 0.12), (x, e + 0.07, z1 - 0.13), (x - 0.02, e + 0.09, z1 - 0.19)], 0.018, "iron", 5))
    out.add(so.tube([(x1 - 0.03, e + 0.09, z1 - 0.19), (x0 + 0.05, e + 0.09, z1 - 0.2), (x0 - 0.06, e + 0.1, z0 - 0.06)], 0.026, "iron", 6))
    out.add(so.tube([(x0 + 0.12, -e, z1 - 0.15), (x0 + 0.14, -e - 0.08, z1 - 0.15), (x0 + 0.14, -e - 0.09, z1 - 0.02)], 0.03, "iron", 6))
    out.add(so.tube([(x1, 0.0, z1 - 0.16), (x1 + 0.05, 0.0, z1 - 0.16)], 0.045, "iron", 7))
    for a in (20, 110, 200, 290):
        out.add(so.moved(so.box((x1 + 0.045, -0.03, 0.03), (x1 + 0.055, 0.03, 0.15), "iron"), at=(0, 0, z1 - 0.16), about=(x1 + 0.05, 0, 0), roll=a, yaw=0))
    return out


def fallen(half, at, turn):
    return so.moved(half, at=at, **turn)


# ---------------------------------------------------------------- the three

def saloon():
    """A small closed car, burnt out on its rims: a door hanging open, half its bonnet up over the engine, its roof fallen in a little."""
    parts, pivots = base("Fiat508")
    hull = parts["hull"].less(*BURNS)
    # (off it: the hood's bows, the steering wheel's burnt rim, the lamps' glass; the tub, the bonnet, the wings and the frame stay)
    out = Soup()
    tub = Soup()
    bonnet = Soup()
    for one, lo, hi in pieces(hull):
        what = str(one.S[0])
        if lo[2] > 0.99 or (what == "black" and lo[2] > 0.8):
            continue
        if what == "upper" and hi[0] > 1.5 and lo[0] < 0.6 and hi[2] > 1.05:
            bonnet.add(named(one, "skin"))
        elif what == "upper" and lo[0] < -1.5 and hi[0] < 0.7:
            tub.add(named(one, "skin"))
        elif what == "upper":
            out.add(named(one, "skin"))
        else:
            out.add(named(one, "iron"))
    out.add(named(parts["vehicle"].less(*BURNS), "iron"))
    for s in "lr":
        out.add(named(parts["steer_" + s].less(*BURNS), "iron"))

    # the closed body over the tub: rings from the belt up to a low dome, its windows cut out
    def plan(z):
        # (how far fore, aft and out the body reaches at a height; the roof's edge turns in over its last 14 cm)
        t = np.clip((z - 0.96) / (1.44 - 0.96), 0, 1)
        front, back, half = 0.50 - 0.17 * t, -1.60 + 0.20 * t ** 2, 0.632 - 0.075 * t
        r = np.clip((z - 1.40) / 0.16, 0, 1)
        gone = 1.0 - np.sqrt(np.maximum(1.0 - r ** 2, 0.0))
        return front - 0.30 * gone, back + 0.42 * gone, half * (1.0 - 0.62 * gone)

    def shell(inset, z0):
        rings, zs = [], np.concatenate([np.linspace(z0, 1.40, 5), 1.40 + 0.16 * np.sin(np.radians([18, 38, 58, 76, 86]))])
        for z in zs:
            f, b, h = plan(z)
            f, b, h = f - inset, b + inset, h - inset
            line = []
            for cx, cy, a0, r in ((f - 0.10, h - 0.10, 0, 0.10), (b + 0.22, h - 0.22, 90, 0.22), (b + 0.22, -h + 0.22, 180, 0.22), (f - 0.10, -h + 0.10, 270, 0.10)):
                for a in np.radians(np.linspace(a0, a0 + 90, 6)):
                    line.append((cx + r * np.cos(a), cy + r * np.sin(a), z - (inset if z > 1.40 else 0.0)))
            rings.append(line)
        P = np.array(rings).reshape(-1, 3)
        m, n = len(rings[0]), len(rings)
        T = []
        for i in range(n - 1):
            for j in range(m):
                a, b, c, d = i * m + j, i * m + (j + 1) % m, (i + 1) * m + j, (i + 1) * m + (j + 1) % m
                T += [(a, b, c), (b, d, c)]
        T += [(0, j + 1, j) for j in range(1, m - 1)] + [((n - 1) * m, (n - 1) * m + j, (n - 1) * m + j + 1) for j in range(1, m - 1)]
        return so.outward(Soup().put(P, T, "skin"))
    knives = [shell(0.022, 0.90)]
    for y in (-1, 1):
        for x0, x1 in ((-0.44, 0.27), (-1.17, -0.56)):
            knives.append(so.rounded((x0, y * 0.45, 1.05), (x1, y * 0.80, 1.375), 0.05, 1))
    for y0, y1 in ((-0.50, -0.02), (0.02, 0.50)):
        knives.append(so.rounded((0.15, y0, 1.07), (0.70, y1, 1.385), 0.04, 0))
    knives.append(so.rounded((-1.75, -0.27, 1.16), (-1.30, 0.27, 1.36), 0.05, 0))
    cabin = so.cut(shell(0.0, 0.955), *knives)
    # (the door between: the post stays, the door with its window's frame swings out)
    gate_lo, gate_hi = (-0.50, 0.40, 0.44), (0.335, 0.9, 1.40)
    body = so.diced(Soup().add(tub).add(cabin), 0.16)
    door, body = so.split(body, gate_lo, gate_hi)
    door.add(so.sheet(np.array([[(x, 0.585, z) for z in (0.45, 0.97)] for x in (-0.49, 0.325)]), 0.012, "skin"))
    door = so.warped(so.diced(door, 0.14), 0.012, 0.35, 5)
    door = so.moved(door, about=(0.335, 0.63, 0.7), yaw=-64, roll=0, pitch=4)
    # (its bonnet: the left half's lid up on its hinge, the right shut)
    bonnet = so.diced(bonnet, 0.12)
    _, bonnet = so.split(bonnet, (0.60, 0.02, 0.80), (1.52, 0.9, 1.3))
    y = np.linspace(0.0, 0.44, 5)
    lid = np.array([[(x, b, 1.09 - 0.55 * b ** 2 - 0.02 * (x - 0.6)) for b in y] for x in np.linspace(0.61, 1.51, 9)])
    lid = so.moved(so.sheet(lid, 0.012, "skin"), about=(1.0, 0.0, 1.09), roll=74)
    lid = so.dent(so.warped(lid, 0.02, 0.4, 3), (1.45, 0.1, 1.45), (0.35, 0.4, 0.3), (0.0, 0.10, -0.05))
    inside = engine(0.80, 1.28, 0.52, 0.95)
    inside.add(so.box((1.42, -0.2, 0.5), (1.47, 0.2, 1.0), "iron"))
    hits = np.random.default_rng(12)
    side = [(x, -0.63, z) for x, z in zip(hits.uniform(-1.4, 0.45, 9), hits.uniform(0.5, 0.95, 9))] + [(-0.86, -0.60, 1.44), (0.5, 0.63, 0.8), (-1.3, 0.63, 0.88), (-0.75, 0.63, 0.7)]
    body = holed(body, side, [(0.3, 1, 0.1)] * len(side), hits.uniform(0.012, 0.045, len(side)), 13)
    # (inside the cabin: the seats' frames and coils, the wheel's bare ring on its column, a bar where the instruments were)
    for y0, y1 in ((-0.55, -0.08), (0.08, 0.55)):
        inside.add(springs((-0.50, y0, 0.58), (-0.05, y1, 0.72), 3, 3, seed=int(y0 * 100) % 97))
        inside.add(so.tube([(-0.52, y0, 0.58), (-0.60, y0, 1.08), (-0.61, 0.5 * (y0 + y1), 1.12), (-0.60, y1, 1.08), (-0.52, y1, 0.58)], 0.011, "rod", 4))
        for z in (0.72, 0.86, 1.0):
            inside.add(so.bar((-0.545 - 0.05 * (z - 0.7) / 0.3, y0, z), (-0.545 - 0.05 * (z - 0.7) / 0.3, y1, z - 0.02), 0.006, 0.012, "wire"))
    inside.add(springs((-1.38, -0.55, 0.62), (-0.95, 0.55, 0.77), 3, 6, seed=9))
    inside.add(so.tube([(0.42, 0.30, 0.66), (0.10, 0.30, 0.99)], 0.013, "rod", 5))
    inside.add(so.moved(so.ring((0, 0, 0), 0.19, 0.009, "rod", axis=2, around=16, wob=0.04, seed=4), at=(0.10, 0.30, 0.99), pitch=-44))
    inside.add(so.bar((0.44, -0.58, 0.93), (0.44, 0.58, 0.93), 0.03, 0.10, "iron"))

    shape = so.warped(Soup().add(body).add(bonnet), 0.014, 0.45, 2)
    so.dent(shape, (-0.55, -0.12, 1.56), (0.55, 0.42, 0.22), (0.0, 0.0, -0.13))      # (the roof, soft from the fire, hangs)
    so.dent(shape, (-1.62, 0.45, 0.75), (0.30, 0.30, 0.30), (0.16, -0.08, 0.02))      # (pushed in at the back)
    so.dent(shape, (-0.9, -0.66, 0.72), (0.32, 0.2, 0.22), (0.02, 0.09, 0.0))
    so.dent(shape, (1.55, -0.45, 0.8), (0.3, 0.35, 0.4), (-0.10, 0.05, -0.03))
    out = so.diced(out, 0.2)
    so.warped(out, 0.012, 0.5, 6)
    so.dent(out, (1.62, -0.5, 0.6), (0.35, 0.35, 0.4), (-0.12, 0.05, -0.05))
    car = Soup().add(out).add(shape).add(inside).add(door).add(lid)
    # (down on its rims, its springs gone soft; the right back wheel off, so it lies over to that corner)
    wheels = Soup()
    drop = None
    for name in ("wheel_front_l", "wheel_back_l", "wheel_front_r"):
        c = pivots[name]
        w, r = wheel(parts, pivots, name, seed=len(name) + ord(name[-1]) % 5 + (3 if "back" in name else 0))
        drop = c[2] - r if drop is None else drop
        if "front" in name:
            w = so.moved(w, about=c, yaw=16)
        wheels.add(w)
    car.P[:, 2] -= 0.045
    car = so.moved(car.add(wheels), at=(0, 0, -drop), about=(1.0, 0.5, drop), roll=3.2, pitch=-1.6)
    ground = Soup().add(ash(2.5, 1.35, 3)).add(litter(2.6, 1.6, 5, 16, 7))
    off = wheel(parts, pivots, "wheel_back_r", wires=1, seed=4)[0]
    off = so.moved(off, at=(-1.75 - pivots["wheel_back_r"][0], -1.35 - pivots["wheel_back_r"][1], 0.07 - pivots["wheel_back_r"][2]), about=pivots["wheel_back_r"], roll=82, yaw=20)
    soot = [(x, y, 1.26, 0.27) for x in (-0.85, -0.1) for y in (-0.62, 0.62)] + [(-1.45, 0.0, 1.33, 0.30), (0.35, -0.25, 1.32, 0.26), (0.9, 0.5, 0.72, 0.35)]
    return car.add(off).add(ground), {"seed": 11, "soot": soot}


def over():
    """An open car thrown on its side by a blast: little burnt, its paint scorched and holed, its underside to the street."""
    parts, pivots = base("Fiat508")
    hull = parts["hull"].less("rubber", "canvas", "glass", "lamp", "leather", "cloth", "rope")
    out = Soup()
    for one, lo, hi in pieces(hull):
        what = str(one.S[0])
        if lo[2] > 0.99 and what != "black":
            continue
        if lo[0] > 1.6 and hi[1] - lo[1] > 1.2:      # (the bumper, torn off: it lies in the street)
            bumper = so.warped(so.diced(named(one, "coat"), 0.2), 0.05, 0.6, 27)
            continue
        out.add(named(one, "coat" if what == "upper" else "iron"))
    out.add(named(parts["vehicle"], "iron"))
    for s in "lr":
        out.add(named(parts["steer_" + s], "iron"))
    for y0, y1 in ((-0.55, -0.08), (0.08, 0.55)):
        out.add(springs((-0.50, y0, 0.55), (-0.05, y1, 0.69), 3, 3, seed=int(y0 * 100) % 89))
    out.add(springs((-1.38, -0.55, 0.60), (-0.95, 0.55, 0.75), 3, 6, seed=8))
    # (the windscreen's empty frame, folded and bent; the hood's bows trailing)
    out.add(so.tube([(0.50, -0.58, 1.02), (0.36, -0.60, 1.36), (0.33, 0.05, 1.40), (0.40, 0.58, 1.33), (0.50, 0.58, 1.02)], 0.014, "rod", 4))
    for lean in (0.0, 0.28):
        out.add(so.tube([(-1.35, -0.62, 0.95), (-1.45 + lean, -0.63, 1.30), (-1.42 + lean, 0.0, 1.45 - 0.1 * lean), (-1.50 + lean, 0.60, 1.25), (-1.35, 0.62, 0.95)], 0.011, "rod", 4))
    hits = np.random.default_rng(22)
    side = [(x, -0.63, z) for x, z in zip(hits.uniform(-1.5, 0.45, 14), hits.uniform(0.45, 0.95, 14))] + [(1.0, -0.40, 0.95), (1.3, -0.38, 0.9), (0.8, -0.42, 0.85), (-1.56, -0.3, 0.7), (-1.56, 0.35, 0.8)]
    skin = holed(out.only("coat"), side, [(0.25, 1, 0.15)] * 17 + [(1, 0.2, 0.1)] * 2, hits.uniform(0.010, 0.042, len(side)), 25)
    out = so.warped(so.diced(out.less("coat").add(skin), 0.15), 0.008, 0.5, 21)
    so.dent(out, (0.1, -0.64, 0.75), (0.7, 0.3, 0.35), (0.0, 0.10, 0.02))
    so.dent(out, (1.6, 0.4, 0.9), (0.35, 0.4, 0.35), (-0.14, -0.06, -0.10))
    so.dent(out, (-1.6, -0.5, 0.8), (0.3, 0.35, 0.3), (0.14, 0.10, -0.03))
    for name in ("wheel_front_l", "wheel_back_l", "wheel_front_r", "wheel_back_r"):
        c = pivots[name]
        w, r = wheel(parts, pivots, name, wires=0, seed=len(name))
        w.add(tyre(c, r - 0.03, 0.335, 0.062))
        if "front" in name:
            w = so.moved(w, about=c, yaw=-19)
        out.add(w)
    # (on its left side, nose a little down, its lowest points in the ground)
    car = so.moved(out, about=(0, 0, 0.6), roll=-97, pitch=0)
    car = so.moved(car, yaw=7, pitch=2.5)
    car.P[:, 2] -= np.quantile(car.P[:, 2], 0.004) + 0.02
    car.P[:, 1] -= 0.5 * (car.P[:, 1].min() + car.P[:, 1].max())
    bumper = so.moved(bumper, about=tuple(bumper.P.mean(0)), yaw=61, roll=8)
    bumper.P += np.array([2.35, 0.55, 0.06]) - bumper.P.mean(0)
    ground = Soup().add(ash(1.9, 1.0, 13, 0.02)).add(litter(2.3, 1.5, 15, 18, 5))
    return car.add(bumper).add(ground), {"seed": 23}


def lorry():
    """A lorry burnt to its steel: its boards gone but a few black ends, its hoops fallen about, a front wheel off, its cab empty."""
    parts, pivots = base("Truck")
    out, bed, cab = Soup(), Soup(), Soup()
    rng = np.random.default_rng(31)
    for one, lo, hi in pieces(parts["hull"].less(*BURNS)):
        what = str(one.S[0])
        long = hi - lo
        if hi[0] < 0.05 and lo[2] > 1.04 and long[0] > 2.0:      # (the bed's floor and its sides' boards: laid again below)
            continue
        if long[1] > 2.0 and lo[2] >= 1.45 and hi[0] < 0.05:      # (the headboard's upper boards)
            continue
        if lo[0] > 0.0 and hi[2] > 1.2 and what in ("shade", "upper"):
            cab.add(named(one, "skin"))
        elif hi[0] < 0.05 or what in ("steel", "black", "rust"):
            bed.add(named(one, "iron"))
        else:
            out.add(named(one, "skin"))
    bed.add(named(parts["vehicle"].less(*BURNS), "iron"))
    for s in "lr":
        bed.add(named(parts["steer_" + s].less(*BURNS), "iron"))
    # the cab: its right door gone, the bonnet's left side off its engine, the roof fallen in, dents
    cab = so.diced(cab, 0.17)
    _, cab = so.split(cab, (0.17, -1.2, 0.80), (1.10, -0.90, 1.47))
    gone, cab = so.split(cab, (1.55, 0.30, 0.86), (2.45, 0.80, 1.36))
    panel = so.warped(so.moved(gone, at=(0.35, 0.95, 0), about=(2.0, 0.55, 0.86)), 0.02, 0.3, 4)
    panel = so.moved(panel, about=tuple(panel.P.mean(0)), roll=80, yaw=24)
    panel.P[:, 2] += 0.05 - panel.P[:, 2].min()
    door = so.sheet(np.array([[(x, 0.0, z) for z in np.linspace(0, 0.62, 4)] for x in np.linspace(0, 0.88, 5)]), 0.025, "skin")
    door = so.moved(so.warped(door, 0.03, 0.4, 8), at=(0.1, -1.62, 0.05), roll=70, yaw=-14)
    so.warped(cab, 0.018, 0.5, 7)
    so.dent(cab, (0.55, -0.25, 2.1), (0.5, 0.55, 0.25), (0.0, 0.0, -0.20))
    so.dent(cab, (0.2, 0.95, 1.7), (0.4, 0.3, 0.5), (0.05, -0.12, 0.0))
    so.dent(cab, (2.6, -0.45, 1.3), (0.4, 0.5, 0.5), (-0.16, 0.05, -0.05))
    out = so.warped(so.diced(out, 0.2), 0.016, 0.5, 9)
    so.dent(out, (2.4, -0.9, 0.85), (0.5, 0.35, 0.5), (-0.10, 0.10, -0.12))
    inside = engine(1.55, 2.20, 0.72, 1.24)
    inside.add(so.box((2.42, -0.34, 0.80), (2.49, 0.34, 1.40), "iron"))
    inside.add(springs((0.22, -0.80, 0.98), (0.66, 0.80, 1.14), 3, 8, seed=33))
    inside.add(so.tube([(1.05, 0.42, 1.0), (0.78, 0.42, 1.44)], 0.016, "rod", 5))
    inside.add(so.moved(so.ring((0, 0, 0), 0.23, 0.011, "rod", axis=2, around=16, wob=0.05, seed=6), at=(0.78, 0.42, 1.44), pitch=-30))
    # the bed: cross bars bare, a few boards burnt short, black
    for x in np.linspace(-3.05, -0.15, 7):
        bed.add(so.bar((x, -1.07, 1.12), (x, 1.07, 1.12), 0.06, 0.05, "iron"))
    for y in (-1.08, 1.08):
        bed.add(so.bar((-3.2, y, 1.14), (-0.02, y, 1.14), 0.05, 0.07, "iron"))

    def burnt(a, b, wide, thick, up=(0, 0, 1)):
        s = so.diced(so.bar(a, b, wide, thick, "char", up), 0.16)
        ends = np.minimum(np.linalg.norm(s.P - a, axis=1), np.linalg.norm(s.P - b, axis=1))
        mid = 0.5 * (np.asarray(a, float) + b)
        d = (np.asarray(b, float) - a) / np.linalg.norm(np.asarray(b, float) - a)
        along = ((s.P - mid) @ d)[:, None] * d
        slim = np.clip(ends / 0.13, 0.0, 1.0)[:, None] * 0.55 + 0.45
        s.P = mid + along + (s.P - mid - along) * slim * (1.0 + 0.30 * so.noise(s.P, 0.11, 3))[:, None]
        return s
    for k, y in enumerate(np.linspace(-0.96, 0.96, 9)):
        at = -0.1
        while at > -3.1:
            long = rng.uniform(0.3, 1.5)
            if rng.random() < 0.55:
                sag = rng.uniform(0.0, 0.10)
                bed.add(burnt((at, y, 1.165), (max(at - long, -3.15), y + rng.uniform(-0.04, 0.04), 1.165 - sag), 0.19, 0.03))
            at -= long + rng.uniform(0.1, 0.8)
    for y in (-1.09, 1.09):
        for z, share in ((1.20, 0.8), (1.36, 0.5), (1.52, 0.25)):
            at = -0.05
            while at > -3.0:
                long = rng.uniform(0.5, 1.6)
                if rng.random() < share:
                    bed.add(burnt((at, y, z), (max(at - long, -3.15), y, z - rng.uniform(0, 0.08)), 0.03, 0.14))
                at -= long + rng.uniform(0.0, 0.4)
    # the hoops of its tilt: two up, one leaning on them, one fallen in
    for k, (x, lean) in enumerate(((-0.10, 5), (-1.62, -9), (-2.38, 34), (-3.15, -62))):
        a = np.linspace(0, np.pi, 11)
        line = np.stack([np.full(11, x), 1.09 * np.sign(np.cos(a)) * np.abs(np.cos(a)) ** 0.45, 1.42 + 1.28 * np.sin(a) ** 0.6], 1)
        h = so.warped(so.tube(np.vstack([[(x, 1.09, 1.1)], line, [(x, -1.09, 1.1)]]), 0.018, "rod", 5), 0.05, 0.7, 40 + k)
        bed.add(so.moved(h, about=(x, 0, 1.12), pitch=lean))
    bed = so.warped(bed, 0.01, 0.6, 12)
    so.dent(bed, (-1.6, 0.0, 1.1), (0.9, 1.6, 0.5), (0.0, 0.0, -0.07))
    truck = Soup().add(out).add(cab).add(bed).add(inside)
    wheels = Soup()
    drop = None
    for k, name in enumerate(("wheel_front_l", "wheel_back_l", "wheel_back_r")):
        w, r = wheel(parts, pivots, name, twin=0.13 if "back" in name else 0.0, seed=50 + k)
        drop = pivots[name][2] - r if drop is None else drop
        wheels.add(so.moved(w, about=pivots[name], yaw=-13) if "front" in name else w)
    truck.P[:, 2] -= 0.06
    truck = so.moved(truck.add(wheels), at=(0, 0, -drop), about=(-1.7, 0.6, drop), roll=2.6, pitch=2.1)
    c = pivots["wheel_front_r"]
    off = so.moved(wheel(parts, pivots, "wheel_front_r", wires=1, seed=54)[0], at=(2.55 - c[0], -1.55 - c[1], 0.09 - c[2]), about=c, roll=84, yaw=30)
    ground = Soup().add(ash(3.7, 1.8, 43, 0.045)).add(litter(3.5, 2.0, 45, 22, 8))
    return truck.add(off).add(panel).add(door).add(ground), {"seed": 37, "soot": [(0.6, -0.95, 1.75, 0.4), (0.6, 0.95, 1.75, 0.4), (1.1, 0.0, 1.85, 0.45), (2.0, 0.6, 1.1, 0.5)]}


MAKERS = {"CityCarWreck": saloon, "CityCarWreckOver": over, "CityLorryWreck": lorry}
ABOUT = {"CityCarWreck": "Burnt-out motor car (our own design)", "CityCarWreckOver": "Open car thrown on its side (our own design)", "CityLorryWreck": "Burnt-out lorry (our own design)"}


# ---------------------------------------------------------------- its paint

def mixed(a, b, t):
    t = np.clip(t, 0, 1)[:, None]
    return a * (1 - t) + np.asarray(b, float) * t


def step(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def painted(P, N, S, look):
    """Each point's colour: what it is made of, how the fire went over it, and how much sky it sees."""
    sd = look["seed"]
    n1, n2, n3 = so.noise(P, 0.42, sd), so.noise(P, 0.13, sd + 1), so.noise(P, 0.055, sd + 2)
    run = so.noise(P * (1, 1, 0.18), 0.07, sd + 3)       # (what ran down it)
    up = np.clip(N[:, 2], 0, 1)
    rust = mixed(np.full((len(P), 3), (74.0, 46.0, 33.0)), (128, 80, 51), 0.5 + 0.6 * n2 + 0.35 * n1 + 0.25 * run + 0.2 * n3)
    rust = mixed(rust, (52, 38, 32), step(0.25, 0.8, n1 + 0.5 * n3))
    steel = mixed(rust, (98, 95, 92), 0.75 * step(0.15, 0.6, 0.7 * so.noise(P, 0.6, sd + 4) + 0.5 * n2 + 0.25 * up))
    steel = mixed(steel, (142, 134, 123), 0.55 * up * step(0.0, 0.55, n1 + 0.6 * n3))
    steel = mixed(steel, (30, 27, 25), 0.85 * step(0.2, 0.65, so.noise(P, 0.8, sd + 5) + 0.35 * n2 - 0.25 * up))
    for x, y, z, r in look.get("soot", ()):      # (what came out of a window and went up)
        d = np.linalg.norm((P - (x, y, z)) * (1, 1, 0.8), axis=1) / r
        steel = mixed(steel, (24, 22, 21), 0.95 * np.exp(-d ** 2) * (0.75 + 0.5 * n2))
    col = steel.copy()
    iron = np.isin(S, ("iron", "rod", "rim"))
    col[iron] = mixed(steel, (44, 38, 34), np.full(len(P), 0.45))[iron]
    coat = S == "coat"
    if coat.any():
        own = mixed(np.full((len(P), 3), (62.0, 66.0, 62.0)), (84, 86, 78), 0.5 + 0.5 * n1)
        own = mixed(own, (126, 116, 100), 0.45 * step(-0.1, 0.7, so.noise(P, 0.5, sd + 6) + 0.4 * n2) + 0.25 * up)
        own = mixed(own, rust, 0.9 * step(0.28, 0.5, so.noise(P, 0.24, sd + 7) + 0.5 * n3))
        own = mixed(own, (32, 29, 27), 0.9 * step(0.25, 0.6, so.noise(P, 0.9, sd + 8) + 0.3 * n2))
        col[coat] = own[coat]
    char = S == "char"
    col[char] = mixed(mixed(np.full((len(P), 3), (30.0, 27.0, 26.0)), (58, 52, 48), 0.5 + 0.6 * n3), (128, 122, 114), 0.8 * step(0.35, 0.8, n2 + 0.5 * n3 + 0.2 * up))[char]
    wire = S == "wire"
    col[wire] = mixed(np.full((len(P), 3), (92.0, 56.0, 38.0)), (54, 44, 38), 0.5 + 0.6 * n3)[wire]
    ash_ = S == "ash"
    far = np.hypot(P[:, 0] / max(np.abs(P[ash_, 0]).max(), 1e-3), P[:, 1] / max(np.abs(P[ash_, 1]).max(), 1e-3)) if ash_.any() else np.zeros(len(P))
    bed = mixed(np.full((len(P), 3), (42.0, 39.0, 37.0)), (112, 106, 99), 0.5 * step(-0.1, 0.6, n1 + 0.7 * n2) + 0.75 * step(0.55, 0.95, far + 0.15 * n1))
    bed = mixed(bed, (96, 62, 44), 0.4 * step(0.3, 0.7, so.noise(P, 0.3, sd + 9)))
    col[ash_] = bed[ash_]
    brick = S == "brick"
    col[brick] = mixed(mixed(np.full((len(P), 3), (126.0, 74.0, 56.0)), (96, 62, 52), 0.5 + 0.6 * so.noise(P, 0.5, sd)), (150, 142, 130), 0.45 * up + 0.3 * step(0, 0.6, n3))[brick]
    tyre = S == "tyre"
    col[tyre] = mixed(np.full((len(P), 3), (40.0, 38.0, 36.0)), (104, 97, 87), 0.45 * step(-0.2, 0.6, n1 + 0.5 * n3))[tyre]
    return col


def shaded(col, sky, S):
    """What the sky does not reach is black with soot, and dark."""
    k = np.where(S == "ash", 0.5, 1.0)
    dim = 1.0 - k * (1.0 - np.clip(0.36 + 1.05 * sky, 0, 1))
    soot = np.clip((0.45 - sky) / 0.40, 0, 1) * 0.55 * k
    out = mixed(col, (27, 25, 24), soot) * dim[:, None] * np.where(np.isin(S, ("ash", "brick")), 1.0, 1.22)[:, None]
    grey = out @ (0.3, 0.6, 0.1)      # (the battle's film look deepens a red: rust starts a little greyer than it is)
    return np.minimum(out + 0.16 * (grey[:, None] - out), 200.0)


# ---------------------------------------------------------------- its three levels

def plain(s, name):
    """Beyond some 110 m: a handful of blocks round what stands there, their paint the near one's own, evened."""
    out = Soup()
    solid = s.less("ash", "wire", "brick")
    solid = solid.keep(np.linalg.norm(np.cross(solid.P[solid.T[:, 1]] - solid.P[solid.T[:, 0]], solid.P[solid.T[:, 2]] - solid.P[solid.T[:, 0]]), axis=1) > 1e-7)
    if name == "CityCarWreck":
        cuts = [((0.55, -0.42, 0.25), (1.75, 0.42, 1.0)), ((-1.75, -0.7, 0.12), (0.52, 0.7, 0.90)), ((-1.75, -0.7, 0.85), (0.5, 0.7, 1.6)), ((0.45, -0.9, 0.0), (1.85, -0.38, 0.75)), ((0.45, 0.38, 0.0), (1.85, 0.8, 0.75)), ((0.55, 0.0, 0.95), (1.6, 0.4, 1.7))]
    elif name == "CityCarWreckOver":
        cuts = [((0.55, -2, 0), (2.1, 2, 2)), ((-2.0, -2, 0), (0.55, 2, 2))]
    else:
        cuts = [((1.2, -0.65, 0.5), (3.2, 0.65, 1.6)), ((0.0, -1.1, 0.5), (1.3, 1.1, 2.2)), ((-3.4, -1.2, 0.65), (0.1, 1.2, 1.25)), ((1.2, -1.2, 0.1), (2.9, -0.55, 1.0)), ((1.2, 0.55, 0.1), (2.9, 1.2, 1.0)), ((-2.4, -1.1, 0.0), (-1.2, -0.5, 0.75)), ((-2.4, 0.5, 0.0), (-1.2, 1.1, 0.75))]
    for lo, hi in cuts:
        one, _ = so.split(solid, lo, hi)
        if len(one.T) < 8:
            continue
        lo_, hi_ = np.quantile(one.P, 0.02, axis=0), np.quantile(one.P, 0.98, axis=0)
        block = so.hull(np.clip(one.P, lo_, hi_), "skin")
        if len(block.T) > 44:
            block = so.thinned(block, 44, least=0)
        out.add(block)
    return out


def level(s, look, sky_far=2.5):
    P, N, T, S = so.corners(s)
    return P, N, T, shaded(painted(P, N, S, look), so.open_sky(P, N, T, far=sky_far), S)


def palette(cols, most=96):
    """A few score colours for all the points' (the file names each point's paint by its number)."""
    Q = np.vstack(cols)
    rng = np.random.default_rng(3)
    C = Q[rng.choice(len(Q), most, replace=False)]
    for _ in range(14):
        near = ((Q[:, None] - C[None]) ** 2).sum(2).argmin(1)
        for k in range(most):
            if (near == k).any():
                C[k] = Q[near == k].mean(0)
    return np.round(C).clip(0, 255).astype(int)


def write(name, levels, out):
    C = palette([lv[3] for lv in levels.values()])
    d = {"name": ABOUT[name], "about": "Made by tools/city-wrecks/make.py from our own vehicles. Metres; x forward, y right, z up. Paints: each point's number in `colours`.",
         "kind": "scenery", "colours": ["%02X%02X%02X" % tuple(c) for c in C], "paint_names": ["burnt%d" % k for k in range(len(C))]}
    for key, (P, N, T, col) in levels.items():
        paint = ((col[:, None] - C[None]) ** 2).sum(2).argmin(1)
        d[key] = {"points": [round(float(v), 3) + 0.0 for v in (P * (1, -1, 1)).ravel()], "facings": [round(float(v), 2) + 0.0 for v in (N * (1, -1, 1)).ravel()],
                  "paints": paint.tolist(), "triangles": T[:, [0, 2, 1]].ravel().tolist()}
    near = levels["near"][0]
    size = near.max(0) - near.min(0)
    d.update({"parts": [{"name": "body", "parent": -1, "pivot": [0.0, 0.0, 0.0], "kind": "fixed"}], "sockets": [], "clips": {}, "foot_m": round(float(np.hypot(near[:, 0], near[:, 1]).max()), 2),
              "high_m": round(float(near[:, 2].max()), 2), "region": "city", "long": round(float(size[0]), 2), "wide": round(float(size[1]), 2), "high": round(float(near[:, 2].max()), 2)})
    os.makedirs(out, exist_ok=True)
    with open(os.path.join(out, name + ".json"), "w") as f:
        json.dump(d, f, separators=(",", ":"))
        f.write("\n")


def make(name, near=4200, middle=900, fine=0.19):
    whole, look = MAKERS[name]()
    whole = whole.weld()
    flat, bricks = whole.only("ash"), whole.only("brick")
    metal = whole.less("ash", "brick")
    # (thinned for its shape, then its outer skins diced again for their paint: rust is laid by the point)
    one = so.thinned(metal, near, small=0.03, spare=("rod", "rim", "tyre"))
    P, N, T, S = so.corners(one)
    sky = so.open_sky(P, N, T, rays=24)
    skins = np.isin(S[T[:, 0]], ("skin", "coat")) & (sky[T].mean(1) > 0.42)
    outer = so.diced(Soup(P, T, S[T[:, 0]]), fine, lambda s, r=_near(P[T[skins]].mean(1)): r(s))
    mid = so.thinned(metal.less("wire"), middle, small=0.14, spare=(), least=12)
    levels = {"near": level(Soup().add(outer).add(flat).add(bricks), look), "mid": level(Soup().add(mid).add(so.thinned(flat, 110)), look),
              "far": level(Soup().add(plain(whole, name)).add(so.thinned(flat, 36)), look)}
    print(name, "whole", len(whole.T), *(f"{k} {len(v[2])} triangles {len(v[0])} points" for k, v in levels.items()), flush=True)
    return levels


def _near(mids):
    """Which triangles of a soup lie on the skins to be diced: 1, or 0."""
    tree = KDTree(len(mids))
    for k, m in enumerate(mids):
        tree.insert(Vector(m), k)
    tree.balance()

    def ask(s):
        on = np.isin(s.S, ("skin", "coat"))
        out = np.zeros(len(s.T))
        for k in np.flatnonzero(on):
            t = s.P[s.T[k]]
            long = np.linalg.norm(t - np.roll(t, 1, 0), axis=1).max()
            wide = np.linalg.norm(np.cross(t[1] - t[0], t[2] - t[0])) / long      # (a sliver holds no more paint for being cut up)
            out[k] = min(1.0, 2.2 * wide / long) if tree.find(Vector(t.mean(0)))[2] < 0.6 * long else 0.0
        return out
    return ask


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("names", nargs="*", default=list(MAKERS))
    ap.add_argument("--out", default=os.path.join(MODELS, "City"))
    a = ap.parse_args()
    bpy.ops.wm.read_factory_settings(use_empty=True)
    for name in a.names or MAKERS:
        write(name, make(name), a.out)


if __name__ == "__main__":
    main()
