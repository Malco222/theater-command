#!/usr/bin/env python3
"""
T_SeaFire.png, the sheet of the sea battle's filmed fires, from the two simulations (make_sheet.sh runs all three):

    python3 sheet.py <oil_fire's folder> <plume's file> <plume's picture's side> <out.png>

Two halves, one over the other, each read row by row, sixteen pictures to a row:
  flames  64 pictures, 256 wide and 512 high, one loop: the frames past the 64th are blended into its first, so the last
          runs on into the first without a jump. A stretch of burning slick looked at from a little above, as from a ship's
          bridge or a low aircraft, so its nearest patches burn in front and its foot is the slick's own ragged edge; and
          the smoke it turns into, in front of and between its flames, over them and up, reddened by them and lit by the
          day, torn away toward the picture's top. Colour and how solid it is: the colour is a BRIGHTEST'th of the light,
          kept as a picture keeps it (to the power 1 / 2.2): FlameGain in the material makes it whole again;
  smoke   two films of 64 pictures, 256 a side: a piece of the column higher up, from its birth to its end, not looped. Red
          the light that comes to it from the right, green from above, blue from below, alpha how thick
          the smoke is there: what a third of it would hide, for all of it hides everything but its edges.
What reads it: SEA_FIRE_WHERE_HLSL and SEA_FIRE_LOOK_HLSL in Tools/build_content.py.
"""
import glob
import os
import sys
from concurrent.futures import ProcessPoolExecutor

import numpy as np
from PIL import Image

PICTURES, ACROSS = 64, 16
SPARE = 8         # so many more, blended into a loop's first ones (more, and a quarter of it is two pictures at once: dull)
TILE = 256
METRES = 34.0     # the simulated box's width (make_sheet.sh gives oil_fire the same)
SPAN = 32.0       # how much of its width a flames' picture shows, and TALL times as much of its height
TALL = 2          # (so a flames' picture is TILE wide and TALL times as high)
FROM_ABOVE = 11.0 # the eye looks down on it by so many degrees
BRIGHTEST = 3.0   # the light that is a picture's 255 (FlameGain's 3.0 in Tools/build_content.py)

HEATS = np.array([0, .20, .32, .46, .65, .9, 1.3, 1.9])
GLOW = (np.array([0, .04, .32, .90, 1.60, 2.3, 2.9, 3.3]),        # red
        np.array([0, .003, .045, .20, .50, .95, 1.45, 1.9]),      # green
        np.array([0, .0005, .0025, .010, .035, .11, .29, .55]))   # blue: a sooty flame is hardly ever white
SOOT = np.array([.1100, .1030, .0970], np.float32)   # the thick smoke itself where daylight falls on it whole
EMBER = np.array([1.8, .48, .078], np.float32)        # and the flames' own light in it, where they are near
SHINES = 9.0                                          # and on its undersides farther off


def smooth(q):
    q = np.clip(q, 0, 1)
    return q * q * (3 - 2 * q)


def looped(pictures, blend):
    """64 of them, the first ones blended from those past the 64th. blend(new, old, share of the new)."""
    return [blend(pictures[i], pictures[PICTURES + i], float(smooth((i + .5) / SPARE))) if i < SPARE else pictures[i] for i in range(PICTURES)]


