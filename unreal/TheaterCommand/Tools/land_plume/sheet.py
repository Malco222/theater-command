#!/usr/bin/env python3
"""Packs the film of a burning dump's smoke (plume.cpp) into T_LandPlume.png, the sheet that M_LandVeil shows on a land
battle's skyline (Tools/build_content.py).

    sheet.py <picture's width> <out.png> <film.raw>

Sixty-four pictures, sixteen to a row, each twice as high as wide, its foot on the ground. The film comes round: its last
pictures run over into those taken just before its first. A point holds how much light comes back to the eye from the right
(red), from above (green) and from the left (blue), and how much it hides (alpha), as plain numbers; toward a picture's
sides and top it thins to nothing. It also tells how far the smoke climbs from picture to picture, for LandVeil's ClimbFoot
and ClimbTop."""
import importlib.util
import os
import re
import sys
from concurrent.futures import ThreadPoolExecutor

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
_there = importlib.util.spec_from_file_location("burst_sheet", os.path.join(HERE, "..", "land_burst", "sheet.py"))
burst = importlib.util.module_from_spec(_there)
_there.loader.exec_module(burst)
PICTURES, BEFORE = (int(n) for n in re.search(r"Pictures = (\d+), Before = (\d+)", open(os.path.join(HERE, "plume_shape.h")).read()).groups())
ACROSS = 16


def picture(film, k):
    """The film's picture k, and over its end more and more of what came before its beginning."""
    one = np.array(film[BEFORE + k])
    late = k - (PICTURES - BEFORE)
    if late >= 0:
        share = burst.smooth((late + 1) / (BEFORE + 1))
        other = np.array(film[late])
        thick = [-np.log(1 - np.clip(p[..., 3:], 0, .998)) for p in (one, other)]
        solid = 1 - np.exp(-((1 - share) * thick[0] + share * thick[1]))
        parts = (1 - share) * one[..., 3:], share * other[..., 3:]
        one[..., :3] = (parts[0] * one[..., :3] + parts[1] * other[..., :3]) / np.maximum(parts[0] + parts[1], 1e-4)
        one[..., 3:] = solid
    high, wide = one.shape[:2]
    u, v = (np.arange(wide) + .5) / wide, (np.arange(high) + .5) / high
    kept = burst.smooth(np.minimum(u, 1 - u) / .10)[None, :] * burst.smooth(v / .06)[:, None]
    solid = np.clip(one[..., 3:], 0, 1)
    # (the light is spread to where no smoke is, in a square of a power of two: spread halves it down to four points)
    square = np.zeros((high, high, 4), np.float32)
    square[:, :wide] = one
    square[..., :3] *= np.clip(square[..., 3:], 0, 1)
    light = np.clip(burst.spread(square[..., :3], np.clip(square[..., 3:], 0, 1)), 0, 1)[:, :wide]
    return (np.concatenate([light, solid * kept[..., None]], -1) * 255 + .5).astype(np.uint8)


def climbs(film):
    """How far the smoke goes up from one picture to the next, a share of the height, at each fifth of it from the foot up:
    the shift at which two pictures match best, less what all the pictures have in common, which stands still."""
    high = film.shape[1]
    still = np.mean([film[n][..., 1] * film[n][..., 3] for n in range(BEFORE, BEFORE + PICTURES)], 0)
    out = []
    for fifth in range(5):
        top, foot = high * (4 - fifth) // 5, high * (5 - fifth) // 5
        best = []
        for k in range(BEFORE, BEFORE + PICTURES - 1, 3):
            a, b = (film[n][..., 1] * film[n][..., 3] - still for n in (k, k + 1))
            reach = range(-3, high // 20)
            fits = []
            for s in reach:
                one, two = a[max(top, s):min(foot, high + s)], b[max(top, s) - s:min(foot, high + s) - s]
                fits.append(float((one * two).sum() / np.sqrt((one ** 2).sum() * (two ** 2).sum() + 1e-9)))
            best.append(reach[int(np.argmax(fits))])
        out.append(np.median(best) / high)
    return out


def main():
    wide, out = int(sys.argv[1]), sys.argv[2]
    film = np.memmap(sys.argv[3], np.float32, "r").reshape(-1, 2 * wide, wide, 4)
    if len(film) != PICTURES + BEFORE:
        sys.exit(f"{len(film)} pictures: {BEFORE} and {PICTURES} are needed")
    with ThreadPoolExecutor(4) as pool:
        each = list(pool.map(lambda k: picture(film, k), range(PICTURES)))
    sheet = np.concatenate([np.concatenate(each[r:r + ACROSS], 1) for r in range(0, len(each), ACROSS)], 0)
    Image.fromarray(sheet).save(out)
    print(f"{out}: {sheet.shape[1]} by {sheet.shape[0]}, smoke over {(sheet[..., 3] > 100).mean():.0%} of it")
    print("it climbs a picture by, from the foot up:", " ".join(f"{c:.4f}" for c in climbs(film)))


if __name__ == "__main__":
    main()
