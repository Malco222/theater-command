#!/usr/bin/env python3
"""Packs the films of a gun's smoke (shot.cpp) into T_LandShot.png, the sheet that M_LandFilm shows (Tools/build_content.py).

    sheet.py <picture's width> <out.png> <plain.raw> <brake.raw>

Each of the two holds sixteen moments, each seen from the side and from nearly ahead; the sheet has them eight to a row: the
plain gun's sixteen from the side, its sixteen from ahead, then the same of the gun with a muzzle brake. A picture is twice
as wide as high. A point holds how much light comes back to the eye from the right (red), from above (green) and from the
left (blue), and how much it hides (alpha), as plain numbers; toward a picture's edges it thins to nothing."""
import importlib.util
import os
import sys
from concurrent.futures import ThreadPoolExecutor

import numpy as np
from PIL import Image

PICTURES, ACROSS = 16, 8
_there = importlib.util.spec_from_file_location("burst_sheet", os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "land_burst", "sheet.py"))
burst = importlib.util.module_from_spec(_there)
_there.loader.exec_module(burst)


def picture(one):
    high, wide = one.shape[:2]
    u, v = (np.arange(wide) + .5) / wide, (np.arange(high) + .5) / high
    # (its foot is as uneven as the ground it lies on: cut level, a card shows)
    foot = .985 - .008 * sum(1 + np.sin(2 * np.pi * (n * u + n * .37)) for n in (3, 7, 13, 23)) / 2
    kept = burst.smooth(np.minimum(u, 1 - u) / .06)[None, :] * burst.smooth(v / .1)[:, None] * burst.smooth((foot[None, :] - v[:, None]) / .05)
    solid = np.clip(one[..., 3:], 0, 1)
    # (the light is spread to where no smoke is, in a square of a power of two: spread halves it down to four points)
    square = np.zeros((wide, wide, 4), np.float32)
    square[:high] = one
    light = np.clip(burst.spread(square[..., :3], np.clip(square[..., 3:], 0, 1)), 0, 1)[:high]
    return (np.concatenate([light, solid * kept[..., None]], -1) * 255 + .5).astype(np.uint8)


def main():
    wide, out = int(sys.argv[1]), sys.argv[2]
    films = [np.fromfile(path, np.float32).reshape(-1, 2, wide // 2, wide, 4) for path in sys.argv[3:]]
    if len(films) != 2 or any(len(film) != PICTURES for film in films):
        sys.exit(f"{[len(film) for film in films]} moments: two guns' films of {PICTURES} are needed")
    with ThreadPoolExecutor(4) as pool:
        each = list(pool.map(picture, [film[i, view] for film in films for view in (0, 1) for i in range(PICTURES)]))
    sheet = np.concatenate([np.concatenate(each[r:r + ACROSS], 1) for r in range(0, len(each), ACROSS)], 0)
    Image.fromarray(sheet).save(out)
    print(f"{out}: {sheet.shape[1]} by {sheet.shape[0]}, smoke over {(sheet[..., 3] > 100).mean():.0%} of it")


if __name__ == "__main__":
    main()
