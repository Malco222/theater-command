#!/usr/bin/env python3
"""Packs the films of the sea battle's columns of water (splash.cpp) into T_SeaSplash.png, the sheet that M_SeaFilm shows
(Tools/build_content.py).

    sheet.py <picture's width> <out.png> <film.raw> <film.raw>

Two films of 64 pictures, sixteen to a row, each picture twice as high as wide. A point holds how much light gets to the water
seen there from the right (red), from above (green) and from the left (blue), and how much it hides (alpha), as plain
numbers. Toward a picture's sides and top, and at its foot, which stands under the sea, the water thins
to nothing, so that none is cut off along a line."""
import sys
from concurrent.futures import ThreadPoolExecutor

import numpy as np
from PIL import Image

PICTURES, ACROSS = 64, 16


def smooth(k):
    k = np.clip(k, 0, 1)
    return k * k * (3 - 2 * k)


def halved(a):
    return .25 * (a[::2, ::2] + a[1::2, ::2] + a[::2, 1::2] + a[1::2, 1::2])


def spread(light, solid):
    """The light at every point, and where there is no water that of the nearest: a point between the two is never a wrong one."""
    if min(light.shape[:2]) <= 4:
        mean = light.sum((0, 1)) / max(solid.sum(), 1e-6)
        return np.where(solid > 1e-4, light / np.maximum(solid, 1e-4), mean)
    coarse = spread(halved(light), halved(solid))
    far = np.repeat(np.repeat(coarse, 2, 0), 2, 1)
    share = np.clip(solid / .05, 0, 1)
    return share * light / np.maximum(solid, 1e-4) + (1 - share) * far


def picture(one):
    high, wide = one.shape[:2]
    u, v = (np.arange(wide) + .5) / wide, (np.arange(high) + .5) / high
    kept = smooth(np.minimum(u, 1 - u) / .11)[None, :] * (smooth(v / .05) * smooth((1 - v) / .04))[:, None]
    solid = np.clip(one[..., 3:], 0, 1)
    light = np.clip(spread(one[..., :3], solid), 0, 1)
    return (np.concatenate([light, solid * kept[..., None]], -1) * 255 + .5).astype(np.uint8)


def main():
    wide, out = int(sys.argv[1]), sys.argv[2]
    films = [np.fromfile(path, np.float32).reshape(-1, 2 * wide, wide, 4) for path in sys.argv[3:]]
    if len(films) != 2 or any(len(film) != PICTURES for film in films):
        sys.exit(f"{[len(film) for film in films]} pictures: two films of {PICTURES} are needed")
    with ThreadPoolExecutor(4) as pool:
        each = list(pool.map(picture, [one for film in films for one in film]))
    sheet = np.concatenate([np.concatenate(each[r:r + ACROSS], 1) for r in range(0, len(each), ACROSS)], 0)
    Image.fromarray(sheet).save(out)
    print(f"{out}: {sheet.shape[1]} by {sheet.shape[0]}, water over {(sheet[..., 3] > 100).mean():.0%} of it")


if __name__ == "__main__":
    main()
