#!/usr/bin/env python3
"""
T_SeaFire.png, the sheet of the sea battle's filmed fires, from the two simulations (make_sheet.sh runs all three):

    python3 sheet.py <oil_fire's folder> <billow's file> <billow's cells a side> <out.png> [a picture's side]

Eight pictures across and sixteen down, 256 a side unless told: 64 of flames, 8 by 8, over 64 of smoke. Read row by row;
each half is one loop: the frames past the 64th are blended into its first, so the last runs on into the first without a jump.
  flames  colour and how solid they are: a stretch of burning slick looked at from a little above, as from a ship's bridge or
          a low aircraft, so its nearest patches burn in front and its foot is the slick's own ragged edge; its black smoke in
          front of and between its flames, reddened by them. The colour is a BRIGHTEST'th of the light, kept as a picture
          keeps it (to the power 1 / 2.2): FlameGain in the material makes it whole again;
  smoke   red the light that comes to it from the right, green from above, blue from the left, alpha how thick it is.
What reads it: SEA_FIRE_LOOK_HLSL in Tools/build_content.py.
"""
import glob
import os
import sys
from concurrent.futures import ProcessPoolExecutor

import numpy as np
from PIL import Image

PICTURES, ACROSS = 64, 8
SPARE = 8         # so many more, blended into a loop's first ones (more, and a quarter of it is two pictures at once: dull)
TILE = int(sys.argv[5]) if len(sys.argv) > 5 else 256
METRES = 30.0     # the simulated box's width (make_sheet.sh gives oil_fire the same)
SPAN = 28.0       # how much of it a picture shows, both ways
FROM_ABOVE = 11.0 # the eye looks down on it by so many degrees
BRIGHTEST = 3.0   # the light that is a picture's 255 (FlameGain's 3.0 in Tools/build_content.py)

HEATS = np.array([0, .20, .32, .46, .65, .9, 1.3, 1.9])
GLOW = (np.array([0, .04, .32, .90, 1.60, 2.3, 2.9, 3.3]),        # red
        np.array([0, .003, .045, .20, .50, .95, 1.45, 1.9]),      # green
        np.array([0, .0005, .0025, .010, .035, .11, .29, .55]))   # blue: a sooty flame is hardly ever white
SOOT = np.array([.0240, .0220, .0205], np.float32)   # what daylight leaves on the thick smoke itself
EMBER = np.array([1.5, .40, .065], np.float32)        # and the flames' own light in it, where they are near


def smooth(q):
    q = np.clip(q, 0, 1)
    return q * q * (3 - 2 * q)


def looped(pictures, blend):
    """64 of them, the first ones blended from those past the 64th. blend(new, old, share of the new)."""
    return [blend(pictures[i], pictures[PICTURES + i], float(smooth((i + .5) / SPARE))) if i < SPARE else pictures[i] for i in range(PICTURES)]