def shrunk(layers, wide, high):
    """Colours already weighed by how solid they are, and that solidity, each brought to a picture's size. Where hardly
    anything is there the colour is its neighbours', so nothing foreign bleeds into an edge between two of its dots."""
    sized = lambda box, part, way: np.stack([np.asarray(Image.fromarray(box[..., c]).resize((wide // part, high // part), way)) for c in range(4)], -1)
    small = sized(layers, 1, Image.HAMMING)
    about = sized(sized(small, 8, Image.BOX), 1, Image.BILINEAR)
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


def light_from(soot, cell, over, forgets):
    """How much light gets to each cell of the smoke from above (or, the box turned over, from below), half straight and half
    slantwise from the eye's side: lumps lit on that side, the folds between them black. Over: how many metres of the same
    smoke go on beyond the box; forgets: what lies farther than so many metres hides less and less."""
    through = lambda smoke: .72 * np.exp(-2.4 * smoke) + .28 * np.exp(-.45 * smoke)
    got, keep = np.empty_like(soot), np.exp(-cell / forgets)
    straight, slant = over * soot[-1], over * soot[-1]
    for k in range(len(soot) - 1, -1, -1):
        own = .5 * cell * soot[k]
        slant = np.concatenate([np.zeros_like(slant[:1]), slant[:-1]]) * keep + 1.414 * own
        straight = straight * keep + own
        got[k] = .4 * through(straight) + .6 * through(slant)
        straight, slant = straight + own, slant + 1.414 * own
    return got


def flame_frame(path):
    """One frame of the fire from a little above: the light that comes to the eye, and how much it hides."""
    raw = np.fromfile(path, dtype=np.uint8)
    nx, ny, nz = np.frombuffer(raw[:12].tobytes(), np.int32)
    heat, soot = (raw[12:].reshape(3, nz, ny, nx)[k].astype(np.float32) / 170 for k in (0, 1))
    cell = METRES / nx
    # (higher up it thins, so it ends in rags and wisps where the column's own pieces take over, never along a line)
    soot *= (smooth((1 - (np.arange(nz) + .5) * cell / (TALL * SPAN)) / .62) ** 2.5)[:, None, None].astype(np.float32)
    hot = np.clip((heat - .18) / .22, 0, 1)
    # (the flames' light in the smoke about them: spread some two metres through the thick of it, a quarter of the cells is
    # plenty for that; and shining up from them on the undersides of the smoke farther off)
    q = 4
    shape = nz // q, ny // q, nx // q
    lit = (hot * heat * heat)[:shape[0] * q, :shape[1] * q, :shape[2] * q].reshape(shape[0], q, shape[1], q, shape[2], q).mean((1, 3, 5))
    shines = blurred(blurred(lit, max(1, round(3.0 / (cell * q)))), max(1, round(6.0 / (cell * q))))
    lit = blurred(lit, max(1, round(1.4 / (cell * q))))
    day, under = .30 + .70 * light_from(soot, cell, 2.0, 40.0), light_from(soot[::-1], cell, 0.0, 3.0)[::-1]
    slant = np.tan(np.radians(FROM_ABOVE))
    n, tall = int(round(SPAN / cell)), nz + int(ny * slant) + 2
    left = (nx - n) // 2
    light, clear = np.zeros((tall, n, 3), np.float32), np.ones((tall, n), np.float32)
    far = np.minimum(np.arange(ny) // q, shape[1] - 1)
    up, over = np.minimum(np.arange(nz) // q, shape[0] - 1), np.minimum((left + np.arange(n)) // q, shape[2] - 1)
    for j in range(ny):  # (from the eye inward; each slice farther off stands a little higher in the picture)
        t, s, h, sun, fire = (box[:, j, left:left + n] for box in (heat, soot, hot, day, under))
        near = lit[up, far[j]][:, over] + SHINES * shines[up, far[j]][:, over] * fire
        burns, hides = h * (.9 + 1.5 * s), s * (1 - .75 * h) * 1.6
        stops = 1 - np.exp(-(burns + hides) * cell)
        share = (burns / np.maximum(burns + hides, 1e-6))[..., None]
        shine = np.stack([np.interp(t, HEATS, g) for g in GLOW], -1).astype(np.float32)
        body = (sun ** 1.4)[..., None] * SOOT + near[..., None] * EMBER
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


def flame_picture(light, hides):
    n = light.shape[1]
    colour, solid = np.zeros((TALL * n, n, 3), np.float32), np.zeros((TALL * n, n), np.float32)
    rows = min(TALL * n, light.shape[0])
    colour[TALL * n - rows:], solid[TALL * n - rows:] = light[-rows:], hides[-rows:]
    u, v = (np.arange(n) + .5) / n, (np.arange(TALL * n) + .5) / (TALL * n)
    # (higher up its smoke is torn away, thin parts first, where the column's own pieces take over; to nothing at the
    # sides; its foot is its own)
    torn = .5 * (1 - smooth((v - .03) / .40))[:, None]
    kept = (solid + 2 * torn * (smooth((solid - torn) / (1 - torn)) - solid)) * smooth((v - .01) / .12)[:, None]
    kept *= smooth((np.minimum(u, 1 - u) - .01) / .10)[None, :] * smooth((1 - v) / .008)[:, None]
    share = kept / np.maximum(solid, 1e-4)
    small, seen = shrunk(np.concatenate([colour * share[..., None], kept[..., None]], -1), TILE, TALL * TILE)
    small = np.clip(small / BRIGHTEST, 0, 1) ** (1 / 2.2)
    return np.concatenate([(small * 255 + .5).astype(np.uint8), (seen * 255 + .5).astype(np.uint8)], -1)


def smoke_picture(i, layers):
    # (older smoke is thinner: it goes from its edges in, and holes open in it. A third of its depth is kept, so that its thick
    # middle has shades of its own and wears away softly: M_SeaFire makes the depth whole again)
    age = (i % PICTURES) / (PICTURES - 1)
    solid = 1 - (1 - np.minimum(layers[..., 3:], .9995)) ** ((1 - .45 * age) / 3)
    q, solid = shrunk(np.concatenate([layers[..., :3] * solid, solid], -1), TILE, TILE)
    q = np.where(solid < .01, .5, np.clip(q, 0, 1))
    return (np.concatenate([q, solid], -1) * 255 + .5).astype(np.uint8)


def main():
    folder, plume, side, out = sys.argv[1], sys.argv[2], int(sys.argv[3]), sys.argv[4]
    paths = sorted(glob.glob(os.path.join(folder, "g*.bin")))
    smoke = np.fromfile(plume, np.float32).reshape(-1, side, side, 4)
    if len(paths) < PICTURES + SPARE or len(smoke) != 2 * PICTURES:
        sys.exit(f"{len(paths)} frames of flames and {len(smoke)} pictures of smoke: {PICTURES + SPARE} are needed (to blend the end into the start), and {2 * PICTURES}")
    with ProcessPoolExecutor(4) as pool:
        flames = list(pool.map(flame_frame, paths[:PICTURES + SPARE]))
        mix = lambda new, old, share: tuple(a * share + b * (1 - share) for a, b in zip(new, old))
        flames = [flame_picture(*frame) for frame in looped(flames, mix)]
        smokes = list(pool.map(smoke_picture, range(len(smoke)), smoke))
    halves = [np.concatenate([np.concatenate(each[r:r + ACROSS], 1) for r in range(0, len(each), ACROSS)], 0) for each in (flames, smokes)]
    sheet = np.concatenate(halves, 0)
    Image.fromarray(sheet).save(out)
    print(f"{out}: {sheet.shape[1]} by {sheet.shape[0]}, " + ", ".join(f"{name} over {(half[..., 3] > 100).mean():.0%} of their half" for name, half in zip(("flames and their smoke", "pieces of the column"), halves)))


if __name__ == "__main__":
    main()
