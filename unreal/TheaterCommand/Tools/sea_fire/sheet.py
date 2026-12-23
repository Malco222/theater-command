#!/usr/bin/env python3
"""
T_SeaFire.png, the sheet of the sea battle's filmed fires, from the two simulations (make_sheet.sh runs all three):

    python3 sheet.py <oil_fire's folder> <billow's file> <billow's cells a side> <out.png>

2048 by 4096: 64 pictures of flames, 8 by 8, over 64 of smoke. Read row by row; each half is one loop: the frames past the
64th are blended into its first, so the last runs on into the first without a jump.
  flames  colour (sRGB) and how solid they are: the fire looked at from the side, its heat glowing as sooty flames do, its
          soot in front of what is behind it; thinned away toward the picture's sides and top, its foot a ragged pool's;
  smoke   red the light that comes to it from the right, green from above, blue from the left, alpha how thick it is.
What reads it: SEA_FIRE_LOOK_HLSL in Tools/build_content.py.
"""
import glob
import os
import sys
from concurrent.futures import ProcessPoolExecutor

import numpy as np
from PIL import Image

PICTURES, ACROSS, TILE = 64, 8, 256
METRES = 12.0  # the simulated box's width (make_sheet.sh gives oil_fire the same)
SPAN = 11.0    # how much of it a picture shows
SHINE = 1.7

HEATS = np.array([0, .20, .32, .46, .65, .9, 1.3, 1.9])
GLOW = (np.array([0, .04, .30, .80, 1.35, 1.9, 2.4, 2.8]),        # red
        np.array([0, .003, .045, .185, .43, .78, 1.15, 1.5]),     # green
        np.array([0, .0005, .0025, .010, .030, .085, .20, .40]))  # blue: a sooty flame is never white


def smooth(q):
    q = np.clip(q, 0, 1)
    return q * q * (3 - 2 * q)


def looped(pictures, blend):
    """64 of them, the first ones blended from those past the 64th. blend(new, old, share of the new)."""
    more = len(pictures) - PICTURES
    return [blend(pictures[i], pictures[PICTURES + i], float(smooth((i + .5) / more))) if i < more else pictures[i] for i in range(PICTURES)]


def shrunk(layers):
    """Colours already weighed by how solid they are, and that solidity, each brought to a picture's size."""
    small = np.stack([np.asarray(Image.fromarray(layers[..., c]).resize((TILE, TILE), Image.LANCZOS)) for c in range(4)], -1)
    solid = np.clip(small[..., 3:], 0, 1)
    return small[..., :3] / np.maximum(solid, 1e-3), solid


def flame_frame(path):
    """One frame of the fire seen from the side: the light that comes to the eye, and how much it hides."""
    raw = np.fromfile(path, dtype=np.uint8)
    nx, ny, nz = np.frombuffer(raw[:12].tobytes(), np.int32)
    heat, soot = (raw[12:].reshape(3, nz, ny, nx)[k].astype(np.float32) / 170 for k in (0, 1))
    cell = METRES / nx
    n = int(round(SPAN / cell))
    left, top = (nx - n) // 2, min(nz, n)
    light, clear = np.zeros((top, n, 3), np.float32), np.ones((top, n), np.float32)
    for j in range(ny):  # (from the eye inward)
        t, s = heat[:top, j, left:left + n], soot[:top, j, left:left + n]
        hot = np.clip((t - .18) / .22, 0, 1)
        shine = np.stack([np.interp(t, HEATS, g) for g in GLOW], -1).astype(np.float32) * ((hot * (.30 + .9 * s)) * SHINE * cell)[..., None]
        stops = 1 - np.exp(-(s * (1.0 - .80 * hot)) * 4.2 * cell)
        light += clear[..., None] * (shine + stops[..., None] * np.array([.013, .011, .010], np.float32))
        clear *= (1 - stops) * np.exp(-hot * .35 * cell)
    return light[::-1], 1 - clear[::-1]


def flame_picture(i, light, hides):
    n = light.shape[1]
    colour, solid = np.zeros((n, n, 3), np.float32), np.zeros((n, n), np.float32)
    colour[n - light.shape[0]:], solid[n - light.shape[0]:] = light, hides
    bright = colour.max(-1)
    solid = np.clip(1 - (1 - solid) * np.exp(-1.9 * bright), 0, 1)  # (light with no body still has to show)
    colour /= np.maximum(solid, 1e-3)[..., None]
    v = (np.arange(n) + .5) / n
    turn = 2 * np.pi * i / PICTURES
    ragged = .035 * np.sin(v * 19 + 2.1 * np.sin(turn) + 1.3) + .022 * np.sin(v * 43 - 1.7 * np.cos(turn) + 4 * v) + .014 * np.sin(v * 97 + 2.6 * np.sin(turn + 1))
    foot = .012 + .115 * (2 * v - 1) ** 2 + np.maximum(ragged + .03, 0)
    fade = smooth(v / .34)[:, None] * smooth((np.minimum(v, 1 - v) - .02) / .12)[None, :] * smooth(((1 - v)[:, None] - foot[None, :]) / .075)
    fiery = np.clip(bright * 3.0, 0, 1)
    solid = solid * fade * (fiery + (1 - fiery) * .55 * smooth((v[:, None] - .10) / .45))  # (little of its smoke: the billows are the smoke)
    q, small = shrunk(np.concatenate([colour * solid[..., None], solid[..., None]], -1))
    q = np.clip(q, 0, None)
    q = np.clip(q / (1 + .28 * q) * 1.28 * .78 * np.array([1.0, .88, .72]), 0, 1)
    coded = np.where(q < .0031308, q * 12.92, 1.055 * q ** (1 / 2.4) - .055)
    return np.concatenate([(coded * 255 + .5).astype(np.uint8), (small * 255 + .5).astype(np.uint8)], -1)


def smoke_picture(layers):
    q, solid = shrunk(layers)
    q = np.where(solid < .01, .5, np.clip(q, 0, 1))
    return (np.concatenate([q, solid], -1) * 255 + .5).astype(np.uint8)


def main():
    folder, billow, side, out = sys.argv[1], sys.argv[2], int(sys.argv[3]), sys.argv[4]
    paths = sorted(glob.glob(os.path.join(folder, "g*.bin")))
    smoke = np.fromfile(billow, np.float32).reshape(-1, side, side, 4)
    if len(paths) <= PICTURES or len(smoke) <= PICTURES:
        sys.exit(f"{len(paths)} frames of flames and {len(smoke)} of smoke: each needs more than {PICTURES}, to blend the end into the start")
    with ProcessPoolExecutor() as pool:
        flames = list(pool.map(flame_frame, paths[:PICTURES + 16]))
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
    print(f"{out}: {sheet.shape[1]} by {sheet.shape[0]}, flames over {(sheet[:2048, :, 3] > 8).mean():.0%} of their half, smoke over {(sheet[2048:, :, 3] > 100).mean():.0%} of its own")


if __name__ == "__main__":
    main()
