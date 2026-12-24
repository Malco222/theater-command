#!/usr/bin/env python3
"""THE BARK of the ground battle's trees (release 2, the trial "filmtrees"; Brian, 24 December 2026: "Make it look great",
"Make this the new go forward standard on all graphicw"). Until now a trunk was a smooth tube in one colour, and the
dark inside a spruce or a hedge a smooth lump. This draws T_LandBark.png, eight barks in two rows of four, each 448
points square, its edges meeting its own (it repeats round a trunk and up it) with 32 points of itself round it, so
that a smaller copy of the picture does not take in its neighbour:

  1 furrowed (oak)      2 netted (ash, elm, poplar, willow)   3 smooth (beech, the jungle's)   4 birch
  5 plated (pine)       6 scaled (spruce)                     7 ringed (palms)                 8 the tangle of dead twigs
                                                                                                within a spruce or a hedge

in the order of LandTree::Rind. Red and green: which way each place leans off the trunk's face, round it and up it (0.5
none). Blue: how light it is (0.5 as the wood is painted; its cracks near black). Read straight, not as sRGB, by
M_LandBark (Tools/build_content.py). All of it is worked out here, from noise and cells; nothing is fetched or copied.

  python3 Tools/land_look/make_bark_textures.py [--out DIR]
"""
import argparse
import os
from concurrent.futures import ProcessPoolExecutor

import numpy as np
from PIL import Image

CELL, EDGE = 512, 32
TILE = CELL - 2 * EDGE  # (one bark, before its own edges are laid round it)
FINE = 2                # (worked out so many times finer)
S = TILE * FINE


def noise(rng, across, along, octaves=4, fall=0.55):
    """Noise that meets itself at its edges: so many waves across and along, then finer; mean 0, spread 1."""
    fy, fx = np.fft.fftfreq(S) * S, np.fft.rfftfreq(S) * S
    out = np.zeros((S, S), dtype=np.float64)
    for k in range(octaves):
        a, b = across * 2 ** k, along * 2 ** k
        ring = np.exp(-((np.hypot(fx[None, :] / a, fy[:, None] / b) - 1.0) / 0.45) ** 2)
        f = np.fft.rfft2(rng.standard_normal((S, S))) * ring
        n = np.fft.irfft2(f, s=(S, S))
        out += n / n.std() * fall ** k
    return out / out.std()


def cells(rng, nx, ny, bend_x, bend_y, loose=0.42, slip=0.5):
    """Cells nx by ny over the tile, each grown round its own point, bent by bend_x, bend_y (shares of the tile). Gives
    how far each place is from its cell's rim (0 on it, about 1 at its middle), each cell's own number (0 to 1) and where
    the place lies in it, from its point (in cells, across and up)."""
    yy, xx = np.mgrid[0:S, 0:S].astype(np.float64) / S
    px, py = (xx + bend_x) * nx, (yy + bend_y) * ny
    ix, iy = np.floor(px).astype(int), np.floor(py).astype(int)
    jx = 0.5 + loose * rng.uniform(-1, 1, (ny, nx)) + slip * (np.arange(ny)[:, None] % 2) - 0.5 * slip
    jy = 0.5 + loose * rng.uniform(-1, 1, (ny, nx))
    own = rng.uniform(0, 1, (ny, nx))
    best = np.full((S, S), 1e9)
    second = np.full((S, S), 1e9)
    who, ax, ay = np.zeros((S, S)), np.zeros((S, S)), np.zeros((S, S))
    for dy in range(-2, 3):
        for dx in range(-2, 3):
            cx, cy = ix + dx, iy + dy
            mx, my = cx % nx, cy % ny
            ox, oy = px - (cx + jx[my, mx]), py - (cy + jy[my, mx])
            d = np.hypot(ox, oy)
            near = d < best
            second = np.where(near, best, np.minimum(second, d))
            who = np.where(near, own[my, mx], who)
            ax, ay = np.where(near, ox, ax), np.where(near, oy, ay)
            best = np.where(near, d, best)
    return second - best, who, ax, ay


