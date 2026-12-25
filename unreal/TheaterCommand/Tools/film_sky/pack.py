#!/usr/bin/env python3
"""Packs a sky that film_sky drew (four floats a dot) into the picture M_LandFilmSky reads:
R  the square root of a quarter of the sun's share (0 to 4: a rim against the sun is four times a lit side)
G  the square root of the sky's share
B  e to the minus how far off it is over 15 km: the clear air left
A  how much cloud there is
Where there is no cloud the first three are filled in from the clouds about, so that a cloud's edge, smoothed between two
dots, never takes the colour of nothing.
Usage: pack.py <sky.raw> <wide> <high> <out.png> (needs numpy and Pillow)"""
import sys

import numpy as np
from PIL import Image


def filled(value, weight):
    """value where weight says so, elsewhere the mean of what lies about it, from ever coarser pictures of it."""
    levels = [(value * weight, weight)]
    while min(levels[-1][0].shape) > 1:
        levels.append(tuple(part.reshape(part.shape[0] // 2, 2, part.shape[1] // 2, 2).sum((1, 3)) for part in levels[-1]))
    out = levels[-1][0] / np.maximum(levels[-1][1], 1e-6)
    for total, held in reversed(levels[:-1]):
        out = np.repeat(np.repeat(out, total.shape[0] // out.shape[0], 0), total.shape[1] // out.shape[1], 1)
        sure = np.clip(held * 8.0, 0.0, 1.0)
        out = out * (1.0 - sure) + sure * total / np.maximum(held, 1e-6)
    return out


def main():
    raw, wide, high, name = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]), sys.argv[4]
    sky = np.fromfile(raw, np.float32).reshape(high, wide, 4)
    cover = np.clip(sky[..., 3], 0.0, 1.0)
    weight = np.where(cover > 0.02, cover, 0.0)
    parts = (np.sqrt(np.clip(sky[..., 0] / 4.0, 0.0, 1.0)), np.sqrt(np.clip(sky[..., 1], 0.0, 1.0)), np.exp(-sky[..., 2] / 15000.0))
    picture = np.stack([filled(part, weight) for part in parts] + [cover], -1)
    Image.fromarray((np.clip(picture, 0.0, 1.0) * 255.0 + 0.5).astype(np.uint8)).save(name)
    print(f"{name}: {wide} x {high}, {cover.mean() * 100:.0f}% of it cloud")


if __name__ == "__main__":
    main()
