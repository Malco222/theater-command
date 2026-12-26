#!/usr/bin/env python3
"""Packs the film of a ship's debris (debris.cpp) into T_ShipDebris.png, the sheet that M_SeaFilm shows
(Tools/build_content.py).

    sheet.py <out.png> <burst.raw> <piece.raw> <piece.raw> <piece.raw> <piece.raw>

Seven rows of eight pictures of 512 points a side, the burst from its first moment to its last, and under them four rows of
thirty-two pictures of 128, one row to each great piece, once round. A point holds how pale what is seen there is under a
light from the right (red), from above (green) and from the left (blue), and how much it hides (alpha), as plain numbers.
Toward a picture's edges the burst thins to nothing, so that none of it is cut off along a line."""
import sys
from concurrent.futures import ThreadPoolExecutor

import numpy as np
from PIL import Image

SIDE, PICTURES, ACROSS = 512, 56, 8
SMALL, POSES, PIECES = 128, 32, 4


def smooth(k):
    k = np.clip(k, 0, 1)
    return k * k * (3 - 2 * k)


def halved(a):
    return .25 * (a[::2, ::2] + a[1::2, ::2] + a[::2, 1::2] + a[1::2, 1::2])


def spread(light, solid):
    """The light at every point, and where there is nothing that of the nearest: a point between the two is never a wrong one."""
    if min(light.shape[:2]) <= 4:
        mean = light.sum((0, 1)) / max(solid.sum(), 1e-6)
        return np.where(solid > 1e-4, light / np.maximum(solid, 1e-4), mean)
    coarse = spread(halved(light), halved(solid))
    far = np.repeat(np.repeat(coarse, 2, 0), 2, 1)
    share = np.clip(solid / .05, 0, 1)
    return share * light / np.maximum(solid, 1e-4) + (1 - share) * far


def picture(one, edge):
    side = one.shape[0]
    at = (np.arange(side) + .5) / side
    kept = smooth(np.minimum(at, 1 - at) / edge)
    solid = np.clip(one[..., 3:], 0, 1)
    light = np.clip(spread(one[..., :3], solid), 0, 1)
    return (np.concatenate([light, solid * (kept[None, :] * kept[:, None])[..., None]], -1) * 255 + .5).astype(np.uint8)


def film(path, side, pictures):
    all_ = np.fromfile(path, np.float32).reshape(-1, side, side, 4)
    if len(all_) != pictures:
        sys.exit(f"{path}: {len(all_)} pictures, {pictures} are needed")
    return all_


def main():
    out, burst, pieces = sys.argv[1], sys.argv[2], sys.argv[3:]
    if len(pieces) != PIECES:
        sys.exit(f"{len(pieces)} pieces: {PIECES} are needed")
    sheet = np.zeros((SIDE * ACROSS, SIDE * ACROSS, 4), np.uint8)
    with ThreadPoolExecutor(4) as pool:
        for i, one in enumerate(pool.map(lambda one: picture(one, .06), film(burst, SIDE, PICTURES))):
            y, x = SIDE * (i // ACROSS), SIDE * (i % ACROSS)
            sheet[y:y + SIDE, x:x + SIDE] = one
        for k, path in enumerate(pieces):
            for i, one in enumerate(pool.map(lambda one: picture(one, .02), film(path, SMALL, POSES))):
                y = SIDE * (PICTURES // ACROSS) + SMALL * k
                sheet[y:y + SMALL, SMALL * i:SMALL * (i + 1)] = one
    Image.fromarray(sheet).save(out)
    print(f"{out}: {sheet.shape[1]} by {sheet.shape[0]}, something over {(sheet[..., 3] > 25).mean():.0%} of it")


if __name__ == "__main__":
    main()