def step(lo, hi, x):
    t = np.clip((x - lo) / (hi - lo), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def strokes(rng, count, long_lo, long_hi, wide, slant, bow=0.0):
    """Sticks laid one over another: the height of the topmost at each place and its own number, meeting at the edges."""
    high, own = np.zeros((S, S)), np.zeros((S, S))
    yy, xx = np.mgrid[0:S, 0:S].astype(np.float32) / S
    for k in range(count):
        cx, cy, a = rng.uniform(), rng.uniform(), rng.normal(0.0, slant)
        long, thick = rng.uniform(long_lo, long_hi), wide * rng.uniform(0.5, 1.3)
        dx, dy = (xx - cx + 0.5) % 1.0 - 0.5, (yy - cy + 0.5) % 1.0 - 0.5
        along, off = dx * np.cos(a) + dy * np.sin(a), -dx * np.sin(a) + dy * np.cos(a)
        off = off + bow * rng.uniform(-1, 1) * along * along
        body = 1.0 - (off / thick) ** 2 - np.maximum(0.0, np.abs(along) / long - 0.8) * 5.0
        level = 0.3 + 0.7 * k / count
        h = np.where(body > 0.0, level + 0.16 * np.sqrt(np.maximum(body, 0.0)), 0.0)
        over = h > high
        high, own = np.where(over, h, high), np.where(over, rng.uniform(), own)
    return high, own


def furrowed(rng):
    # an oak: long ridges that part and join again, deep black cracks between them, each ridge broken across
    bx, by = 0.016 * noise(rng, 4, 2) + 0.005 * noise(rng, 16, 6, 2), 0.04 * noise(rng, 4, 2)
    rim, own, _, _ = cells(rng, 11, 2, bx, by, 0.34, 0.5)
    rim2, own2, _, _ = cells(rng, 15, 13, bx * 1.4 + 0.008 * noise(rng, 14, 8, 2), by, 0.42)
    # (a crack is as wide as it is told on the trunk, not in the long cells' own measure)
    high = step(0.03, 0.5, rim) ** 0.8 * (0.8 + 0.3 * own) - 0.13 * (1.0 - step(0.0, 0.13, rim2))
    high += 0.07 * noise(rng, 26, 4, 3) + 0.018 * noise(rng, 90, 40, 2)
    deep = step(0.03, 0.36, rim)
    tone = (0.16 + 0.42 * deep) * (0.86 + 0.28 * own2) * (0.8 + 0.2 * step(0.0, 0.13, rim2)) + 0.03 * noise(rng, 60, 20, 3)
    return high * 0.05, tone + 0.05 * deep * step(0.5, 1.8, noise(rng, 3, 2, 3))


def netted(rng):
    # an ash or an elm: two sets of sharp ridges that cross aslant, tall narrow lozenges of dark between them
    yy, xx = np.mgrid[0:S, 0:S] / S
    ridge = np.zeros((S, S))
    for way in (1, -1):
        bend = 0.17 * noise(rng, 3, 2, 3) + 0.07 * noise(rng, 12, 7, 2)
        at = (9 * xx + way * 2 * yy + bend) % 1.0
        # (broad and narrow by turns, and broken off here and there)
        wide = 0.225 + 0.05 * noise(rng, 6, 4, 2)
        stands = 0.86 + 0.14 * noise(rng, 5, 6, 2)
        ridge = np.maximum(ridge, step(1.0, 0.0, np.abs(at - 0.5) / wide.clip(0.1, 0.36)) ** 0.7 * stands.clip(0.35, 1.1))
    grain = noise(rng, 34, 5, 3)
    high = ridge + 0.09 * grain + 0.02 * noise(rng, 90, 50, 2)
    # (a thin crack across a ridge now and then)
    rim2, own2, _, _ = cells(rng, 13, 11, 0.01 * noise(rng, 14, 8, 2), 0.01 * noise(rng, 6, 6, 2), 0.42)
    high -= 0.1 * (1.0 - step(0.0, 0.1, rim2)) * ridge
    tone = (0.2 + 0.3 * step(0.05, 0.75, ridge)) * (0.88 + 0.24 * own2) + 0.03 * grain + 0.025 * noise(rng, 60, 24, 3)
    return high * 0.036, tone + 0.05 * step(0.6, 1.8, noise(rng, 3, 3, 4))


def smooth(rng):
    # a beech: a grey skin, faint wrinkles round it, blotches of lichen, an old branch's eye here and there
    wrinkle = noise(rng, 3, 26, 3) * (0.4 + 0.6 * step(-0.5, 1.2, noise(rng, 2, 3, 2)))
    high = 0.16 * wrinkle + 0.16 * noise(rng, 7, 6, 3) + 0.03 * noise(rng, 70, 60, 2)
    lichen = step(0.55, 1.15, noise(rng, 5, 5, 5, 0.65))
    dark = step(0.5, 2.1, noise(rng, 3, 2, 4))
    yy, xx = np.mgrid[0:S, 0:S] / S
    eyes = np.zeros((S, S))
    for _ in range(3):
        cx, cy, r = rng.uniform(), rng.uniform(), rng.uniform(0.02, 0.04)
        dx, dy = (xx - cx + 0.5) % 1.0 - 0.5, (yy - cy + 0.5) % 1.0 - 0.5
        # (the healed eye, and its brow: two folds running down from it)
        d = np.hypot(dx, dy * 1.8) / r
        brow = np.hypot(dx * 0.62, dy + 0.5 * r - 0.9 * dx * dx / r) / r
        eyes = np.maximum(eyes, 0.8 * np.exp(-((d - 0.7) / 0.3) ** 2) + 0.4 * np.exp(-(np.abs(dy + 1.1 * r - 0.35 * np.abs(dx) ** 1.5 / r ** 0.5) / (0.16 * r)) ** 2) * np.exp(-(brow / 1.3) ** 2))
    tone = 0.49 + 0.022 * wrinkle + 0.09 * lichen - 0.17 * dark - 0.2 * eyes + 0.022 * noise(rng, 40, 40, 3)
    return (high - 0.6 * eyes + 0.12 * lichen) * 0.012, tone


def birch(rng):
    # a birch: white skin peeling round in thin sheets, short black scars across it, rough black where it has split
    high = 0.035 * noise(rng, 2, 14, 3) + 0.03 * noise(rng, 60, 60, 2)
    tone = 0.52 + 0.022 * noise(rng, 2, 20, 3) + 0.022 * noise(rng, 6, 6, 4)
    yy, xx = np.mgrid[0:S, 0:S] / S
    wave = 0.004 * noise(rng, 8, 4, 2)
    scars = np.zeros((S, S))
    for k in range(90):
        cx, cy = rng.uniform(), rng.uniform()
        big = k < 9
        w, h = (rng.uniform(0.09, 0.2), rng.uniform(0.012, 0.03)) if big else (rng.uniform(0.012, 0.06), rng.uniform(0.0025, 0.006))
        dx, dy = (xx - cx + 0.5) % 1.0 - 0.5, (yy + wave - cy + 0.5) % 1.0 - 0.5
        d = np.hypot(dx / w, dy / h * (1.0 + (0.4 * np.abs(np.sin(dx * 90.0 + k)) if big else 0.0)))
        scars = np.maximum(scars, 1.0 - step(0.7, 1.15, d))
    split = step(1.15, 1.9, noise(rng, 3, 2, 5, 0.66))
    peel = step(1.0, 1.25, noise(rng, 2, 9, 3)) * 0.5
    dark = np.maximum(scars, split)
    rough = noise(rng, 26, 20, 3)
    tone = tone * (1.0 - 0.8 * dark) + 0.03 * rough * split - 0.07 * peel
    return (high - 0.5 * dark + 0.45 * split * rough * 0.4 + 0.25 * peel) * 0.02, tone


def plated(rng):
    # a pine: big thick plates parted by dark cracks, each built of thin flakes laid one on another
    bx, by = 0.026 * noise(rng, 4, 3) + 0.009 * noise(rng, 14, 10, 2), 0.026 * noise(rng, 4, 4)
    rim, own, _, _ = cells(rng, 6, 3, bx, by, 0.4, 0.5)
    flakes = 0.75 * noise(rng, 7, 4, 5, 0.6) + own * 2.0
    layer = np.floor(flakes * 2.4) / 2.4 + step(0.72, 1.0, (flakes * 2.4) % 1.0) / 2.4
    plate = step(0.02, 0.2, rim)
    high = plate * (0.7 + 0.2 * layer) + 0.012 * noise(rng, 60, 60, 2)
    tone = (0.12 + 0.42 * plate) * (0.92 + 0.2 * np.clip(layer - 1.0, -1.2, 1.2)) + 0.022 * noise(rng, 50, 50, 3) * plate
    return high * 0.042, tone


def scaled(rng):
    # a spruce: small round flakes, each standing off at its lower edge, grey with lichen
    bx, by = 0.012 * noise(rng, 5, 5), 0.012 * noise(rng, 5, 5)
    rim, own, _, ay = cells(rng, 10, 9, bx, by, 0.42, 0.5)
    rim2, own2, _, ay2 = cells(rng, 17, 16, bx * 1.5, by * 1.5, 0.42, 0.5)
    flake, flake2 = step(0.0, 0.16, rim), step(0.0, 0.2, rim2)
    lifted = step(0.35, 0.65, own)
    high = flake * (0.5 + 0.4 * own + 0.35 * lifted * ay) + 0.3 * flake2 * (0.5 + 0.5 * own2 + 0.4 * ay2) + 0.03 * noise(rng, 60, 60, 2)
    grey = step(0.4, 1.3, noise(rng, 4, 4, 4))
    tone = (0.2 + 0.24 * flake + 0.12 * flake2) * (0.84 + 0.32 * own2) + 0.08 * grey + 0.025 * noise(rng, 60, 60, 3)
    return high * 0.026, tone


def ringed(rng):
    # a palm: the scars of its fallen leaves, ring over ring, each lip worn, cracks up and down between them
    yy, xx = np.mgrid[0:S, 0:S] / S
    at = (yy + 0.012 * noise(rng, 2, 2, 3) + 0.004 * noise(rng, 20, 6, 2)) * 5.0
    part = at % 1.0
    lip = np.exp(-((part - 0.1) / 0.07) ** 2) + np.exp(-((part - 1.1) / 0.07) ** 2)
    under = np.exp(-((part - 0.97) / 0.045) ** 2) + np.exp(-((part + 0.03) / 0.045) ** 2)
    ridge = noise(rng, 40, 4, 3)
    crack = step(1.25, 1.8, noise(rng, 26, 3, 3))
    high = 0.55 * (1.0 - part) + 0.4 * lip - 0.5 * under - 0.4 * crack + 0.09 * ridge
    tone = 0.46 + 0.1 * lip - 0.24 * under - 0.2 * crack + 0.03 * ridge + 0.04 * noise(rng, 5, 5, 4)
    return high * 0.018, tone


def tangled(rng):
    # what one sees between a spruce's boughs or a hedge's leaves: dead twigs one over another, and the dark behind them
    big, own = strokes(rng, 70, 0.14, 0.4, 0.0075, 1.0, 1.2)
    small, own2 = strokes(rng, 420, 0.03, 0.12, 0.0035, 1.4, 3.0)
    high = np.maximum(big * 1.05, small)
    who = np.where(big * 1.05 > small, own, own2)
    tone = np.where(high > 0.0, 0.1 + 0.62 * (high - 0.25).clip(0, 1) * (0.7 + 0.6 * who), 0.07)
    return high * 0.03, tone + 0.012 * noise(rng, 30, 30, 2)


BARKS = (furrowed, netted, smooth, birch, plated, scaled, ringed, tangled)


def bark(k):
    rng = np.random.default_rng(1944 + 17 * k)
    high, tone = BARKS[k](rng)
    # (how it leans: its height's fall across and up, a tile as wide as it is high)
    right = (np.roll(high, -1, 1) - np.roll(high, 1, 1)) * 0.5 * S
    down = (np.roll(high, -1, 0) - np.roll(high, 1, 0)) * 0.5 * S
    size = np.sqrt(1.0 + right ** 2 + down ** 2)
    parts = np.stack([-right / size, -down / size, np.clip(tone, 0.02, 1.0)], axis=-1)
    parts = parts.reshape(TILE, FINE, TILE, FINE, 3).mean(axis=(1, 3))
    # (as light on the whole as the wood's paint, so that a trunk far off, drawn without it, is no other colour)
    aim = 0.24 if BARKS[k] is tangled else 0.47
    parts[..., 2] = np.clip(parts[..., 2] * aim / parts[..., 2].mean(), 0.0, 1.0)
    parts[..., :2] = 0.5 + 0.5 * parts[..., :2]
    return np.pad(parts, ((EDGE, EDGE), (EDGE, EDGE), (0, 0)), mode="wrap")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", default=os.path.dirname(os.path.abspath(__file__)))
    args = ap.parse_args()
    img = np.zeros((2 * CELL, 4 * CELL, 3))
    with ProcessPoolExecutor() as pool:
        for k, parts in enumerate(pool.map(bark, range(len(BARKS)))):
            y, x = (k // 4) * CELL, (k % 4) * CELL
            img[y:y + CELL, x:x + CELL] = parts
            print(f"{k + 1} {BARKS[k].__name__:9s} light {parts[..., 2].mean():.2f} spread {parts[..., 2].std():.2f}, leans {np.abs(parts[..., :2] - 0.5).mean() * 2:.2f}")
    path = os.path.join(args.out, "T_LandBark.png")
    Image.fromarray(np.uint8(np.round(img * 255.0)), "RGB").save(path)
    print(f"wrote {path}")


if __name__ == "__main__":
    main()
