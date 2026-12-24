#!/usr/bin/env python3
"""
T_LandFire.png and T_AirFire.png, the sheets of the land and air battles' filmed fires, from battle_fire's frames
(make_sheets.sh runs both):

    python3 sheet.py wreck|slip <battle_fire's folder> <metres across the simulated box> <out.png> [frames only, e.g. 0,20,40: a look, no sheet]

64 pictures, one loop: the frames past the 64th are blended into its first, so the last runs on into the first without a
jump. A picture's colour is a BRIGHTEST'th of the light, kept as a picture keeps it (to the power 1 / 2.2); its alpha is
how much it hides. FlameGain in the material makes the light whole again (BATTLE_FIRE_LOOK_HLSL, Tools/build_content.py).
  wreck  8 across, 8 down, each twice as tall as wide: a fire standing on a deck, its foot at the picture's foot, with the
         start of its own black smoke, which thins out toward the top where the battle's smoke takes over;
  slip   4 across, 16 down, each four times as long as tall: a fire in the slipstream, held at the picture's left edge,
         the air going to the right.
"""
import glob
import os
import sys
from concurrent.futures import ProcessPoolExecutor

import numpy as np
from PIL import Image

PICTURES, SPARE = 64, 8
BRIGHTEST = 3.0
# (kind: pictures across, dots across and down, the share of the box's width a picture shows, looked down on by degrees)
KINDS = {"wreck": (8, 256, 512, .75, 6.0), "slip": (4, 512, 128, .94, 0.0)}

HEATS = np.array([0, .20, .32, .46, .65, .9, 1.3, 1.9])
GLOW = (np.array([0, .04, .32, .90, 1.60, 2.3, 2.9, 3.3]),        # red
        np.array([0, .003, .045, .20, .50, .95, 1.45, 1.9]),      # green
        np.array([0, .0005, .0025, .010, .035, .11, .29, .55]))   # blue: a sooty flame is hardly ever white
SOOT = np.array([.0240, .0220, .0205], np.float32)   # what daylight leaves on the thick smoke itself
# And the sky's light on a standing fire's smoke: the battle's own light is not on a picture, so by day it lies in the
# picture itself (without it that smoke is a flat black hole in the land battles' grade) and the material takes it out again
# as the day goes: BATTLE_FIRE_LOOK_HLSL knows it by its blue, which hardly any flame has, so its colour stays near these three.
SKY = np.array([.215, .197, .180], np.float32)
SKY_FROM = ((.4, 0, 0), (.2, 1, 0), (.2, -1, 0), (.2, 0, 1))   # (its shares: straight down, slanting in from either side, and from the eye's)
SKY_DEEP = 2.0                                         # how fast the smoke wears it away, for how much the smoke hides
EMBER = np.array([1.5, .40, .065], np.float32)        # and the flames' own light in it, where they are near
SOOTY = {"wreck": 1.6, "slip": .5}                     # how much its soot hides: a fire in the wind has air enough and burns cleaner
THICK = {"wreck": 5.0, "slip": 7.0}                    # how much a metre of flame shows and of soot hides: a small fire's are thicker

STREAK = .25                                           # metres: how far the fire in the slipstream goes while a picture is taken


def smooth(q):
    q = np.clip(q, 0, 1)
    return q * q * (3 - 2 * q)


def blurred(box, r):
    """A box of cells, each the mean of those within r of it along each way, twice over."""
    for way in range(3):
        for _ in range(2):
            n = box.shape[way]
            ends = np.repeat(box.take([0], way), r + 1, way), np.repeat(box.take([-1], way), r, way)
            run = np.cumsum(np.concatenate([ends[0], box, ends[1]], way), way, dtype=np.float32)
            box = (run.take(range(2 * r + 1, 2 * r + 1 + n), way) - run.take(range(n), way)) / (2 * r + 1)
    return box