def shrunk(layers):
    """Colours already weighed by how solid they are, and that solidity, each brought to a picture's size. Where hardly
    anything is there the colour is its neighbours', so nothing foreign bleeds into an edge between two of its dots."""
    sized = lambda box, side, way: np.stack([np.asarray(Image.fromarray(box[..., c]).resize((side, side), way)) for c in range(4)], -1)
    small = sized(layers, TILE, Image.HAMMING)
    about = sized(sized(small, TILE // 8, Image.BOX), TILE, Image.BILINEAR)
    weighed = small + .02 * about
    return weighed[..., :3] / np.maximum(weighed[..., 3:], 1e-5), np.clip(small[..., 3:], 0, 1)


def blurred(box, r):
    """A box of cells, each the mean of those within r of it along each way, twice over."""
    for way in range(3):
        for _ in range(2):
            n = box.shape[way]
            ends = np.repeat(box.take([0], way), r + 1, way), np.repeat(box.take([-1], way), r, way)
            run = np.cumsum(np.concatenate([ends[0], box, ends[1]], way), way, dtype=np.float32)
            box = (run.take(range(2 * r + 1, 2 * r + 1 + n), way) - run.take(range(n), way)) / (2 * r + 1)
    return box


def flame_frame(path):
    """One frame of the fire from a little above: the light that comes to the eye, and how much it hides."""
    raw = np.fromfile(path, dtype=np.uint8)
    nx, ny, nz = np.frombuffer(raw[:12].tobytes(), np.int32)
    heat, soot = (raw[12:].reshape(3, nz, ny, nx)[k].astype(np.float32) / 170 for k in (0, 1))
    cell = METRES / nx
    hot = np.clip((heat - .18) / .22, 0, 1)
    # (the flames' light in the smoke about them: spread some two metres, a quarter of the cells is plenty for that)
    q = 4
    shape = nz // q, ny // q, nx // q
    lit = (hot * heat * heat)[:shape[0] * q, :shape[1] * q, :shape[2] * q].reshape(shape[0], q, shape[1], q, shape[2], q).mean((1, 3, 5))
    lit = blurred(lit, max(1, round(1.4 / (cell * q))))
    slant = np.tan(np.radians(FROM_ABOVE))
    n, tall = int(round(SPAN / cell)), nz + int(ny * slant) + 2
    left = (nx - n) // 2
    light, clear = np.zeros((tall, n, 3), np.float32), np.ones((tall, n), np.float32)
    far = np.minimum(np.arange(ny) // q, shape[1] - 1)
    up, over = np.minimum(np.arange(nz) // q, shape[0] - 1), np.minimum((left + np.arange(n)) // q, shape[2] - 1)
    for j in range(ny):  # (from the eye inward; each slice farther off stands a little higher in the picture)
        t, s, h = (box[:, j, left:left + n] for box in (heat, soot, hot))
        near = lit[up, far[j]][:, over]
        burns, hides = h * (.9 + 1.5 * s), s * (1 - .75 * h) * 1.6
        stops = 1 - np.exp(-(burns + hides) * cell)
        share = (burns / np.maximum(burns + hides, 1e-6))[..., None]
        shine = np.stack([np.interp(t, HEATS, g) for g in GLOW], -1).astype(np.float32)
        body = SOOT + near[..., None] * EMBER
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


def flame_picture(i, light, hides):
    n = light.shape[1]
    colour, solid = np.zeros((n, n, 3), np.float32), np.zeros((n, n), np.float32)
    rows = min(n, light.shape[0])
    colour[n - rows:], solid[n - rows:] = light[-rows:], hides[-rows:]
    v = (np.arange(n) + .5) / n
    # (its smoke thins out toward the top, where the billows take over, and to nothing at the sides; its foot is its own)
    solid_ = smooth((v - .12) / .50)[:, None] * smooth((np.minimum(v, 1 - v) - .01) / .10)[None, :] * smooth((1 - v) / .015)[:, None]
    small, seen = shrunk(np.concatenate([colour * solid_[..., None], (solid * solid_)[..., None]], -1))
    small = np.clip(small / BRIGHTEST, 0, 1) ** (1 / 2.2)
    return np.concatenate([(small * 255 + .5).astype(np.uint8), (seen * 255 + .5).astype(np.uint8)], -1)


def smoke_picture(layers):
    q, solid = shrunk(layers)
    q = np.where(solid < .01, .5, np.clip(q, 0, 1))
    return (np.concatenate([q, solid], -1) * 255 + .5).astype(np.uint8)


def main():
    folder, billow, side, out = sys.argv[1], sys.argv[2], int(sys.argv[3]), sys.argv[4]
    paths = sorted(glob.glob(os.path.join(folder, "g*.bin")))
    smoke = np.fromfile(billow, np.float32).reshape(-1, side, side, 4)[:PICTURES + SPARE]
    if min(len(paths), len(smoke)) < PICTURES + SPARE:
        sys.exit(f"{len(paths)} frames of flames and {len(smoke)} of smoke: each needs {PICTURES + SPARE}, to blend the end into the start")
    with ProcessPoolExecutor(4) as pool:
        flames = list(pool.map(flame_frame, paths[:PICTURES + SPARE]))
    mix = lambda new, old, share: tuple(a * share + b * (1 - share) for a, b in zip(new, old))
    flames = [flame_picture(i, *frame) for i, frame in enumerate(looped(flames, mix))]
    weighed = np.concatenate([smoke[..., :3] * smoke[..., 3:], smoke[..., 3:]], -1)
    smokes = [smoke_picture(each) for each in looped(list(weighed), lambda new, old, share: new * share + old * (1 - share))]
    sheet = np.zeros((2 * ACROSS * TILE, ACROSS * TILE, 4), np.uint8)
    for half, pictures in enumerate((flames, smokes)):
        for i, each in enumerate(pictures):
            r, c = divmod(i, ACROSS)
            r += half * ACROSS
            sheet[r * TILE:(r + 1) * TILE, c * TILE:(c + 1) * TILE] = each
    Image.fromarray(sheet).save(out)
    print(f"{out}: {sheet.shape[1]} by {sheet.shape[0]}, flames over {(sheet[:ACROSS * TILE, :, 3] > 8).mean():.0%} of their half, smoke over {(sheet[ACROSS * TILE:, :, 3] > 100).mean():.0%} of its own")


if __name__ == "__main__":
    main()