def streaked(box, n):
    """A box, each cell the mean of n along the wind: what a film camera's shutter does to a fire that flies."""
    run = np.cumsum(np.concatenate([np.repeat(box[:1], n // 2 + 1, 0), box, np.repeat(box[-1:], n - n // 2 - 1, 0)]), 0, dtype=np.float32)
    return (run[n:] - run[:-n]) / n


def skylit(soot, deep):
    """How much of the sky's light reaches each cell of smoke, 0 to 1, worn away by the smoke it comes through (deep: by a
    cell of soot 1). So the tops and shoulders of its lumps are light and the folds between them dark."""
    found = np.zeros_like(soot)
    for share, aside, toward in SKY_FROM:
        come = np.zeros(soot.shape[1:], np.float32)
        step = deep * float(np.sqrt(1 + aside * aside + toward * toward))
        for k in range(soot.shape[0] - 1, -1, -1):
            if aside:
                come = np.roll(come, aside, 1)
                come[:, 0 if aside > 0 else -1] = 0
            if toward:
                come = np.roll(come, toward, 0)
                come[:toward] = 0
            here = come + .5 * step * soot[k]
            found[k] += share * np.exp(-here)
            come = here + .5 * step * soot[k]
    return found


def frame(job):
    """One frame of the fire: the light that comes to the eye, foot down, and how much it hides."""
    kind, path, metres = job
    raw = np.fromfile(path, dtype=np.uint8)
    nx, ny, nz = np.frombuffer(raw[:12].tobytes(), np.int32)
    heat, soot = (raw[12:].reshape(2, nz, ny, nx)[k].astype(np.float32) / 170 for k in (0, 1))
    cell = metres / nx
    if kind == "slip":
        heat, soot = (streaked(box, round(STREAK / cell)) for box in (heat, soot))
    thick = THICK[kind]
    hot = np.clip((heat - .18) / .22, 0, 1)
    # (the flames' light in the smoke about them: spread over a tenth of the box, a quarter of the cells is plenty)
    q = 4
    shape = nz // q, ny // q, nx // q
    lit = (hot * heat * heat)[:shape[0] * q, :shape[1] * q, :shape[2] * q].reshape(shape[0], q, shape[1], q, shape[2], q).mean((1, 3, 5))
    lit = blurred(lit, max(1, round(.05 * metres / (cell * q))))
    sky = skylit(soot * (1 - .75 * hot), SKY_DEEP * SOOTY[kind] * thick * cell) if kind == "wreck" else None
    slant = np.tan(np.radians(KINDS[kind][4]))
    n = int(round(KINDS[kind][3] * nx))
    left, tall = (nx - n) // 2, nz + int(ny * slant) + 2
    light, clear = np.zeros((tall, n, 3), np.float32), np.ones((tall, n), np.float32)
    up, over = np.minimum(np.arange(nz) // q, shape[0] - 1), np.minimum((left + np.arange(n)) // q, shape[2] - 1)
    for j in range(ny):  # (from the eye inward; each slice farther off stands a little higher in the picture)
        t, s, h = (box[:, j, left:left + n] for box in (heat, soot, hot))
        near = lit[up, min(j // q, shape[1] - 1)][:, over]
        burns, hides = h * (.9 + 1.5 * s), s * (1 - .75 * h) * SOOTY[kind]
        stops = 1 - np.exp(-(burns + hides) * cell * thick)
        share = (burns / np.maximum(burns + hides, 1e-6))[..., None]
        shine = np.stack([np.interp(t, HEATS, g) for g in GLOW], -1).astype(np.float32)
        body = SOOT + near[..., None] * EMBER
        if sky is not None:
            body = body + sky[:, j, left:left + n, None] * SKY
        ink = np.concatenate([(shine * share + body * (1 - share)) * stops[..., None], stops[..., None]], -1)
        rise = j * slant
        at, part = int(rise), rise - int(rise)
        laid = np.zeros((nz + 1, n, 4), np.float32)
        laid[:-1] += (1 - part) * ink
        laid[1:] += part * ink
        rows = slice(at, at + nz + 1)
        light[rows] += clear[rows][..., None] * laid[..., :3]
        clear[rows] *= 1 - laid[..., 3]
    return light[::-1], 1 - clear[::-1]


def picture(kind, light, hides):
    _, wide, high, _, _ = KINDS[kind]
    n = light.shape[1]
    long_ = min(int(round(n * max(wide, high) / min(wide, high))), light.shape[0])
    light, hides = light[-long_:], hides[-long_:]
    v, u = (np.arange(long_) + .5) / long_, (np.arange(n) + .5) / n
    foot = smooth((1 - v) / .012)[:, None]
    if kind == "wreck":
        # (its smoke goes on in the battle's own, whose pieces are born inside its upper half: there it is worn away from its
        # sides in and toward the top, by how much smoke there is and not by a veil over all of it, so it ends in lumps and
        # rags and never along the straight sides of the box it burned in)
        side = (np.minimum(u, 1 - u)[None, :] - .015) / (.09 + .24 * smooth((.62 - v) / .5))[:, None]
        worn = (smooth(side) * smooth((v - .03) / .5)[:, None]) ** 2.2
        solid = (1 - np.clip(1 - hides, 1e-4, 1) ** worn) / np.maximum(hides, 1e-4)
    else:
        solid = smooth(v / .45)[:, None] * smooth((np.minimum(u, 1 - u) - .005) / .10)[None, :]
    solid = np.minimum(solid, 1) * foot
    layers = np.concatenate([light * solid[..., None], (hides * solid)[..., None]], -1)
    if kind == "slip":
        layers = np.rot90(layers, -1)  # (aft to the right)
    sized = lambda box, w, h, way: np.stack([np.asarray(Image.fromarray(np.ascontiguousarray(box[..., c])).resize((w, h), way)) for c in range(4)], -1)
    small = sized(layers, wide, high, Image.HAMMING)
    # (where hardly anything is there the colour is its neighbours', so nothing foreign bleeds into an edge)
    about = sized(sized(small, wide // 8, high // 8, Image.BOX), wide, high, Image.BILINEAR)
    weighed = small + .02 * about
    colour = np.clip(weighed[..., :3] / np.maximum(weighed[..., 3:], 1e-5) / BRIGHTEST, 0, 1) ** (1 / 2.2)
    return (np.concatenate([colour, np.clip(small[..., 3:], 0, 1)], -1) * 255 + .5).astype(np.uint8)


def main():
    kind, folder, metres, out = sys.argv[1], sys.argv[2], float(sys.argv[3]), sys.argv[4]
    paths = sorted(glob.glob(os.path.join(folder, "g*.bin")))
    across, wide, high, _, _ = KINDS[kind]
    if len(sys.argv) > 5:
        paths = [paths[int(i)] for i in sys.argv[5].split(",")]
    elif len(paths) < PICTURES + SPARE:
        sys.exit(f"{len(paths)} frames: {PICTURES + SPARE} are needed, to blend the end into the start")
    with ProcessPoolExecutor(4) as pool:
        frames = list(pool.map(frame, [(kind, path, metres) for path in paths[:PICTURES + SPARE]]))
    if len(sys.argv) > 5:
        sheet = np.concatenate([picture(kind, *each) for each in frames], 1 if kind == "wreck" else 0)
    else:
        mix = lambda new, old, share: tuple(a * share + b * (1 - share) for a, b in zip(new, old))
        frames = [mix(frames[i], frames[PICTURES + i], float(smooth((i + .5) / SPARE))) if i < SPARE else frames[i] for i in range(PICTURES)]
        sheet = np.zeros((PICTURES // across * high, across * wide, 4), np.uint8)
        for i, each in enumerate(frames):
            r, c = divmod(i, across)
            sheet[r * high:(r + 1) * high, c * wide:(c + 1) * wide] = picture(kind, *each)
    Image.fromarray(sheet).save(out)
    print(f"{out}: {sheet.shape[1]} by {sheet.shape[0]}, covered {(sheet[..., 3] > 8).mean():.0%}")


if __name__ == "__main__":
    main()
